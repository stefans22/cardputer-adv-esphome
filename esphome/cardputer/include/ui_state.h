// State machine and keyboard layout of the Cardputer remote.
// Deliberately free of ESPHome dependencies so tests/test_ui_state.cpp can check it on the host.
#pragma once
#include <cstdint>
#include <string>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <vector>

namespace ui {

// Language of the on-device texts, set once at boot from the `language` substitution.
enum class Lang : uint8_t { EN, DE };
inline Lang &language() {
  static Lang l = Lang::EN;
  return l;
}
inline void set_language(const std::string &code) { language() = code == "de" ? Lang::DE : Lang::EN; }
inline const char *tr(const char *en, const char *de) { return language() == Lang::DE ? de : en; }

enum Mod : uint8_t { FN = 1, SHIFT = 2, CTRL = 4, OPT = 8, ALT = 16 };
enum class Key : uint8_t { None, Char, Enter, Tab, Backspace, Delete, Escape, Up, Down, Left, Right, Modifier };
// Keyboard layers as printed on the keys (ADR 0016). Every view puts Fn or Abc on top, modifiers bring up the others.
enum class Layer : uint8_t { Fn, Abc, Shift, Ctrl, Opt, Alt };
// Keyboard: starts the Bluetooth keyboard. Tv: control view of an Apple TV. Text: for a text field that is open there
enum class View : uint8_t { Favorites, Control, Music, Search, Assist, Keyboard, Tv, Text };
// Push-to-talk phases
enum class Voice : uint8_t { Idle, Listening, Thinking, Replying, Error };
// Bluetooth keyboard, same order as ble_keyboard::Status
enum class Keyboard : uint8_t { Off, Waiting, Passkey, Connected, Failed };
// Link to Home Assistant. Updating: connected, but the states shown are still the ones from before
enum class Link : uint8_t { Offline, Updating, Ready };
// Text in the status bar while not everything is connected
enum class Notice : uint8_t { None, Connecting, NoHomeAssistant, NoWifi };

struct Input {
  Key key = Key::None;
  char ch = 0;      // only for Key::Char
  bool fn = false;  // pressed with Fn (tells Fn+arrow apart from the plain key)
  uint8_t mods = 0;  // all modifiers that apply to this key
};

// TCA8418 as 7 rows x 8 columns, index = row * 8 + column.
// Layout taken from the Cardputer-Adv keyboard driver (crate cardputer-adv-keyboard 0.2.6).
// \x01 Fn, \x02 Shift, \x03 Ctrl, \x04 Opt, \x05 Alt, \t Tab, \b Backspace, \n Enter.
constexpr const char *KEYS_NORMAL =
    "`\t\x01\x03" "1q\x02\x04" "2wa\x05" "3esz" "4rdx" "5tfc" "6ygv" "7uhb"
    "8ijn" "9okm" "0pl," "-[;." "=]'/" "\b\\\n ";
constexpr const char *KEYS_SHIFT =
    "~\t\x01\x03" "!Q\x02\x04" "@WA\x05" "#ESZ" "$RDX" "%TFC" "^YGV" "&UHB"
    "*IJN" "(OKM" ")PL<" "_{:>" "+}\"?" "\b|\n ";

// ESPHome numbers matrix keys as row * 10 + column + 1.
inline char base_char(uint8_t key_number, bool shift) {
  if (key_number < 1) return 0;
  uint8_t row = (key_number - 1) / 10, col = (key_number - 1) % 10;
  if (row >= 7 || col >= 8) return 0;
  return (shift ? KEYS_SHIFT : KEYS_NORMAL)[row * 8 + col];
}

inline Input decode(uint8_t key_number, uint8_t mods) {
  Input in;
  in.fn = mods & FN;
  in.mods = mods;
  char c = base_char(key_number, false);
  if (c == 0) return in;
  if (c >= 1 && c <= 5) { in.key = Key::Modifier; return in; }
  if (in.fn) {  // the Fn layer wins over Shift
    switch (c) {
      case '`': in.key = Key::Escape; return in;
      case '\\': case '\b': in.key = Key::Delete; return in;
      case ';': in.key = Key::Up; return in;
      case '.': in.key = Key::Down; return in;
      case ',': in.key = Key::Left; return in;
      case '/': in.key = Key::Right; return in;
    }
  }
  switch (c) {
    case '\t': in.key = Key::Tab; return in;
    case '\b': in.key = Key::Backspace; return in;
    case '\n': in.key = Key::Enter; return in;
  }
  in.key = Key::Char;
  in.ch = base_char(key_number, mods & SHIFT);
  return in;
}

inline std::string describe(const Input &in) {
  std::string p = in.fn ? "Fn+" : "";
  switch (in.key) {
    case Key::Char: return p + "'" + std::string(1, in.ch) + "'";
    case Key::Enter: return p + "Enter";
    case Key::Tab: return p + "Tab";
    case Key::Backspace: return p + "Backspace";
    case Key::Delete: return p + "Del";
    case Key::Escape: return p + "Esc";
    case Key::Up: return p + "Up";
    case Key::Down: return p + "Down";
    case Key::Left: return p + "Left";
    case Key::Right: return p + "Right";
    case Key::Modifier: return "Modifier";
    default: return "?";
  }
}

inline const char *view_name(View v) {
  switch (v) {
    case View::Favorites: return "Favorites";
    case View::Control: return "Control";
    case View::Music: return "Music";
    case View::Search: return "Search";
    case View::Assist: return "Assist";
    case View::Keyboard: return "Keyboard";
    case View::Tv: return "TV";
    case View::Text: return "Text";
  }
  return "";
}


// ---------- Data from Home Assistant ----------

struct Favorite {
  std::string entity, name, icon, state, text;  // text: ready-made status text from HA, e.g. "80 %"
  float level = 0;                              // main value (brightness %, target temperature, volume %, position %),
                                                // -1 if unknown
  // Only in the control view of a light:
  int color = -2;   // position in the palette (COLORS in ui_draw.h), -1 = another color or white, -2 = not supported
  int kelvin = -1;  // color temperature, 0 = not in use, -1 = not supported
  float white = 0;  // the same as percent of the light's range
};
struct Player { std::string entity, name; };
struct Tv { std::string remote, name, player, field; };  // Apple TV: remote entity, name, media player, text field
struct NowPlaying {
  std::string state, title, artist, album;
  float position = 0, duration = 0, volume = 0;  // seconds, seconds, 0..1
  uint32_t at_ms = 0;                             // millis() on receipt, to advance the progress bar
};
// Command for Home Assistant, see command_action in custom_components/cardputer_remote/entries.py
struct Command { std::string command, entity; float value = 0; };

inline std::vector<std::string> split(const std::string &s, char sep = ';') {
  std::vector<std::string> out;
  size_t start = 0;
  for (size_t i = 0; i <= s.size(); i++)
    if (i == s.size() || s[i] == sep) { out.push_back(s.substr(start, i - start)); start = i + 1; }
  return out;
}

inline std::string domain_of(const std::string &entity) { return entity.substr(0, entity.find('.')); }

// Entry "entity_id;name;icon;state;text;value" (state onwards optional, as in the YAML fallback); lights in the control
// view add ";color;kelvin/percent"
inline Favorite parse_favorite(const std::string &item) {
  auto f = split(item);
  f.resize(8);
  Favorite fav{f[0], f[1].empty() ? f[0] : f[1], f[2], f[3], f[4]};
  fav.level = f[5].empty() ? -1 : std::strtof(f[5].c_str(), nullptr);
  if (!f[6].empty()) fav.color = atoi(f[6].c_str());
  size_t slash = f[7].find('/');
  if (slash != std::string::npos) {
    fav.kelvin = atoi(f[7].c_str());
    fav.white = std::strtof(f[7].c_str() + slash + 1, nullptr);
  }
  return fav;
}

// States drawn grey as "off/idle"
inline bool is_active(const std::string &state) {
  for (const char *off : {"", "off", "idle", "paused", "standby", "closed", "locked", "unavailable", "unknown"})
    if (state == off) return false;
  return true;
}

inline std::string utf8(uint32_t cp) {
  std::string o;
  if (cp < 0x80) o += char(cp);
  else if (cp < 0x800) { o += char(0xC0 | (cp >> 6)); o += char(0x80 | (cp & 0x3F)); }
  else if (cp < 0x10000) { o += char(0xE0 | (cp >> 12)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
  else { o += char(0xF0 | (cp >> 18)); o += char(0x80 | ((cp >> 12) & 0x3F)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
  return o;
}

// MDI subset. Every icon here must also be listed under font_icons/glyphs in ui.yaml (not checked by the host test).
struct IconCode { const char *name; uint32_t cp; };
constexpr IconCode ICONS[] = {
    {"lightbulb", 0xF0335}, {"ceiling-light", 0xF0769}, {"lamp", 0xF06B5}, {"floor-lamp", 0xF08DD},
    {"led-strip-variant", 0xF1051}, {"thermometer", 0xF050F}, {"radiator", 0xF0438}, {"heat-wave", 0xF1A45},
    {"music", 0xF075A}, {"speaker", 0xF04C3}, {"speaker-multiple", 0xF0D38}, {"television", 0xF0502},
    {"lock", 0xF033E}, {"lock-open", 0xF033F}, {"lock-open-variant", 0xF0FC6}, {"power", 0xF0425},
    {"fan", 0xF0210}, {"window-shutter", 0xF111C}, {"blinds", 0xF00AC}, {"window-open", 0xF05B1},
    {"door", 0xF081A}, {"garage", 0xF06D9}, {"home", 0xF02DC}, {"toggle-switch", 0xF0521}, {"flash", 0xF0241},
    {"robot-vacuum", 0xF070D}, {"water", 0xF058C}, {"motion-sensor", 0xF0D91}, {"palette", 0xF03D8},
    {"script-text", 0xF0BC2}, {"gesture-tap-button", 0xF12A8}, {"star", 0xF04CE},
    {"play", 0xF040A}, {"pause", 0xF03E4}, {"skip-next", 0xF04AD}, {"skip-previous", 0xF04AE},
    {"volume-high", 0xF057E}, {"chevron-left", 0xF0141}, {"chevron-right", 0xF0142},
    {"microphone", 0xF036C}, {"robot-outline", 0xF167A}, {"alert-circle-outline", 0xF05D6}, {"magnify", 0xF0349},
    {"remote-tv", 0xF0EC5}, {"bluetooth", 0xF00AF}, {"keyboard", 0xF030C}, {"home-off", 0xF1A46},
};

inline uint32_t icon_code(const std::string &name) {
  std::string n = name.rfind("mdi:", 0) == 0 ? name.substr(4) : name;
  for (const auto &i : ICONS)
    if (n == i.name) return i.cp;
  return 0;
}

// Icon from HA, else a default per domain, else a star
inline std::string icon_for(const Favorite &f) {
  uint32_t cp = icon_code(f.icon);
  if (!cp) {
    std::string d = domain_of(f.entity);
    const char *def = d == "light" ? "lightbulb" : d == "climate" ? "thermometer" : d == "media_player" ? "speaker"
                    : d == "lock" ? (f.state == "unlocked" ? "lock-open" : "lock") : d == "cover" ? "window-shutter"
                    : d == "fan" ? "fan" : d == "switch" ? "power" : d == "input_boolean" ? "toggle-switch"
                    : d == "script" ? "script-text" : d == "scene" ? "palette" : d == "button" ? "gesture-tap-button"
                    : "star";
    cp = icon_code(def);
  }
  return utf8(cp);
}

// Readable name of a Home Assistant domain in the current language; unknown domains stay as they are
inline std::string domain_label(const std::string &d) {
  struct Name { const char *domain, *en, *de; };
  static constexpr Name NAMES[] = {
      {"light", "Light", "Licht"}, {"switch", "Switch", "Schalter"}, {"cover", "Cover", "Rollladen"},
      {"climate", "Climate", "Heizung"}, {"media_player", "Media", "Medien"}, {"fan", "Fan", "Lüfter"},
      {"lock", "Lock", "Schloss"}, {"scene", "Scene", "Szene"}, {"script", "Script", "Skript"},
      {"input_boolean", "Toggle", "Schalter"}, {"button", "Button", "Taster"}, {"input_button", "Button", "Taster"},
      {"sensor", "Sensor", "Sensor"}, {"binary_sensor", "Sensor", "Sensor"}, {"vacuum", "Vacuum", "Sauger"},
      {"automation", "Automation", "Automation"}, {"valve", "Valve", "Ventil"}, {"humidifier", "Humidifier", "Befeuchter"},
  };
  for (const auto &n : NAMES)
    if (d == n.domain) return tr(n.en, n.de);
  return d;
}

// Lower case for searching: ASCII and the German umlauts (UTF-8)
inline std::string lower(const std::string &in) {
  std::string o = in;
  for (size_t i = 0; i < o.size(); i++) {
    unsigned char c = o[i];
    if (c >= 'A' && c <= 'Z') o[i] = char(c + 32);
    else if (c == 0xC3 && i + 1 < o.size()) {
      unsigned char d = o[i + 1];
      if (d == 0x84 || d == 0x96 || d == 0x9C) o[i + 1] = char(d + 0x20);  // Ä Ö Ü -> ä ö ü
      i++;
    }
  }
  return o;
}

// Decides when the battery is empty. Needs three readings in a row below the threshold (the sensor reports once a
// minute, already averaged), ignores implausible readings (wrong measurement), and never triggers while the voltage
// rises, which means the charger is connected.
struct LowBattery {
  float threshold;
  int below = 0;
  float last = 0;
  bool update(float volts) {
    if (!(volts > 2.5f && volts < 4.5f)) return false;  // NaN or implausible: ignore
    bool rising = last > 0 && volts > last + 0.01f;
    last = volts;
    if (rising || volts >= threshold) {
      below = 0;
      return false;
    }
    return ++below >= 3;
  }
};

// Guesses from the battery voltage whether the device is charging: the Cardputer-Adv has no charge-status pin.
// The load hangs directly on the cell (no power path), so plugging in lifts the voltage at once by charge current x
// internal resistance (tens of mV) and unplugging drops it. A jump counts once the next reading confirms it; a slow
// rise or fall catches what the jumps miss. Fed every 5 s, only while no sound changes the load.
// A charger never lets the voltage fall: SAG below the peak since charging was detected ends a wrong guess, so it
// cannot keep the device awake on battery for long. Not detectable: a full battery plugged in while asleep.
struct ChargeDetector {
  static constexpr float JUMP = 0.025f;          // V between two readings
  static constexpr float DRIFT = 0.015f;         // V over DRIFT_MS without a jump
  static constexpr uint32_t DRIFT_MS = 300000;   // 5 min
  static constexpr float SAG = 0.03f;            // V below the peak
  bool charging = false;
  float last = 0, base = 0, before = 0, peak = 0;
  uint32_t base_ms = 0;
  int pending = 0;  // direction of an unconfirmed jump
  // quiet: no sound now or in the last seconds and not right after boot; sound changes the load as much as a charger
  bool update(float v, uint32_t ms, bool quiet) {
    bool was = charging;
    if (!(v > 2.5f && v < 4.5f)) return false;  // NaN or implausible: ignore
    if (!quiet || last == 0) {
      restart(v, ms);
    } else if (pending) {
      float d = v - before;
      if (pending > 0 ? d >= JUMP : d <= -JUMP) {
        charging = pending > 0;
        restart(v, ms);
      }
      pending = 0;
      last = v;
    } else if (v - last >= JUMP || last - v >= JUMP) {
      pending = v > last ? 1 : -1;
      before = last;
      last = v;
    } else {
      last = v;
      if (ms - base_ms >= DRIFT_MS) {
        if (v - base >= DRIFT) charging = true;
        if (base - v >= DRIFT) charging = false;
        restart(v, ms);
      }
    }
    if (charging && quiet) {
      if (!was || v > peak) peak = v;
      if (v < peak - SAG) charging = false;
    }
    return charging != was;
  }
  // after deep sleep: compare the first readings with the voltage from before the sleep
  void restore(float volts, bool was_charging) {
    charging = was_charging;
    last = base = peak = volts;
    base_ms = 0;
    pending = 0;
  }
  void restart(float v, uint32_t ms) {
    last = base = v;
    base_ms = ms;
    pending = 0;
  }
};

struct State {
  static constexpr uint8_t ROWS = 5;  // rows per page in list views
  static constexpr size_t INPUT_LIMIT = 64;
  View view = View::Favorites;
  uint32_t now_ms = 0;  // millis() of the current key, set before every call that handles one
  uint8_t cursor = 0;  // selected favorite
  std::string input;
  size_t caret = 0;    // text cursor in input

  // ---------- Modifiers and layers ----------
  // A modifier applies while it is held, or tapped once for the next key. A second tap or LATCH_MS end that.
  static constexpr uint32_t TAP_MS = 400, LATCH_MS = 5000;
  uint8_t mods = 0;     // held
  uint8_t latched = 0;  // tapped, for the next key
  uint8_t tapping = 0;  // held modifier that no other key has used yet
  uint32_t mod_ms = 0;  // when it was pressed or latched

  bool bluetooth_typing() const { return keyboard != Keyboard::Off && keyboard != Keyboard::Failed; }
  // Input fields; everywhere else letters open the search
  bool has_input() const { return view == View::Search || view == View::Assist || view == View::Text; }
  // Views with Fn on top: arrows and Esc work directly. The search does not need the characters on these keys.
  bool fn_on_top() const { return !bluetooth_typing() && view != View::Assist && view != View::Text; }

  Layer layer() const {
    if (talking) return Layer::Opt;
    uint8_t m = mods | latched;
    if (bluetooth_typing()) {
      if (m & CTRL) return Layer::Ctrl;
      if (m & OPT) return Layer::Opt;
      if (m & ALT) return Layer::Alt;
    }
    if (m & FN) return Layer::Fn;
    if (m & SHIFT) return Layer::Shift;
    return fn_on_top() ? Layer::Fn : Layer::Abc;
  }

  // Modifier pressed or released. Returns true if another layer is on top now.
  bool set_mod(Mod m, bool on, uint32_t now) {
    Layer before = layer();
    if (on) {
      mods |= m;
      tapping = m;
      mod_ms = now;
    } else {
      mods &= ~m;
      // Ctrl, Alt and Opt only mean something to a Bluetooth device; Fn changes nothing where it is on top anyway
      bool useful = bluetooth_typing() || m == SHIFT || (m == FN && !fn_on_top());
      if (tapping == m && useful && now - mod_ms < TAP_MS) {
        latched ^= m;
        mod_ms = now;
      }
      tapping = 0;
    }
    return layer() != before;
  }

  // Call regularly: forgets a tapped modifier after a while. Returns true if another layer is on top now.
  bool expire_mods(uint32_t now) {
    if (!latched || now - mod_ms < LATCH_MS) return false;
    Layer before = layer();
    latched = 0;
    return layer() != before;
  }

  // Modifiers for the key that was just pressed; uses up the tapped ones unless the key is a modifier itself
  uint8_t take_mods(uint8_t key_number) {
    if (decode(key_number, 0).key == Key::Modifier) return 0;
    uint8_t m = mods | latched;
    latched = tapping = 0;
    return m;
  }

  ChargeDetector charge;

  // Until Home Assistant has sent the favorites, the states on the display may be out of date (snapshot, lost connection)
  Link link = Link::Offline;
  // Polled. Returns true if the screen changes.
  bool set_connected(bool connected) {
    was_connected_ |= connected;
    if (connected == (link != Link::Offline)) return false;
    link = connected ? Link::Updating : Link::Offline;
    return true;
  }
  // HA has connected again before the old connection was noticed as lost
  void reconnected() {
    if (link == Link::Ready) link = Link::Updating;
  }
  static constexpr uint32_t CONNECT_MS = 15000;
  // What the status bar says instead of the tab's name. Polled after set_connected; returns true if it changes.
  bool update_notice(bool wifi, uint32_t now) {
    const Notice before = notice_;
    // Every wake-up starts without a connection, that is not an error yet
    const bool starting = !was_connected_ && now < CONNECT_MS;
    notice_ = link == Link::Ready ? Notice::None
              : link == Link::Updating || starting ? Notice::Connecting
              : wifi ? Notice::NoHomeAssistant : Notice::NoWifi;
    return notice_ != before;
  }
  Notice notice() const { return link == Link::Ready ? Notice::None : notice_; }

  std::vector<Favorite> favorites;
  bool favorites_from_ha = false;
  std::vector<Player> players;
  size_t player = 0;         // active Music Assistant player
  bool player_list = false;  // player picker open in the music view
  size_t list_cursor = 0;
  NowPlaying np;

  // Assist: one history of spoken and typed questions and their answers
  struct ChatEntry { bool user; std::string text; };
  static constexpr size_t MAX_CHAT = 8;
  std::vector<ChatEntry> chat;
  size_t chat_scroll = 0;  // lines scrolled up
  Voice voice = Voice::Idle;
  // Input history of typed questions (not kept across reboots), Fn + up/down
  static constexpr size_t MAX_HISTORY = 10;
  std::vector<std::string> history;
  int history_pos = -1;       // -1 = new input, 0 = last question, 1 = the one before ...
  std::string history_draft;  // unfinished input saved before browsing

  void add_chat(bool user, const std::string &text) {
    if (text.empty()) return;
    chat.push_back({user, text});
    if (chat.size() > MAX_CHAT) chat.erase(chat.begin());
    chat_scroll = 0;
  }

  bool talking = false;  // Opt is held to talk
  void ptt_start() {
    talking = true;
    voice = Voice::Listening;
  }
  // Only once it is clear that Opt was not just tapped
  void ptt_show() {
    if (view != View::Assist) open_tab(View::Assist);
  }
  // HA detected the end of speech
  void ptt_stop() {
    if (voice == Voice::Listening) voice = Voice::Thinking;
  }

  // Outputs for the YAML side, collected after every key
  bool has_command = false;
  Command command;
  bool player_changed = false;
  bool has_question = false;  // typed question for the assistant
  std::string question;
  bool active_entity_changed = false;  // control view opened/closed, HA should send the state

  // ---------- Text field on a TV ----------
  enum class TextStatus : uint8_t { None, Sending, Sent, Failed };
  std::string field_entity, field_name;  // open text field; empty = none
  std::string text_out;                  // sent text until HA takes it
  std::string text_error;
  TextStatus text_status = TextStatus::None;
  bool text_unsent = false;              // typed since the last Enter
  bool has_text = false;                 // output: tell HA that text_out is ready
  View text_back = View::Tv;             // shown when the field closes, and after Esc

  // HA reports the open text field. Opens the view only from a list, never during typing, talking or adjusting.
  void set_text_field(const std::string &entity, const std::string &name) {
    bool same = entity == field_entity;
    field_entity = entity;
    field_name = name;
    if (same) return;
    text_draft.clear();
    if (view == View::Text) {
      // With unsent text the view stays: the next keys would otherwise toggle favorites
      if (entity.empty() && !text_unsent) open_tab(text_back);
      return;
    }
    bool list = view == View::Favorites || (view == View::Music && !player_list) || view == View::Keyboard ||
                (view == View::Tv && field_on_tv());
    if (!entity.empty() && list && (voice == Voice::Idle || voice == Voice::Error)) open_text();
  }

  // The open text field belongs to the Apple TV in the remote
  bool field_on_tv() const { return !field_entity.empty() && tv < tvs.size() && tvs[tv].field == field_entity; }

  std::string take_text() {
    std::string t;
    t.swap(text_out);
    return t;
  }

  void set_text_result(const std::string &error) {
    if (text_status != TextStatus::Sending) return;  // edited or left in the meantime
    text_status = error.empty() ? TextStatus::Sent : TextStatus::Failed;
    text_error = error;
    if (!error.empty()) text_unsent = true;
  }

  // ---------- Bluetooth keyboard ----------
  Keyboard keyboard = Keyboard::Off;  // covers all views while it is on
  std::string keyboard_code;          // typed when pairing, shown by the tablet or phone
  bool keyboard_requested = false;    // output: start it

  // ---------- Apple TV remote ----------
  std::vector<Tv> tvs;
  size_t tv = 0;                  // the one the keys go to
  View tv_back = View::Favorites;  // where it was opened: Favorites or Search

  // "remote entity;name;media player;text field sensor" each
  void set_tvs(const std::vector<std::string> &items) {
    std::string old = tv < tvs.size() ? tvs[tv].remote : "";
    tvs.clear();
    tv = SIZE_MAX;
    for (const auto &i : items) {
      auto f = split(i);
      f.resize(4);
      if (f[0] == old) tv = tvs.size();
      if (!f[0].empty()) tvs.push_back({f[0], f[1].empty() ? f[0] : f[1], f[2], f[3]});
    }
    if (tv >= tvs.size() && view == View::Tv) home();
  }

  // Key while the pairing code is entered. Returns true when it is complete and confirmed with Enter.
  bool code_key(const Input &in) {
    if (in.key == Key::Char && !in.fn && in.ch >= '0' && in.ch <= '9' && keyboard_code.size() < 6) keyboard_code += in.ch;
    if (in.key == Key::Backspace && !keyboard_code.empty()) keyboard_code.pop_back();
    return in.key == Key::Enter && keyboard_code.size() == 6;
  }

  // ---------- Search ----------
  // Home Assistant searches (custom_components/cardputer_remote/search.py) and sends only the best matches
  static constexpr size_t MAX_MATCHES = 12;
  enum class Search : uint8_t { Idle, Waiting, Done, Failed };
  Search search = Search::Idle;
  uint32_t search_id = 0;         // of the last request; answers to earlier ones are dropped
  uint32_t search_ms = 0;         // when it was typed
  bool search_requested = false;  // output: send the input to HA
  bool open_match = false;        // Enter came before the answer: open the match as soon as it is there
  std::vector<Favorite> hits;     // best match first; the previous ones stay visible until the answer arrives
  size_t hit_cursor = 0;
  std::string suggestion;         // rest of the best name matching the input (grey after the cursor)
  // ---------- Control view ----------
  static constexpr uint32_t DIGIT_LOCK_MS = 500;
  static constexpr int COLOR_COUNT = 9;
  enum class Row : uint8_t { Level, Color, White };
  Favorite detail;             // entity in the control view
  bool detail_active = false;
  bool from_search = false;    // Esc leads back to the search
  uint8_t row = 0;             // selected row, see rows()
  uint32_t opened_ms = 0;      // digits set values only DIGIT_LOCK_MS later: a double press must not change anything

  // What the control view can change; only lights have more than one row
  std::vector<Row> rows() const {
    std::vector<Row> r{Row::Level};
    if (detail.color > -2) r.push_back(Row::Color);
    if (detail.kelvin >= 0) r.push_back(Row::White);
    return r;
  }
  Row selected_row() const {
    auto r = rows();
    return r[row < r.size() ? row : 0];
  }
  bool media_detail() const { return detail_active && domain_of(detail.entity) == "media_player"; }
  bool shows_media() const { return view == View::Music || (view == View::Control && media_detail()); }
  // Player whose title HA sends: the one in the control view, otherwise the one of the music tab
  std::string shown_player() const { return media_detail() ? detail.entity : active_player(); }

  void start_search() {
    hit_cursor = 0;
    open_match = false;
    if (input.empty()) {
      hits.clear();
      search = Search::Idle;
    } else {
      search_id++;
      search = Search::Waiting;
      search_ms = now_ms;
      search_requested = true;
    }
    update_suggestion();
  }

  // HA is connected (again): an unanswered request has to be sent once more
  bool repeat_search() {
    if (view != View::Search || (search != Search::Waiting && search != Search::Failed)) return false;
    search = Search::Waiting;
    return true;
  }

  // Entries as in set_favorites. Set now_ms before, the match may open. Returns true if the screen changes.
  bool set_matches(uint32_t request, const std::vector<std::string> &items) {
    if (request != search_id || (search != Search::Waiting && search != Search::Failed)) return false;
    hits.clear();
    for (const auto &i : items)
      if (!i.empty() && hits.size() < MAX_MATCHES) hits.push_back(parse_favorite(i));
    if (hit_cursor >= hits.size()) hit_cursor = hits.empty() ? 0 : hits.size() - 1;
    search = Search::Done;
    update_suggestion();
    if (open_match && view == View::Search && !talking && !hits.empty()) open_detail(hits[hit_cursor], true);
    open_match = false;
    return view == View::Search || view == View::Control || view == View::Tv;
  }

  bool search_timeout() {
    if (search != Search::Waiting) return false;
    search = Search::Failed;
    open_match = false;
    hits.clear();
    suggestion.clear();
    return view == View::Search;
  }

  // State of the entity in the control view
  bool set_detail(const std::string &item) {
    Favorite f = parse_favorite(item);
    if (!detail_active || f.entity != detail.entity) return false;
    detail = f;
    return true;
  }

  std::string active_entity() const { return detail_active ? detail.entity : ""; }

  // ---------- Snapshot for deep sleep (kept in RTC memory, never in flash) ----------
  // Favorites and players in the formats HA sends, sections separated by \x1e, entries by \x1f.
  std::string snapshot() const {
    std::string out;
    char level[16];
    for (const auto &f : favorites) {
      snprintf(level, sizeof(level), "%g", f.level);
      out += f.entity + ";" + f.name + ";" + f.icon + ";" + f.state + ";" + f.text + ";" + level + '\x1f';
    }
    out += '\x1e';
    for (const auto &p : players) out += p.entity + ";" + p.name + '\x1f';
    return out;
  }

  // Lists from a snapshot; HA replaces them as soon as it is connected again
  void restore(const std::string &snap) {
    auto sections = split(snap, '\x1e');
    sections.resize(2);
    auto items = [](const std::string &s) {
      auto v = split(s, '\x1f');
      if (!v.empty() && v.back().empty()) v.pop_back();
      return v;
    };
    set_favorites(items(sections[0]), false);
    set_players(items(sections[1]));
  }

  // Suggest the rest of the best name only if it starts with the whole input
  void update_suggestion() {
    suggestion.clear();
    if (input.empty() || hits.empty() || caret != input.size()) return;
    const std::string &name = hits[0].name;
    if (lower(name).rfind(lower(input), 0) == 0) suggestion = name.substr(input.size());
  }

  static constexpr size_t MAX_FAVORITES = 5;  // fit on one page
  // Up to three favorites are shown as large icons side by side: there left/right selects and up/down changes the value
  bool tiles() const { return !favorites.empty() && favorites.size() <= 3; }

  // In the order chosen in HA. from_ha=false: fallback from favorites.yaml.
  void set_favorites(const std::vector<std::string> &items, bool from_ha = true) {
    if (!from_ha && favorites_from_ha) return;
    favorites.clear();
    for (const auto &i : items) {
      if (favorites.size() >= MAX_FAVORITES) break;
      if (!i.empty()) favorites.push_back(parse_favorite(i));
    }
    favorites_from_ha = from_ha;
    if (from_ha && link == Link::Updating) link = Link::Ready;  // not if Offline: the next poll has to say hello first
    if (cursor >= favorites.size()) cursor = favorites.empty() ? 0 : favorites.size() - 1;
  }

  // "entity_id;name"; the active player stays active if it still exists.
  void set_players(const std::vector<std::string> &items) {
    std::string old = active_player();
    players.clear();
    for (const auto &i : items) {
      auto f = split(i);
      f.resize(2);
      if (!f[0].empty()) players.push_back({f[0], f[1].empty() ? f[0] : f[1]});
    }
    player = 0;
    for (size_t i = 0; i < players.size(); i++)
      if (players[i].entity == old) player = i;
    if (active_player() != old) select_player(player);
  }

  // Only for the player on the display; replies about a previously selected one are dropped.
  bool set_now_playing(const std::string &entity, const NowPlaying &n) {
    if (entity != shown_player()) return false;
    np = n;
    return true;
  }

  std::string active_player() const { return player < players.size() ? players[player].entity : ""; }

  const Favorite *selected() const {
    if (detail_active) return &detail;
    return cursor < favorites.size() ? &favorites[cursor] : nullptr;
  }

  float position_now(uint32_t now_ms) const {
    float p = np.position + (np.state == "playing" ? (now_ms - np.at_ms) / 1000.0f : 0);
    return np.duration > 0 && p > np.duration ? np.duration : p;
  }

  bool take_command(Command &out) {
    if (!has_command) return false;
    out = command;
    has_command = false;
    return true;
  }

  // G0, from everywhere: back to the start. Unfinished text stays in Assist and in the text field.
  void home() {
    open_tab(View::Favorites);
    cursor = 0;
  }

  void move(int delta) {
    int n = favorites.empty() ? 1 : int(favorites.size());
    int c = int(cursor) + delta;
    cursor = c < 0 ? 0 : (c >= n ? n - 1 : c);
  }

  // Tabs in tab bar order; the control view belongs to where it was opened
  int tab_index() const {
    View v = view == View::Text ? text_back : view;
    switch (v == View::Tv ? tv_back : v) {
      case View::Control: return from_search ? 1 : 0;
      case View::Search: return 1;
      case View::Assist: return 2;
      case View::Music: return 3;
      case View::Keyboard: return 4;
      default: return 0;
    }
  }

  void open_detail(const Favorite &f, bool search) {
    for (size_t i = 0; i < tvs.size(); i++) {
      if (tvs[i].player != f.entity && tvs[i].remote != f.entity) continue;
      tv = i;  // an Apple TV: its control view is the remote, or the text input while a text field is open
      tv_back = search ? View::Search : View::Favorites;
      view = View::Tv;
      if (field_on_tv()) open_text();
      return;
    }
    detail = f;
    detail_active = true;
    from_search = search;
    row = 0;
    opened_ms = now_ms;
    active_entity_changed = true;
    if (media_detail()) np = NowPlaying{};
    view = View::Control;
  }

  void close_detail() {
    if (!detail_active) return;
    if (media_detail()) np = NowPlaying{};
    detail_active = false;
    active_entity_changed = true;
  }

  // Unfinished text, kept in RAM only while another view is open
  std::string assist_draft, text_draft;

  void open_tab(View v) {
    close_detail();
    if (view == View::Assist) assist_draft = input;
    if (view == View::Text) text_draft = text_unsent && !field_entity.empty() ? input : "";
    view = v;
    search = Search::Idle;
    hits.clear();
    suggestion.clear();
    input = v == View::Assist ? assist_draft : v == View::Text ? text_draft : "";
    caret = input.size();
    history_pos = -1;
    player_list = false;
    text_unsent = v == View::Text && !input.empty();
    text_status = TextStatus::None;
  }

  // Text field on the TV; afterwards back to where it opened
  void open_text() {
    text_back = view;
    open_tab(View::Text);
  }

  // Returns true if the screen changes.
  bool handle(Input in) {
    if (in.key == Key::None || in.key == Key::Modifier) return false;
    // Ctrl, Alt and Opt belong to the Bluetooth keyboard; here such a combination must not switch anything
    if (talking || (in.mods & (CTRL | ALT | OPT))) return false;
    if (in.key == Key::Tab) {  // next tab, with Shift the previous one
      static constexpr View order[] = {View::Favorites, View::Search, View::Assist, View::Music, View::Keyboard};
      open_tab(order[(tab_index() + (in.mods & SHIFT ? 4 : 1)) % 5]);
      return true;
    }
    if (in.key == Key::Char && fn_on_top()) {  // the orange functions work without Fn
      switch (in.ch) {
        case ';': in.key = Key::Up; break;
        case '.': in.key = Key::Down; break;
        case ',': in.key = Key::Left; break;
        case '/': in.key = Key::Right; break;
        case '`': in.key = Key::Escape; break;
      }
    }
    open_match = false;
    std::string before = input;
    size_t caret_before = caret;
    bool redraw = has_input() ? handle_input(in) : handle_list(in);
    if (view == View::Search && input != before) start_search();
    else if (view == View::Search && caret != caret_before) update_suggestion();
    if (view == View::Text && input != before) {
      text_unsent = true;
      text_status = TextStatus::None;
    }
    return redraw;
  }

 private:
  bool was_connected_ = false;  // Home Assistant, since the device woke up
  Notice notice_ = Notice::Connecting;
  void send(const char *cmd, const std::string &entity, float value = 0) {
    if (entity.empty()) return;
    command = {cmd, entity, value};
    has_command = true;
  }

  void select_player(size_t i) {
    if (players.empty()) return;
    player = i % players.size();
    np = NowPlaying{};
    player_changed = true;
  }

  // 1-9 = 10-90 %, 0 = 100 %
  static float digit_value(char ch) { return ch == '0' ? 1.0f : (ch - '0') / 10.0f; }
  static bool is_digit(const Input &in) { return in.key == Key::Char && in.ch >= '0' && in.ch <= '9'; }

  // Views without an input field. Only Space switches anything; Enter and digits open (ADR 0016).
  bool handle_list(const Input &in) {
    bool letter = in.key == Key::Char && ((in.ch >= 'a' && in.ch <= 'z') || (in.ch >= 'A' && in.ch <= 'Z'));
    if (letter && !player_list) {
      if (view == View::Tv && field_on_tv()) open_text();
      else open_tab(View::Search);
      input.insert(caret++, 1, in.ch);
      return true;
    }
    switch (view) {
      case View::Control: return handle_control(in);
      case View::Music: return handle_music(in);
      case View::Keyboard: return handle_keyboard_tab(in);
      case View::Tv: return handle_tv(in);
      default: return handle_favorites(in);
    }
  }

  bool handle_favorites(const Input &in) {
    const Favorite *f = selected();
    switch (in.key) {
      case Key::Up: case Key::Down: case Key::Left: case Key::Right: {
        bool vertical = in.key == Key::Up || in.key == Key::Down;
        if (vertical != tiles()) {
          move(in.key == Key::Down || in.key == Key::Right ? 1 : -1);
          return true;
        }
        if (f) send("step", f->entity, in.key == Key::Up || in.key == Key::Right ? 1 : -1);
        return false;  // the screen changes once HA sends the new state
      }
      case Key::Enter:
        if (!f) return false;
        open_detail(*f, false);
        return true;
      case Key::Escape: case Key::Backspace: case Key::Delete: home(); return true;
      case Key::Char: {
        if (in.ch == ' ' && f) send("toggle", f->entity);
        size_t i = in.ch - '1';
        if (!is_digit(in) || i >= favorites.size()) return false;
        cursor = i;
        open_detail(favorites[i], false);
        return true;
      }
      default: return false;
    }
  }

  bool handle_control(const Input &in) {
    const std::string &e = detail.entity;
    const int count = rows().size();
    switch (in.key) {
      case Key::Up: case Key::Down:
        row = (row + (in.key == Key::Down ? 1 : count - 1)) % count;
        return count > 1;
      case Key::Left: case Key::Right: {
        int dir = in.key == Key::Right ? 1 : -1;
        switch (selected_row()) {
          case Row::Level: send("nudge", e, dir); return false;
          case Row::White: send("white_step", e, dir); return false;
          case Row::Color:
            return set_color(detail.color < 0 ? (dir > 0 ? 0 : COLOR_COUNT - 1) : (detail.color + dir + COLOR_COUNT) % COLOR_COUNT);
        }
        return false;
      }
      case Key::Escape: case Key::Backspace: case Key::Delete:
        close_detail();
        view = from_search ? View::Search : View::Favorites;  // selection and search text are still there
        return true;
      case Key::Char:
        if (in.ch == ' ') send("toggle", e);
        if (media_detail() && (in.ch == '[' || in.ch == ']')) send(in.ch == ']' ? "next" : "previous", e);
        if (!is_digit(in) || now_ms - opened_ms < DIGIT_LOCK_MS) return false;
        if (selected_row() == Row::Color) return in.ch != '0' && set_color(in.ch - '1');
        send(selected_row() == Row::White ? "white" : "set", e, digit_value(in.ch));
        return false;
      default: return false;
    }
  }

  // Shown at once, so that the next step starts from here
  bool set_color(int i) {
    detail.color = i;
    send("color", detail.entity, i);
    return true;
  }

  bool handle_keyboard_tab(const Input &in) {
    switch (in.key) {
      case Key::Escape: case Key::Backspace: case Key::Delete: home(); return true;
      case Key::Enter: keyboard_requested = true; return false;  // drawn once Bluetooth has started
      default: return false;
    }
  }

  // Every key goes to the Apple TV; Enter confirms there. Esc leaves the view, nothing on the TV changes.
  bool handle_tv(const Input &in) {
    if (tv >= tvs.size()) return false;
    const char *cmd = nullptr;
    switch (in.key) {
      case Key::Up: cmd = "up"; break;
      case Key::Down: cmd = "down"; break;
      case Key::Left: cmd = "left"; break;
      case Key::Right: cmd = "right"; break;
      case Key::Enter: cmd = "select"; break;
      case Key::Backspace: case Key::Delete: cmd = "menu"; break;
      case Key::Escape:
        view = tv_back;
        return true;
      case Key::Char:
        if (in.ch == ' ') cmd = "play_pause";
        break;
      default: break;
    }
    if (cmd) send(cmd, tvs[tv].remote);
    return false;
  }

  bool handle_music(const Input &in) {
    std::string p = active_player();
    if (player_list) {
      switch (in.key) {
        case Key::Up: if (list_cursor > 0) list_cursor--; return true;
        case Key::Down: if (list_cursor + 1 < players.size()) list_cursor++; return true;
        case Key::Enter: select_player(list_cursor); player_list = false; return true;
        case Key::Escape: case Key::Backspace: case Key::Delete: player_list = false; return true;
        default: return false;  // ignore everything else while the picker is open
      }
    }
    switch (in.key) {
      case Key::Up: case Key::Down:
        if (players.size() < 2) return false;
        select_player(player + (in.key == Key::Down ? 1 : players.size() - 1));
        return true;
      case Key::Left: send("step", p, -1); return false;
      case Key::Right: send("step", p, 1); return false;
      case Key::Enter:
        if (players.empty()) return false;
        player_list = true;
        list_cursor = player;
        return true;
      case Key::Escape: case Key::Backspace: case Key::Delete: home(); return true;
      case Key::Char:
        if (in.ch == ' ') send("play_pause", p);
        if (in.ch == '[' || in.ch == ']') send(in.ch == ']' ? "next" : "previous", p);
        if (is_digit(in)) send("set", p, digit_value(in.ch));
        return false;
      default: return false;
    }
  }

  // Browse earlier questions: +1 = older, -1 = newer; past the newest comes the unfinished input
  bool history_step(int dir) {
    int pos = history_pos + dir;
    if (pos >= (int) history.size() || pos < -1) return false;
    if (history_pos == -1) history_draft = input;
    history_pos = pos;
    input = pos == -1 ? history_draft : history[history.size() - 1 - pos];
    caret = input.size();
    return true;
  }

  bool handle_input(const Input &in) {
    switch (in.key) {
      case Key::Escape:  // the only key that discards the text
        input.clear();
        if (view == View::Text) open_tab(text_back);
        else home();
        return true;
      case Key::Enter:
        if (input.empty()) return false;
        if (view == View::Text) {  // the text stays for corrections: sending again replaces it on the TV
          if (field_entity.empty()) return false;
          text_out = input;
          text_status = TextStatus::Sending;
          text_unsent = false;
          has_text = true;
          return true;
        }
        if (view == View::Search && in.fn) {  // Fn + Enter: send the search text to Assist
          std::string text = input;
          open_tab(View::Assist);
          ask(text);
          return true;
        }
        if (view == View::Search) {  // open the selected match in the control view
          if (search == Search::Waiting) open_match = true;
          if (search == Search::Failed) {
            search = Search::Waiting;
            search_requested = true;
            return true;
          }
          if (search != Search::Done || hits.empty()) return false;
          open_detail(hits[hit_cursor], true);
          return true;
        }
        ask(input);
        input.clear();
        caret = 0;
        return true;
      case Key::Char:
        if (input.size() >= INPUT_LIMIT) return false;
        input.insert(caret++, 1, in.ch);
        return true;
      case Key::Backspace:
        if (caret == 0) return false;
        input.erase(--caret, 1);
        return true;
      case Key::Delete:
        if (caret >= input.size()) return false;
        input.erase(caret, 1);
        return true;
      case Key::Left:
        if (caret == 0) return false;
        caret--;
        return true;
      case Key::Right:
        if (caret >= input.size()) {  // at the end: accept the suggestion
          if (view != View::Search || suggestion.empty()) return false;
          input = hits[0].name;  // with the name's spelling
          caret = input.size();
          return true;
        }
        caret++;
        return true;
      case Key::Up:
        if (view == View::Assist) {
          if (in.mods & SHIFT) { chat_scroll++; return true; }  // scroll the history, the view limits it
          return history_step(1);
        }
        if (view == View::Text) return false;
        if (hit_cursor == 0) return false;
        hit_cursor--;
        return true;
      case Key::Down:
        if (view == View::Assist) {
          if (in.mods & SHIFT) { if (chat_scroll > 0) chat_scroll--; return true; }
          return history_step(-1);
        }
        if (view == View::Text) return false;
        if (hit_cursor + 1 >= hits.size()) return false;
        hit_cursor++;
        return true;
      default: return false;
    }
  }

  void ask(const std::string &text) {
    question = text;
    has_question = true;
    add_chat(true, text);
    if (history.empty() || history.back() != text) history.push_back(text);
    if (history.size() > MAX_HISTORY) history.erase(history.begin());
    history_pos = -1;
    voice = Voice::Thinking;
  }
};

inline State &state() {
  static State s;
  return s;
}

}  // namespace ui
