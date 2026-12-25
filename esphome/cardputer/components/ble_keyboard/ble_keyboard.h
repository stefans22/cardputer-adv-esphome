// Bluetooth LE keyboard (HID over GATT) with NimBLE. start() loads controller and host, stop() unloads both and gives
// the memory back without a reboot. One connection, up to three pairings.
#pragma once
#include <atomic>
#include <memory>
#include <string>
#include "esphome/components/tca8418/tca8418.h"
#include "esphome/core/automation.h"
#include "esphome/core/component.h"
#include "esphome/core/defines.h"
#include "esphome/core/preferences.h"

struct ble_gap_event;

namespace esphome::ble_keyboard {

enum class Status : uint8_t { OFF, WAITING, PASSKEY, CONNECTED, FAILED };

// Pairings as stored in flash, independent of NimBLE's own structs. Zeroed before filling, so that equal content
// gives equal bytes and ESPHome skips the write.
struct __attribute__((packed)) StoredKey {
  uint8_t addr_type, addr[6], key_size, flags;
  uint16_t ediv;
  uint64_t rand;
  uint8_t ltk[16], irk[16];
};
struct __attribute__((packed)) StoredSubscription {
  uint8_t addr_type, addr[6];
  uint16_t handle, flags;
};
struct __attribute__((packed)) Bonds {
  static constexpr uint8_t MAX_KEYS = 3, MAX_SUBSCRIPTIONS = 9;
  uint8_t our_count, peer_count, subscription_count;
  StoredKey our[MAX_KEYS], peer[MAX_KEYS];
  StoredSubscription subscriptions[MAX_SUBSCRIPTIONS];
};

class BleKeyboard : public Component
#ifdef USE_BLE_KEYBOARD_LISTENER  // ESPHome before 2026.12
    ,
                    public tca8418::TCA8418Listener
#endif
{
 public:
  void setup() override;
  void loop() override;
  void on_shutdown() override { this->stop(); }

  // battery: percent, shown by some devices
  void start(uint8_t battery);
  void stop();
  bool is_active() const { return this->active_; }
  Status status() const { return this->status_; }
  // Answer to Status::PASSKEY: the code the other side shows
  void enter_passkey(uint32_t passkey);

  // One key with its HID modifiers, 0/0 = all keys released
  void send(uint8_t mods, uint8_t usage);

  // Every key event of the TCA8418
  void on_key(uint8_t key, bool pressed) {
    if (this->active_) this->key_trigger_.trigger(key, pressed);
  }
#ifdef USE_BLE_KEYBOARD_LISTENER
  void key_pressed(uint8_t key) override { this->on_key(key, true); }
  void key_released(uint8_t key) override { this->on_key(key, false); }
#endif
  Trigger<> *get_state_trigger() { return &this->state_trigger_; }
  Trigger<uint8_t, bool> *get_key_trigger() { return &this->key_trigger_; }

  // Called from the NimBLE host task
  void on_sync();
  int on_gap_event(ble_gap_event *event);
  void collect_bonds();
  void inject_passkey();

 protected:
  void advertise_();
  void set_status_(Status status);

  struct Report { uint8_t mods, usage; };
  static constexpr uint8_t QUEUE = 32;
  Report queue_[QUEUE];
  uint8_t head_{0}, count_{0};

  Trigger<> state_trigger_;
  Trigger<uint8_t, bool> key_trigger_;
  ESPPreferenceObject pref_;
  std::unique_ptr<Bonds> bonds_;  // only while active
  bool active_{false};
  Status status_{Status::OFF};    // as last reported by state_trigger_

  // written by the host task
  std::atomic<Status> next_status_{Status::OFF};
  std::atomic<uint32_t> passkey_{0};         // from the main loop to the host task
  std::atomic<uint16_t> pairing_conn_{0xFFFF};
  std::atomic<uint16_t> conn_{0xFFFF};  // set while the host has subscribed over an encrypted link
  std::atomic<bool> bonds_changed_{false};
};

}  // namespace esphome::ble_keyboard
