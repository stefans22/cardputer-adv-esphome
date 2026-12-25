#include "ble_keyboard.h"

#include <algorithm>
#include <cstring>
#include <esp_heap_caps.h>
#include <host/ble_hs.h>
#include <host/ble_store.h>
#include <host/util/util.h>
#include <nimble/nimble_port.h>
#include <nimble/nimble_port_freertos.h>
#include <services/gap/ble_svc_gap.h>
#include <services/gatt/ble_svc_gatt.h>
#include "esphome/core/application.h"
#include "esphome/core/helpers.h"
#include "esphome/core/log.h"

extern "C" void ble_store_config_init(void);  // in no public header, NimBLE's examples declare it like this

namespace esphome::ble_keyboard {

static const char *const TAG = "ble_keyboard";

// NimBLE aborts when it runs out of memory while starting, so refuse to start below this.
// Measured on the device: up to 65 KB are in use while it runs.
static constexpr size_t MIN_FREE = 90 * 1024, MIN_BLOCK = 20 * 1024;
static constexpr uint32_t COLLECT_DELAY_MS = 3000;  // the other side has finished setting up the keyboard by then

static BleKeyboard *instance;  // NOLINT, for the C callbacks
static ble_npl_callout collect_timer;
static ble_npl_event passkey_event;
static uint16_t input_handle;
static uint8_t battery_level;

static constexpr uint8_t REPORT_MAP[] = {
    0x05, 0x01, 0x09, 0x06, 0xA1, 0x01, 0x85, 0x01,              // keyboard, report 1
    0x05, 0x07, 0x19, 0xE0, 0x29, 0xE7, 0x15, 0x00, 0x25, 0x01,  // modifiers, 8 x 1 bit
    0x75, 0x01, 0x95, 0x08, 0x81, 0x02,                          //
    0x95, 0x01, 0x75, 0x08, 0x81, 0x01,                          // reserved byte
    0x95, 0x05, 0x75, 0x01, 0x05, 0x08, 0x19, 0x01, 0x29, 0x05, 0x91, 0x02,  // LEDs (ignored)
    0x95, 0x01, 0x75, 0x03, 0x91, 0x01,                                      //
    0x95, 0x06, 0x75, 0x08, 0x15, 0x00, 0x25, 0x65, 0x05, 0x07, 0x19, 0x00, 0x29, 0x65, 0x81, 0x00,  // 6 keys
    0xC0};
static constexpr uint8_t HID_INFO[] = {0x11, 0x01, 0x00, 0x02};  // HID 1.11, no country, normally connectable
static constexpr uint8_t PNP_ID[] = {0x01, 0xE5, 0x02, 0x01, 0x00, 0x00, 0x01};  // Espressif's Bluetooth company ID
static constexpr uint8_t INPUT_REF[] = {1, 1}, OUTPUT_REF[] = {1, 2};  // report ID, type
static constexpr uint8_t NO_KEYS[8] = {};
static constexpr uint8_t REPORT_PROTOCOL = 1, NO_LEDS = 0;

struct Value { const void *data; uint16_t size; };
static constexpr Value V_MAP{REPORT_MAP, sizeof(REPORT_MAP)}, V_INFO{HID_INFO, sizeof(HID_INFO)},
    V_PNP{PNP_ID, sizeof(PNP_ID)}, V_IN_REF{INPUT_REF, sizeof(INPUT_REF)}, V_OUT_REF{OUTPUT_REF, sizeof(OUTPUT_REF)},
    V_KEYS{NO_KEYS, sizeof(NO_KEYS)}, V_PROTOCOL{&REPORT_PROTOCOL, 1}, V_LEDS{&NO_LEDS, 1};
static const Value V_BATTERY{&battery_level, 1};

// Reads return the value in arg; writes (LEDs, suspend, protocol mode) are accepted and ignored
static int access_value(uint16_t, uint16_t, ble_gatt_access_ctxt *ctxt, void *arg) {
  if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR && ctxt->op != BLE_GATT_ACCESS_OP_READ_DSC) return 0;
  auto *v = static_cast<const Value *>(arg);
  return os_mbuf_append(ctxt->om, v->data, v->size) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

// Everything of the keyboard needs an encrypted link from a pairing with code: the first access makes the other side pair
static constexpr ble_gatt_chr_flags READ = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_READ_ENC | BLE_GATT_CHR_F_READ_AUTHEN;
static constexpr ble_gatt_chr_flags WRITE_SEC = BLE_GATT_CHR_F_WRITE_ENC | BLE_GATT_CHR_F_WRITE_AUTHEN;
static constexpr ble_gatt_chr_flags NOTIFY =
    BLE_GATT_CHR_F_NOTIFY | BLE_GATT_CHR_F_NOTIFY_INDICATE_ENC | BLE_GATT_CHR_F_NOTIFY_INDICATE_AUTHEN;

static const ble_uuid16_t U_HID = BLE_UUID16_INIT(0x1812), U_BATTERY = BLE_UUID16_INIT(0x180F),
                          U_DEVICE = BLE_UUID16_INIT(0x180A), U_HID_INFO = BLE_UUID16_INIT(0x2A4A),
                          U_MAP = BLE_UUID16_INIT(0x2A4B), U_CONTROL = BLE_UUID16_INIT(0x2A4C),
                          U_REPORT = BLE_UUID16_INIT(0x2A4D), U_PROTOCOL = BLE_UUID16_INIT(0x2A4E),
                          U_REPORT_REF = BLE_UUID16_INIT(0x2908), U_LEVEL = BLE_UUID16_INIT(0x2A19),
                          U_PNP = BLE_UUID16_INIT(0x2A50);

static ble_gatt_chr_def characteristic(const ble_uuid16_t &uuid, const Value &value, ble_gatt_chr_flags flags,
                                       ble_gatt_dsc_def *descriptors = nullptr, uint16_t *handle = nullptr) {
  ble_gatt_chr_def c{};
  c.uuid = &uuid.u;
  c.access_cb = access_value;
  c.arg = const_cast<Value *>(&value);
  c.descriptors = descriptors;
  c.flags = flags;
  c.val_handle = handle;
  return c;
}

static ble_gatt_dsc_def report_reference(const Value &value) {
  ble_gatt_dsc_def d{};
  d.uuid = &U_REPORT_REF.u;
  d.att_flags = BLE_ATT_F_READ | BLE_ATT_F_READ_ENC | BLE_ATT_F_READ_AUTHEN;
  d.access_cb = access_value;
  d.arg = const_cast<Value *>(&value);
  return d;
}

static ble_gatt_svc_def service(const ble_uuid16_t &uuid, const ble_gatt_chr_def *characteristics) {
  ble_gatt_svc_def s{};
  s.type = BLE_GATT_SVC_TYPE_PRIMARY;
  s.uuid = &uuid.u;
  s.characteristics = characteristics;
  return s;
}

static const ble_gatt_svc_def *services() {
  static ble_gatt_dsc_def input_ref[] = {report_reference(V_IN_REF), {}};
  static ble_gatt_dsc_def output_ref[] = {report_reference(V_OUT_REF), {}};
  static const ble_gatt_chr_def hid[] = {
      characteristic(U_HID_INFO, V_INFO, READ),
      characteristic(U_MAP, V_MAP, READ),
      characteristic(U_CONTROL, V_LEDS, BLE_GATT_CHR_F_WRITE_NO_RSP | WRITE_SEC),
      characteristic(U_PROTOCOL, V_PROTOCOL, READ | BLE_GATT_CHR_F_WRITE_NO_RSP | WRITE_SEC),
      characteristic(U_REPORT, V_KEYS, READ | NOTIFY, input_ref, &input_handle),
      characteristic(U_REPORT, V_LEDS, READ | BLE_GATT_CHR_F_WRITE | BLE_GATT_CHR_F_WRITE_NO_RSP | WRITE_SEC, output_ref),
      {}};
  static const ble_gatt_chr_def battery[] = {characteristic(U_LEVEL, V_BATTERY, BLE_GATT_CHR_F_READ), {}};
  static const ble_gatt_chr_def device[] = {characteristic(U_PNP, V_PNP, BLE_GATT_CHR_F_READ), {}};
  static const ble_gatt_svc_def all[] = {service(U_HID, hid), service(U_BATTERY, battery), service(U_DEVICE, device), {}};
  return all;
}

static void log_heap(const char *when) {
  ESP_LOGI(TAG, "%s: free heap %u, largest block %u", when, (unsigned) heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT),
           (unsigned) heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT));
}

static void host_task(void *) {
  nimble_port_run();  // returns after nimble_port_stop()
  nimble_port_freertos_deinit();
}

void BleKeyboard::setup() {
  instance = this;
  this->pref_ = global_preferences->make_preference<Bonds>(fnv1_hash("ble_keyboard_bonds"));
  this->disable_loop();
}

void BleKeyboard::start(uint8_t battery) {
  if (this->active_) return;
  log_heap("Before start");
  this->next_status_ = Status::FAILED;
  this->enable_loop();  // reports the status
  if (heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < MIN_FREE ||
      heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) < MIN_BLOCK) {
    ESP_LOGW(TAG, "Not enough memory for Bluetooth");
    return;
  }
  this->bonds_ = std::make_unique<Bonds>();
  if (!this->pref_.load(this->bonds_.get())) memset(this->bonds_.get(), 0, sizeof(Bonds));
  battery_level = battery;
  this->conn_ = BLE_HS_CONN_HANDLE_NONE;
  this->bonds_changed_ = false;
  this->head_ = this->count_ = 0;

  esp_err_t err = nimble_port_init();
  if (err != ESP_OK) {
    ESP_LOGE(TAG, "Bluetooth did not start: %s", esp_err_to_name(err));
    this->bonds_.reset();
    return;
  }
  ble_npl_callout_init(&collect_timer, nimble_port_get_dflt_eventq(),
                       [](ble_npl_event *) { instance->collect_bonds(); }, nullptr);
  ble_npl_event_init(&passkey_event, [](ble_npl_event *) { instance->inject_passkey(); }, nullptr);
  ble_hs_cfg.sync_cb = [] { instance->on_sync(); };
  ble_hs_cfg.store_status_cb = ble_store_util_status_rr;  // a fourth pairing replaces the oldest
  // The other side shows a code that has to be typed here. Without it anyone nearby could connect while the keyboard
  // waits and read along. The other way round (code on this display) fails on Android: for a keyboard it never asks for
  // the code but makes up its own (PIN_REQUEST in its BondStateMachine).
  ble_hs_cfg.sm_io_cap = BLE_SM_IO_CAP_KEYBOARD_ONLY;
  ble_hs_cfg.sm_bonding = 1;
  ble_hs_cfg.sm_mitm = 1;
  ble_hs_cfg.sm_sc = 1;
  ble_hs_cfg.sm_our_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_hs_cfg.sm_their_key_dist = BLE_SM_PAIR_KEY_DIST_ENC | BLE_SM_PAIR_KEY_DIST_ID;
  ble_svc_gap_init();
  ble_svc_gatt_init();
  int rc = ble_gatts_count_cfg(services());
  if (rc == 0) rc = ble_gatts_add_svcs(services());
  if (rc == 0) rc = ble_svc_gap_device_name_set(App.get_friendly_name().c_str());
  if (rc == 0) rc = ble_svc_gap_device_appearance_set(0x03C1);  // keyboard
  ble_store_config_init();
  if (rc != 0 || esp_nimble_enable(reinterpret_cast<void *>(host_task)) != ESP_OK) {
    ESP_LOGE(TAG, "Bluetooth keyboard did not start: %d", rc);
    ble_npl_callout_deinit(&collect_timer);
    ble_npl_event_deinit(&passkey_event);
    nimble_port_deinit();
    this->bonds_.reset();
    return;
  }
  this->next_status_ = Status::WAITING;
  this->active_ = true;
  log_heap("Started");
}

void BleKeyboard::stop() {
  if (this->status_ == Status::FAILED) {
    this->next_status_ = Status::OFF;
    this->enable_loop();
  }
  if (!this->active_) return;
  this->active_ = false;
  this->conn_ = BLE_HS_CONN_HANDLE_NONE;
  bool collect = ble_npl_callout_is_active(&collect_timer);
  ble_npl_callout_stop(&collect_timer);
  int rc = nimble_port_stop();  // disconnects and ends the host task
  if (rc == 0) {
    if (collect) this->collect_bonds();  // paired in the last seconds
    ble_npl_callout_deinit(&collect_timer);
    ble_npl_event_deinit(&passkey_event);
    rc = nimble_port_deinit();  // frees host and controller
  }
  if (rc != 0) {
    ESP_LOGE(TAG, "Bluetooth did not stop cleanly: %d", rc);
  }
  if (this->bonds_changed_.exchange(false)) {
    this->pref_.save(this->bonds_.get());
    global_preferences->sync();
  }
  this->bonds_.reset();
  this->next_status_ = Status::OFF;
  log_heap("Stopped");
}

void BleKeyboard::loop() {
  if (this->active_ && this->bonds_changed_.exchange(false)) {
    // ESPHome compares with the stored value and writes only if something changed
    this->pref_.save(this->bonds_.get());
    global_preferences->sync();
  }
  uint16_t conn = this->conn_;
  if (conn == BLE_HS_CONN_HANDLE_NONE) this->count_ = 0;
  while (this->count_ > 0) {
    const Report &r = this->queue_[this->head_];
    const uint8_t data[8] = {r.mods, 0, r.usage};
    os_mbuf *om = ble_hs_mbuf_from_flat(data, sizeof(data));
    // out of buffers: try again in the next loop, a lost release would repeat the key forever
    if (om == nullptr || ble_gatts_notify_custom(conn, input_handle, om) != 0) break;
    this->head_ = (this->head_ + 1) % QUEUE;
    this->count_--;
  }
  Status next = this->next_status_;
  if (next != this->status_) {
    this->status_ = next;
    this->state_trigger_.trigger();
  }
  if (!this->active_ && this->status_ == this->next_status_) this->disable_loop();
}

void BleKeyboard::send(uint8_t mods, uint8_t usage) {
  if (this->conn_ == BLE_HS_CONN_HANDLE_NONE) return;
  if (this->count_ == QUEUE) {  // the link has stalled: drop the text, but release all keys
    this->count_ = 0;
    mods = usage = 0;
  }
  this->queue_[(this->head_ + this->count_++) % QUEUE] = {mods, usage};
}

void BleKeyboard::enter_passkey(uint32_t passkey) {
  if (!this->active_) return;
  this->passkey_ = passkey;
  ble_npl_eventq_put(nimble_port_get_dflt_eventq(), &passkey_event);  // pairing runs in the host task
}

// ---------- NimBLE host task ----------

void BleKeyboard::inject_passkey() {
  ble_sm_io io{};
  io.action = BLE_SM_IOACT_INPUT;
  io.passkey = this->passkey_;
  int rc = ble_sm_inject_io(this->pairing_conn_, &io);
  if (rc != 0) {
    ESP_LOGW(TAG, "Code not accepted: %d", rc);
  }
}

void BleKeyboard::on_sync() {
  // Hand the pairings to the stack's own store, which lives in RAM (CONFIG_BT_NIMBLE_NVS_PERSIST is off)
  auto restore_key = [](const StoredKey &k, bool ours) {
    ble_store_value_sec v{};
    v.peer_addr.type = k.addr_type;
    memcpy(v.peer_addr.val, k.addr, 6);
    v.key_size = k.key_size;
    v.ediv = k.ediv;
    v.rand_num = k.rand;
    memcpy(v.ltk, k.ltk, 16);
    memcpy(v.irk, k.irk, 16);
    v.ltk_present = k.flags & 1;
    v.irk_present = (k.flags >> 1) & 1;
    v.authenticated = (k.flags >> 2) & 1;
    v.sc = (k.flags >> 3) & 1;
    int rc = ours ? ble_store_write_our_sec(&v) : ble_store_write_peer_sec(&v);
    if (rc != 0) {
      ESP_LOGW(TAG, "Pairing not restored: %d", rc);
    }
  };
  const Bonds &b = *this->bonds_;
  for (uint8_t i = 0; i < std::min(b.our_count, Bonds::MAX_KEYS); i++) restore_key(b.our[i], true);
  for (uint8_t i = 0; i < std::min(b.peer_count, Bonds::MAX_KEYS); i++) restore_key(b.peer[i], false);
  for (uint8_t i = 0; i < std::min(b.subscription_count, Bonds::MAX_SUBSCRIPTIONS); i++) {
    ble_store_value_cccd v{};
    v.peer_addr.type = b.subscriptions[i].addr_type;
    memcpy(v.peer_addr.val, b.subscriptions[i].addr, 6);
    v.chr_val_handle = b.subscriptions[i].handle;
    v.flags = b.subscriptions[i].flags;
    ble_store_write_cccd(&v);
  }
  this->advertise_();
}

// Copies the stack's pairings to bonds_; loop() stores them
void BleKeyboard::collect_bonds() {
  Bonds &b = *this->bonds_;
  memset(&b, 0, sizeof(b));
  auto add = [](int type, ble_store_value *value, void *arg) -> int {
    auto &out = *static_cast<Bonds *>(arg);
    if (type == BLE_STORE_OBJ_TYPE_CCCD) {
      if (out.subscription_count == Bonds::MAX_SUBSCRIPTIONS) return 1;
      auto &s = out.subscriptions[out.subscription_count++];
      s.addr_type = value->cccd.peer_addr.type;
      memcpy(s.addr, value->cccd.peer_addr.val, 6);
      s.handle = value->cccd.chr_val_handle;
      s.flags = value->cccd.flags;
      return 0;
    }
    bool ours = type == BLE_STORE_OBJ_TYPE_OUR_SEC;
    uint8_t &count = ours ? out.our_count : out.peer_count;
    if (count == Bonds::MAX_KEYS) return 1;
    StoredKey &k = (ours ? out.our : out.peer)[count++];
    const ble_store_value_sec &v = value->sec;
    k.addr_type = v.peer_addr.type;
    memcpy(k.addr, v.peer_addr.val, 6);
    k.key_size = v.key_size;
    k.ediv = v.ediv;
    k.rand = v.rand_num;
    if (v.ltk_present) memcpy(k.ltk, v.ltk, 16);
    if (v.irk_present) memcpy(k.irk, v.irk, 16);
    k.flags = v.ltk_present | (v.irk_present << 1) | (v.authenticated << 2) | (v.sc << 3);
    return 0;
  };
  for (int type : {BLE_STORE_OBJ_TYPE_OUR_SEC, BLE_STORE_OBJ_TYPE_PEER_SEC, BLE_STORE_OBJ_TYPE_CCCD})
    ble_store_iterate(type, add, &b);
  // Subscriptions come in the order the other side made them; sorted, the same set never causes a flash write
  std::sort(b.subscriptions, b.subscriptions + b.subscription_count,
            [](const StoredSubscription &x, const StoredSubscription &y) { return memcmp(&x, &y, sizeof(x)) < 0; });
  this->bonds_changed_ = true;
}

void BleKeyboard::advertise_() {
  ble_hs_adv_fields fields{};
  fields.flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP;
  fields.appearance = 0x03C1;
  fields.appearance_is_present = 1;
  fields.uuids16 = &U_HID;
  fields.num_uuids16 = 1;
  fields.uuids16_is_complete = 1;
  int rc = ble_gap_adv_set_fields(&fields);
  // the name has its own packet of 31 bytes, 2 of them header
  ble_hs_adv_fields response{};
  const char *name = ble_svc_gap_device_name();
  response.name = reinterpret_cast<const uint8_t *>(name);
  response.name_len = std::min<size_t>(strlen(name), 29);
  response.name_is_complete = strlen(name) <= 29;
  if (rc == 0) rc = ble_gap_adv_rsp_set_fields(&response);
  ble_gap_adv_params params{};
  params.conn_mode = BLE_GAP_CONN_MODE_UND;
  params.disc_mode = BLE_GAP_DISC_MODE_GEN;
  params.itvl_min = BLE_GAP_ADV_ITVL_MS(30);
  params.itvl_max = BLE_GAP_ADV_ITVL_MS(50);
  if (rc == 0)
    rc = ble_gap_adv_start(BLE_OWN_ADDR_PUBLIC, nullptr, BLE_HS_FOREVER, &params,
                           [](ble_gap_event *event, void *) { return instance->on_gap_event(event); }, nullptr);
  if (rc != 0 && ble_hs_is_enabled()) {
    ESP_LOGW(TAG, "Advertising failed: %d", rc);
  }
  this->next_status_ = Status::WAITING;
}

int BleKeyboard::on_gap_event(ble_gap_event *event) {
  ble_gap_conn_desc desc;
  switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
      if (event->connect.status != 0) this->advertise_();
      return 0;
    case BLE_GAP_EVENT_DISCONNECT:
      this->conn_ = BLE_HS_CONN_HANDLE_NONE;
      this->advertise_();
      return 0;
    case BLE_GAP_EVENT_PASSKEY_ACTION:
      if (event->passkey.params.action == BLE_SM_IOACT_INPUT) {
        this->pairing_conn_ = event->passkey.conn_handle;
        this->next_status_ = Status::PASSKEY;
      }
      return 0;
    case BLE_GAP_EVENT_REPEAT_PAIRING:  // the other side forgot the keyboard: replace the old pairing
      if (ble_gap_conn_find(event->repeat_pairing.conn_handle, &desc) == 0) ble_store_util_delete_peer(&desc.peer_id_addr);
      return BLE_GAP_REPEAT_PAIRING_RETRY;
    case BLE_GAP_EVENT_ENC_CHANGE:
      if (event->enc_change.status != 0) {
        ESP_LOGW(TAG, "Pairing or encryption failed: %d", event->enc_change.status);
        this->next_status_ = Status::WAITING;
      }
      return 0;
    case BLE_GAP_EVENT_SUBSCRIBE:
      if (event->subscribe.attr_handle != input_handle) return 0;
      if (event->subscribe.cur_notify && ble_gap_conn_find(event->subscribe.conn_handle, &desc) == 0 &&
          desc.sec_state.encrypted && desc.sec_state.authenticated) {
        this->conn_ = event->subscribe.conn_handle;
        this->next_status_ = Status::CONNECTED;
        ble_npl_callout_reset(&collect_timer, ble_npl_time_ms_to_ticks32(COLLECT_DELAY_MS));
      } else {
        this->conn_ = BLE_HS_CONN_HANDLE_NONE;
      }
      return 0;
    default: return 0;
  }
}

}  // namespace esphome::ble_keyboard
