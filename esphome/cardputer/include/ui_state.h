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
enum class Mode : uint8_t { NAV, ABC };
enum class View : uint8_t { Favorites, Control, Music, Search, Assist, Text };
// Push-to-talk phases
enum class Voice : uint8_t { Idle, Listening, Thinking, Replying, Error };
// Bluetooth keyboard, same order as ble_keyboard::Status
enum class Keyboard : uint8_t { Off, Waiting, Passkey, Connected, Failed };

struct Input {
  Key key = Key::None;
  char ch = 0;      // only for Key::Char
  bool fn = false;  // pressed with Fn (tells Fn+arrow apart from the plain key)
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
    case View::Text: return "Text";
  }
  return "";
}


// ---------- Data from Home Assistant ----------

struct Favorite {
  std::string entity, name, icon, state, text;  // text: ready-made status text from HA, e.g. "80 %"
  float level = 0;                              // main value (brightness %, target temperature, volume %, position %),
                                                // -1 if unknown
};
struct Player { std::string entity, name; };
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

// Entry "entity_id;name;icon;state;text;value" (state onwards optional, as in the YAML fallback)
inline Favorite parse_favorite(const std::string &item) {
  auto f = split(item);
  f.resize(6);
  Favorite fav{f[0], f[1].empty() ? f[0] : f[1], f[2], f[3], f[4]};
  fav.level = f[5].empty() ? -1 : std::strtof(f[5].c_str(), nullptr);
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
    {"keyboard", 0xF030C},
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

struct Entity { std::string entity, name, domain; };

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

// Rank of one search word, lower is better: 0 name starts with q, 1 a word in the name starts with q,
// 2 name contains q, 3 entity_id contains q (3+ characters), -1 no match. q must already be lower case.
inline int word_rank(const Entity &e, const std::string &q) {
  std::string n = lower(e.name);
  size_t pos = n.find(q);
  if (pos == 0) return 0;
  while (pos != std::string::npos) {
    char before = n[pos - 1];
    if (before == ' ' || before == '-' || before == '_' || before == '(') return 1;
    pos = n.find(q, pos + 1);
  }
  if (n.find(q) != std::string::npos) return 2;
  if (q.size() >= 3 && lower(e.entity).find(q) != std::string::npos) return 3;  // shorter is too vague
  return -1;
}

// Like Home Assistant's search: the query is split at spaces and every word must match ("woh li" finds
// "Wohnzimmer Licht"); the rank is that of the worst-matching word. q must already be lower case.
inline int match_rank(const Entity &e, const std::string &q) {
  int worst = -1;
  for (const auto &word : split(q, ' ')) {
    if (word.empty()) continue;
    int r = word_rank(e, word);
    if (r < 0) return -1;
    worst = std::max(worst, r);
  }
  return worst;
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
  Mode mode = Mode::NAV;
  View view = View::Favorites;
  uint8_t mods = 0;
  uint8_t cursor = 0;  // selected favorite
  std::string input;
  size_t caret = 0;    // text cursor in input (abc mode)

  ChargeDetector charge;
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

  // G0 pressed: switch to the Assist tab and listen
  void ptt_start() {
    if (view != View::Assist) open_tab(View::Assist);
    voice = Voice::Listening;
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
  bool stop_audio = false;    // emergency stop (Ctrl + Space)
  bool sleep_requested = false;  // Ctrl + Esc key: deep sleep now
  bool active_entity_changed = false;  // detail view opened/closed, HA should send the state

  // ---------- Text field on a TV ----------
  enum class TextStatus : uint8_t { None, Sending, Sent, Failed };
  std::string field_entity, field_name;  // open text field; empty = none
  std::string text_out;                  // sent text until HA takes it
  std::string text_error;
  TextStatus text_status = TextStatus::None;
  bool text_unsent = false;              // typed since the last Enter
  bool has_text = false;                 // output: tell HA that text_out is ready

  // HA reports the open text field. Opens the view only from a list, never during typing, talking or adjusting.
  void set_text_field(const std::string &entity, const std::string &name) {
    bool same = entity == field_entity;
    field_entity = entity;
    field_name = name;
    if (same) return;
    if (view == View::Text) {
      // With unsent text the view stays: the next keys would otherwise toggle favorites
      if (entity.empty() && !text_unsent) back_to_dashboard();
      return;
    }
    bool list = view == View::Favorites || (view == View::Music && !player_list);
    if (!entity.empty() && list && (voice == Voice::Idle || voice == Voice::Error)) open_tab(View::Text);
  }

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
  bool keyboard_requested = false;    // Ctrl + B

  // Key while the pairing code is entered. Returns true when it is complete and confirmed with Enter.
  bool code_key(const Input &in) {
    if (in.key == Key::Char && !in.fn && in.ch >= '0' && in.ch <= '9' && keyboard_code.size() < 6) keyboard_code += in.ch;
    if (in.key == Key::Backspace && !keyboard_code.empty()) keyboard_code.pop_back();
    return in.key == Key::Enter && keyboard_code.size() == 6;
  }

  // ---------- Search ----------
  static constexpr size_t MAX_ENTITIES = 300;
  std::vector<Entity> entities;
  std::vector<uint16_t> hits;  // indices into entities, best match first
  size_t hit_cursor = 0;
  std::string suggestion;      // rest of the best name matching the input (grey after the cursor)
  Favorite detail;             // entity opened from the search in the control view
  bool detail_active = false;

  // One entry "entity_id;name;domain" each, at most MAX_ENTITIES
  void set_entities(const std::vector<std::string> &items) {
    entities.clear();
    for (const auto &i : items) {
      if (entities.size() >= MAX_ENTITIES) break;
      auto f = split(i);
      f.resize(3);
      if (f[0].empty()) continue;
      entities.push_back({f[0], f[1].empty() ? f[0] : f[1], f[2].empty() ? domain_of(f[0]) : f[2]});
    }
    update_search();
  }

  // State of the detail view, same format as the favorites
  bool set_detail(const std::string &item) {
    Favorite f = parse_favorite(item);
    if (!detail_active || f.entity != detail.entity) return false;
    detail = f;
    return true;
  }

  std::string active_entity() const { return detail_active ? detail.entity : ""; }

  // ---------- Snapshot for deep sleep (kept in RTC memory, never in flash) ----------
  // Favorites, players and, if wanted, the search list in the formats HA sends, sections separated by \x1e,
  // entries by \x1f.
  std::string snapshot(bool with_entities) const {
    std::string out;
    char level[16];
    for (const auto &f : favorites) {
      snprintf(level, sizeof(level), "%g", f.level);
      out += f.entity + ";" + f.name + ";" + f.icon + ";" + f.state + ";" + f.text + ";" + level + '\x1f';
    }
    out += '\x1e';
    for (const auto &p : players) out += p.entity + ";" + p.name + '\x1f';
    out += '\x1e';
    if (with_entities)
      for (const auto &e : entities) out += e.entity + ";" + e.name + ";" + e.domain + '\x1f';
    return out;
  }

  // Lists from a snapshot; HA replaces them as soon as it is connected again
  void restore(const std::string &snap) {
    auto sections = split(snap, '\x1e');
    sections.resize(3);
    auto items = [](const std::string &s) {
      auto v = split(s, '\x1f');
      if (!v.empty() && v.back().empty()) v.pop_back();
      return v;
    };
    set_favorites(items(sections[0]), false);
    set_players(items(sections[1]));
    if (!sections[2].empty()) set_entities(items(sections[2]));
  }

  void update_search() {
    hits.clear();
    suggestion.clear();
    hit_cursor = 0;
    if (input.empty()) return;
    std::string q = lower(input);
    std::vector<std::pair<int, uint16_t>> ranked;
    for (size_t i = 0; i < entities.size(); i++) {
      int r = match_rank(entities[i], q);
      if (r >= 0) ranked.push_back({r, (uint16_t) i});
    }
    std::stable_sort(ranked.begin(), ranked.end(), [this](const auto &a, const auto &b) {
      return a.first != b.first ? a.first < b.first : lower(entities[a.second].name) < lower(entities[b.second].name);
    });
    for (const auto &r : ranked) hits.push_back(r.second);
    // suggest the rest of the best name only if it starts with the whole input
    if (!hits.empty() && caret == input.size() && lower(entities[hits[0]].name).rfind(q, 0) == 0)
      suggestion = entities[hits[0]].name.substr(input.size());
  }

  static constexpr size_t MAX_FAVORITES = 9;

  // HA sends the list sorted by name. from_ha=false: fallback from favorites.yaml.
  void set_favorites(const std::vector<std::string> &items, bool from_ha = true) {
    if (!from_ha && favorites_from_ha) return;
    favorites.clear();
    for (const auto &i : items) {
      if (favorites.size() >= MAX_FAVORITES) break;
      if (!i.empty()) favorites.push_back(parse_favorite(i));
    }
    favorites_from_ha = from_ha;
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

  // Only for the active player; replies about a previously selected one are dropped.
  bool set_now_playing(const std::string &entity, const NowPlaying &n) {
    if (entity != active_player()) return false;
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

  void set_mod(Mod m, bool on) { mods = on ? (mods | m) : (mods & ~m); }

  void back_to_dashboard() {
    close_detail();
    mode = Mode::NAV;
    view = View::Favorites;
    input.clear();
    caret = 0;
    cursor = 0;
  }

  void move(int delta) {
    int n = favorites.empty() ? 1 : int(favorites.size());
    int c = int(cursor) + delta;
    cursor = c < 0 ? 0 : (c >= n ? n - 1 : c);
  }

  // Tabs in tab bar order; the control view belongs to Favorites
  static int tab_index(View v) {
    switch (v) {
      case View::Search: return 1;
      case View::Assist: return 2;
      case View::Music: return 3;
      case View::Text: return 4;
      default: return 0;
    }
  }

  void close_detail() {
    if (!detail_active) return;
    detail_active = false;
    active_entity_changed = true;
  }

  void open_tab(View v) {
    close_detail();
    view = v;
    mode = (v == View::Search || v == View::Assist || v == View::Text) ? Mode::ABC : Mode::NAV;
    input.clear();
    caret = 0;
    player_list = false;
    text_unsent = false;
    text_status = TextStatus::None;
  }

  // Returns true if the screen changes.
  bool handle(Input in) {
    if (in.key == Key::None || in.key == Key::Modifier) return false;
    if ((mods & CTRL) && in.key == Key::Char && in.ch == ' ') {  // emergency stop, everywhere
      stop_audio = true;
      voice = Voice::Idle;
      return true;
    }
    // Ctrl + the Esc key (` with or without Fn): sleep now
    if ((mods & CTRL) && (in.key == Key::Escape || (in.key == Key::Char && in.ch == '`'))) {
      sleep_requested = true;
      return false;
    }
    if ((mods & CTRL) && in.key == Key::Char && (in.ch == 'b' || in.ch == 'B')) {
      keyboard_requested = true;
      return false;  // drawn once Bluetooth has started
    }
    if (in.key == Key::Tab) {  // Tab always switches tabs; Text only while a text field is open
      static constexpr View order[] = {View::Favorites, View::Search, View::Assist, View::Music, View::Text};
      int next = tab_index(view) + 1;
      open_tab(order[next < (field_entity.empty() ? 4 : 5) ? next : 0]);
      return true;
    }
    std::string before = input;
    size_t caret_before = caret;
    bool redraw = mode == Mode::NAV ? handle_nav(in) : handle_abc(in);
    if (view == View::Search && (input != before || caret != caret_before)) update_search();
    if (view == View::Text && input != before) {
      text_unsent = true;
      text_status = TextStatus::None;
    }
    return redraw;
  }

 private:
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

  bool handle_nav(Input in) {
    // In NAV the arrow keys work without Fn.
    if (in.key == Key::Char && !in.fn) {
      switch (in.ch) {
        case ';': in.key = Key::Up; break;
        case '.': in.key = Key::Down; break;
        case ',': in.key = Key::Left; break;
        case '/': in.key = Key::Right; break;
        case '`': in.key = Key::Escape; break;
      }
    }
    if (view == View::Music) {
      bool used = true;
      bool redraw = handle_music(in, used);
      if (used) return redraw;
    }
    const Favorite *f = selected();
    switch (in.key) {
      case Key::Up: move(-1); return true;
      case Key::Down: move(1); return true;
      case Key::Left: case Key::Right:
        // favorites: coarse steps (step), control view: fine steps (nudge, e.g. 1 %)
        if (f) send(view == View::Control ? "nudge" : "step", f->entity, in.key == Key::Right ? 1 : -1);
        return false;  // the screen changes once HA sends the new state
      case Key::Enter:
        if (view == View::Favorites && f) { view = View::Control; return true; }
        if (view == View::Control && f) send("toggle", f->entity);
        return false;
      case Key::Escape: case Key::Backspace: case Key::Delete:
        if (view == View::Control && detail_active) {  // back to the search, input kept
          close_detail();
          view = View::Search;
          mode = Mode::ABC;
          return true;
        }
        if (view == View::Control || view == View::Music) { view = View::Favorites; return true; }
        back_to_dashboard();
        return true;
      case Key::Char:
        if (view == View::Control && in.ch >= '0' && in.ch <= '9') {
          // 1-9 sets 10-90 %, 0 sets 100 %
          if (f) send("set", f->entity, in.ch == '0' ? 1.0f : (in.ch - '0') / 10.0f);
          return false;
        }
        if (view == View::Favorites && in.ch >= '1' && in.ch <= '9') {  // never switch a hidden one
          size_t i = in.ch - '1';
          if (i >= favorites.size()) return false;
          cursor = i;
          send("toggle", favorites[i].entity);
          return true;
        }
        if ((in.ch >= 'a' && in.ch <= 'z') || (in.ch >= 'A' && in.ch <= 'Z')) {
          open_tab(View::Search);
          input.assign(1, in.ch);
          caret = 1;
          return true;
        }
        return false;
      default: return false;
    }
  }

  // Music view. used=false: the key is not a music key, the general NAV layout applies.
  // Returns like handle(): true if the screen changes right away.
  bool handle_music(const Input &in, bool &used) {
    std::string p = active_player();
    if (player_list) {
      switch (in.key) {
        case Key::Up: if (list_cursor > 0) list_cursor--; return true;
        case Key::Down: if (list_cursor + 1 < players.size()) list_cursor++; return true;
        case Key::Enter: select_player(list_cursor); player_list = false; return true;
        case Key::Escape: case Key::Backspace: player_list = false; return true;
        default: return false;  // ignore everything else while the picker is open
      }
    }
    switch (in.key) {
      case Key::Up: send("step", p, 1); return false;
      case Key::Down: send("step", p, -1); return false;
      case Key::Left: send("previous", p); return false;
      case Key::Right: send("next", p); return false;
      case Key::Enter:
        if (players.empty()) return false;
        player_list = true;
        list_cursor = player;
        return true;
      case Key::Char:
        if (in.ch == ' ') { send("play_pause", p); return false; }
        if (in.ch == '[' || in.ch == ']') {
          if (players.size() < 2) return false;
          select_player(in.ch == ']' ? player + 1 : player + players.size() - 1);
          return true;
        }
        break;
      default: break;
    }
    used = false;
    return false;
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

  bool handle_abc(Input in) {
    switch (in.key) {
      case Key::Escape: back_to_dashboard(); return true;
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
          if (hits.empty()) return false;
          const Entity &e = entities[hits[hit_cursor]];
          detail = Favorite{e.entity, e.name, "", "", "..."};
          detail_active = true;
          active_entity_changed = true;
          view = View::Control;
          mode = Mode::NAV;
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
        if (input.empty()) { back_to_dashboard(); return true; }  // empty field: back to favorites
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
          input = entities[hits[0]].name;  // with the name's spelling
          caret = input.size();
          return true;
        }
        caret++;
        return true;
      case Key::Up:
        if (view == View::Assist) {
          if (mods & SHIFT) { chat_scroll++; return true; }  // scroll the history, the view limits it
          return history_step(1);
        }
        if (view == View::Text) return false;
        if (hit_cursor == 0) return false;
        hit_cursor--;
        return true;
      case Key::Down:
        if (view == View::Assist) {
          if (mods & SHIFT) { if (chat_scroll > 0) chat_scroll--; return true; }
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
