// Drawing of all views. The logic lives in ui_state.h; this is only the layout for 240 x 135 px.
// Called from the display lambda in packages/ui.yaml.
#pragma once
#include <cstdio>
#include <string>
#include <vector>
#include "esphome/components/display/display.h"
#include "esphome/components/font/font.h"
#include "ui_state.h"

namespace ui {

using esphome::Color;
using esphome::display::Display;
using esphome::display::TextAlign;
using esphome::font::Font;

struct Theme {
  Font *small, *normal, *big, *icons;
  Color bar, accent, text, dim;
};

// Values for the status bar, read from the sensors in the lambda
struct Status {
  bool time_valid;
  esphome::ESPTime now;
  bool has_battery;
  float battery;
  float rssi;
  bool online;
};

static constexpr int TOP = 22, LINE = 22;  // content starts below the status bar; row height of lists

inline int text_width(Display &it, Font *f, const std::string &t) {
  int x, y, w, h;
  it.get_text_bounds(0, 0, t.c_str(), f, TextAlign::TOP_LEFT, &x, &y, &w, &h);
  return w;
}

// Shorten text until it fits max_w pixels without cutting UTF-8 characters
inline std::string fit(Display &it, Font *f, const std::string &t, int max_w) {
  std::string r = t;
  while (!r.empty() && text_width(it, f, r) > max_w) {
    r.pop_back();
    while (!r.empty() && (r.back() & 0xC0) == 0x80) r.pop_back();
  }
  return r;
}

// Wrap text at spaces into lines of at most max_w pixels
inline std::vector<std::string> wrap(Display &it, Font *f, const std::string &t, int max_w) {
  std::vector<std::string> lines;
  std::string line, word;
  for (size_t i = 0; i <= t.size(); i++) {
    if (i < t.size() && t[i] != ' ') {
      word += t[i];
      continue;
    }
    std::string cand = line.empty() ? word : line + " " + word;
    if (text_width(it, f, cand) > max_w && !line.empty()) {
      lines.push_back(line);
      line = word;
    } else {
      line = cand;
    }
    word.clear();
  }
  if (!line.empty()) lines.push_back(line);
  return lines;
}

inline std::string mmss(float sec) {
  char b[16];
  int t = sec < 0 ? 0 : int(sec);
  snprintf(b, sizeof(b), "%d:%02d", t / 60, t % 60);
  return b;
}

inline void bar(Display &it, const Theme &t, int x, int y, int w, int h, float frac) {
  frac = frac < 0 ? 0 : (frac > 1 ? 1 : frac);
  it.filled_rectangle(x, y, w, h, t.bar);
  if (frac > 0) it.filled_rectangle(x, y, int(w * frac), h, t.accent);
}

// Input line with text cursor and an optional grey suggestion after the cursor
inline void input_line(Display &it, const Theme &t, Font *f, int x, int y, int h, const State &s,
                       const std::string &suggestion = "") {
  it.print(x, y, f, t.text, s.input.c_str());
  int cx = x + (s.caret > 0 ? text_width(it, f, s.input.substr(0, s.caret)) : 0);
  if (!suggestion.empty()) it.print(cx + 1, y, f, t.dim, suggestion.c_str());
  it.vertical_line(cx, y, h, t.accent);
}

// Tabs on the left (Favorites, Search, Assist, Music, and Text while a text field is open); mode, Wi-Fi, battery, time on the right
inline void draw_status_bar(Display &it, const State &s, const Theme &t, const Status &st) {
  const int W = it.get_width();
  it.filled_rectangle(0, 0, W, 18, t.bar);
  static const uint32_t icons[] = {0xF04CE, 0xF0349, 0xF167A, 0xF075A, 0xF030C};
  int active = s.detail_active ? 1 : State::tab_index(s.view);  // opened from the search: Search tab
  for (int i = 0; i < (s.field_entity.empty() && s.view != View::Text ? 4 : 5); i++) {
    int tx = 2 + i * 18;
    bool listening = i == 2 && s.voice == Voice::Listening;  // the Assist tab turns red while listening
    Color bg = listening ? Color(0xE04040) : (i == active ? t.accent : t.bar);
    if (listening || i == active) it.filled_rectangle(tx, 1, 16, 16, bg);
    it.print(tx, 1, t.icons, (i == active || listening) ? Color::BLACK : t.dim, utf8(icons[i]).c_str(), bg);
  }
  int x = W - 4;
  if (st.time_valid) {
    it.strftime(x, 2, t.small, t.text, t.bar, TextAlign::TOP_RIGHT, "%H:%M", st.now);
    x -= 38;
  }
  if (st.has_battery) {
    // charging (guessed from the voltage, see ChargeDetector): a dark amber bolt behind the level; the text edges
    // blend with the bar color, which outlines the text on the bolt
    const Color bolt(0x8C6400);
    if (s.charge.charging) it.print(x - 15, 1, t.icons, bolt, TextAlign::TOP_CENTER, utf8(0xF0241).c_str(), t.bar);
    it.printf(x, 2, t.small, t.text, t.bar, TextAlign::TOP_RIGHT, "%.0f%%", st.battery);
    x -= 34;
  }
  for (int i = 0; i < 3; i++) {  // Wi-Fi as three bars, grey when disconnected
    int h = 4 + 3 * i;
    bool lit = st.online && st.rssi > -85 + 12 * i;
    it.filled_rectangle(x - 14 + 5 * i, 15 - h, 3, h, lit ? t.text : t.dim);
  }
  x -= 20;
  it.print(x, 2, t.small, t.accent, TextAlign::TOP_RIGHT, s.mode == Mode::NAV ? "NAV" : "abc", t.bar);
}

inline void draw_favorites(Display &it, const State &s, const Theme &t) {
  const int W = it.get_width();
  if (s.favorites.empty()) {
    it.print(W / 2, 55, t.normal, t.dim, TextAlign::CENTER, tr("No favorites", "Keine Favoriten"));
    it.print(W / 2, 80, t.small, t.dim, TextAlign::CENTER,
             s.favorites_from_ha ? tr("Add the favorites label in HA", "Favoriten-Label in HA vergeben")
                                 : tr("Waiting for Home Assistant ...", "Warte auf Home Assistant ..."));
    return;
  }
  const int rows = State::ROWS;
  int first = (s.cursor / rows) * rows;
  for (int i = first; i < first + rows && i < (int) s.favorites.size(); i++) {
    const auto &f = s.favorites[i];
    int y = TOP + (i - first) * LINE;
    bool sel = i == s.cursor, on = is_active(f.state);
    Color bg = sel ? t.bar : Color::BLACK;  // anti-aliasing blends with the background
    if (sel) it.filled_rectangle(0, y - 1, W, LINE, t.bar);
    it.printf(4, y + 1, t.normal, t.dim, bg, TextAlign::TOP_LEFT, "%d", i + 1);
    it.print(18, y + 2, t.icons, on ? t.accent : t.dim, icon_for(f).c_str(), bg);
    int tw = f.text.empty() ? 0 : text_width(it, t.small, f.text);
    it.print(W - 4, y + 3, t.small, on ? t.text : t.dim, TextAlign::TOP_RIGHT, f.text.c_str(), bg);
    it.print(38, y + 1, t.normal, sel ? t.text : t.dim, fit(it, t.normal, f.name, W - 46 - tw).c_str(), bg);
  }
  if (s.favorites.size() > (size_t) rows)  // page indicator as dots on the right edge
    for (int p = 0; p * rows < (int) s.favorites.size(); p++)
      it.filled_circle(W - 2, TOP + 4 + p * 6, 1, p == s.cursor / rows ? t.accent : t.dim);
}

inline void draw_control(Display &it, const State &s, const Theme &t) {
  const int W = it.get_width();
  const Favorite *f = s.selected();
  if (f == nullptr) return;
  std::string d = domain_of(f->entity);
  bool on = is_active(f->state);
  it.print(4, TOP + 2, t.icons, on ? t.accent : t.dim, icon_for(*f).c_str());
  it.print(24, TOP, t.normal, t.text, fit(it, t.normal, f->name, W - 28).c_str());
  if (d == "climate") {
    it.printf(W / 2, TOP + 26, t.big, t.text, TextAlign::TOP_CENTER, "%.1f °C", f->level);
    it.printf(W / 2, TOP + 62, t.small, t.dim, TextAlign::TOP_CENTER, tr("Target · now %s", "Soll · Ist %s"), f->text.c_str());
  } else if (f->level >= 0 && (d == "light" || d == "cover" || d == "media_player" || d == "fan")) {  // value in percent
    it.printf(W / 2, TOP + 24, t.big, on ? t.text : t.dim, TextAlign::TOP_CENTER, "%.0f %%", f->level);
    bar(it, t, 20, TOP + 62, W - 40, 6, f->level / 100.0f);
  } else {
    it.print(W / 2, TOP + 32, t.normal, t.text, TextAlign::TOP_CENTER, fit(it, t.normal, f->text, W - 8).c_str());
  }
  it.print(W / 2, 122, t.small, t.dim, TextAlign::TOP_CENTER, tr("0-9 value · ,/ fine · Enter toggle", "0-9 Wert · ,/ fein · Enter schalten"));
}

inline void draw_music(Display &it, const State &s, const Theme &t, uint32_t now_ms) {
  const int W = it.get_width();
  if (s.players.empty()) {
    it.print(W / 2, 55, t.normal, t.dim, TextAlign::CENTER, tr("No players", "Keine Player"));
    it.print(W / 2, 80, t.small, t.dim, TextAlign::CENTER, tr("Set up Music Assistant in HA", "Music Assistant in HA einrichten"));
    return;
  }
  const std::string speaker = utf8(0xF04C3);
  if (s.player_list) {
    const int rows = State::ROWS;
    int first = (int(s.list_cursor) / rows) * rows;
    for (int i = first; i < first + rows && i < (int) s.players.size(); i++) {
      int y = TOP + (i - first) * LINE;
      bool sel = i == (int) s.list_cursor;
      Color bg = sel ? t.bar : Color::BLACK;
      if (sel) it.filled_rectangle(0, y - 1, W, LINE, t.bar);
      it.print(4, y + 2, t.icons, i == (int) s.player ? t.accent : t.dim, speaker.c_str(), bg);
      it.print(24, y + 1, t.normal, sel ? t.text : t.dim, fit(it, t.normal, s.players[i].name, W - 28).c_str(), bg);
    }
    return;
  }
  const auto &np = s.np;
  it.print(4, TOP + 1, t.icons, t.accent, speaker.c_str());
  it.printf(W - 4, TOP + 2, t.small, t.dim, TextAlign::TOP_RIGHT, "[ %d/%d ]", (int) s.player + 1, (int) s.players.size());
  it.print(24, TOP + 2, t.small, t.text, fit(it, t.small, s.players[s.player].name, W - 80).c_str());
  bool playing = np.state == "playing";
  it.print(4, TOP + 25, t.icons, playing ? t.accent : t.dim, utf8(playing ? 0xF040A : 0xF03E4).c_str());
  it.print(24, TOP + 22, t.normal, t.text, fit(it, t.normal, np.title.empty() ? "–" : np.title, W - 28).c_str());
  it.print(24, TOP + 42, t.small, t.text, fit(it, t.small, np.artist, W - 28).c_str());
  it.print(24, TOP + 57, t.small, t.dim, fit(it, t.small, np.album, W - 28).c_str());
  if (np.duration > 0) {
    float pos = s.position_now(now_ms);
    bar(it, t, 4, TOP + 78, W - 8, 4, pos / np.duration);
    it.print(4, TOP + 85, t.small, t.dim, mmss(pos).c_str());
    it.print(W - 4, TOP + 85, t.small, t.dim, TextAlign::TOP_RIGHT, mmss(np.duration).c_str());
  }
  it.print(W / 2 - 30, TOP + 85, t.icons, t.dim, utf8(0xF057E).c_str());
  bar(it, t, W / 2 - 10, TOP + 91, 50, 4, np.volume);
}

// History (newest entry at the bottom), the phase above it if active, the input field at the very bottom.
// Clamps chat_scroll to what can be scrolled, hence State is not const.
inline void draw_assist(Display &it, State &s, const Theme &t) {
  const int W = it.get_width(), bottom = 114, lh = 14;
  const char *phase[] = {"", tr("Listening ...", "Zuhören ..."), tr("Thinking ...", "Verstehen ..."),
                         tr("Answering ...", "Antwort ..."), tr("Error", "Fehler")};
  int ytop = TOP;
  if (s.voice != Voice::Idle && s.voice != Voice::Error) {
    it.print(4, TOP - 2, t.small, t.accent, phase[(int) s.voice]);
    ytop += lh;
  }
  struct Line { std::string text; bool user; };  // questions indented and grey, answers white
  std::vector<Line> lines;
  for (const auto &e : s.chat)
    for (auto &l : wrap(it, t.small, e.text, W - 8 - (e.user ? 10 : 0))) lines.push_back({l, e.user});
  int visible = (bottom - 2 - ytop) / lh;
  int max_scroll = (int) lines.size() > visible ? (int) lines.size() - visible : 0;
  if ((int) s.chat_scroll > max_scroll) s.chat_scroll = max_scroll;
  int last = (int) lines.size() - (int) s.chat_scroll;
  int first = last - visible < 0 ? 0 : last - visible;
  for (int i = first; i < last; i++)
    it.print(lines[i].user ? 14 : 4, ytop + (i - first) * lh, t.small, lines[i].user ? t.dim : t.text,
             lines[i].text.c_str());
  if (s.chat.empty()) it.print(W / 2, 55, t.small, t.dim, TextAlign::CENTER, tr("Type + Enter or hold G0", "Frage tippen + Enter oder G0 halten"));
  it.horizontal_line(0, bottom, W, t.bar);
  input_line(it, t, t.small, 4, bottom + 3, 14, s);
}

inline void draw_search(Display &it, const State &s, const Theme &t) {
  const int W = it.get_width();
  it.rectangle(4, TOP, W - 8, 22, t.accent);
  input_line(it, t, t.normal, 8, TOP + 3, 16, s, s.suggestion);
  if (s.entities.empty()) {
    it.print(W / 2, 75, t.small, t.dim, TextAlign::CENTER, tr("No entities: add the search label in HA", "Keine Entitäten: Such-Label in HA vergeben"));
    return;
  }
  if (s.input.empty()) {
    it.printf(W / 2, 75, t.small, t.dim, TextAlign::CENTER, tr("%u entities searchable", "%u Entitäten durchsuchbar"), (unsigned) s.entities.size());
    return;
  }
  // Four matches, the selected one stays visible; domain on the right, match count at the bottom
  const int rows = 4, rl = 18, y0 = TOP + 26;
  int first = s.hit_cursor < (size_t) rows ? 0 : (int) s.hit_cursor - rows + 1;
  for (int i = first; i < first + rows && i < (int) s.hits.size(); i++) {
    const auto &e = s.entities[s.hits[i]];
    int y = y0 + (i - first) * rl;
    bool sel = i == (int) s.hit_cursor;
    Color bg = sel ? t.bar : Color::BLACK;
    if (sel) it.filled_rectangle(0, y - 1, W, rl, t.bar);
    it.print(4, y + 1, t.icons, sel ? t.accent : t.dim, icon_for(Favorite{e.entity, e.name}).c_str(), bg);
    std::string type = domain_label(e.domain);
    it.print(W - 4, y + 2, t.small, t.dim, TextAlign::TOP_RIGHT, type.c_str(), bg);
    int dw = text_width(it, t.small, type);
    it.print(24, y + 1, t.small, sel ? t.text : t.dim, fit(it, t.small, e.name, W - 34 - dw).c_str(), bg);
  }
  if (s.hits.empty())
    it.print(W / 2, y0 + 20, t.small, t.dim, TextAlign::CENTER, tr("No matches · Fn+Enter asks Assist", "Keine Treffer · Fn+Enter fragt Assist"));
  else
    it.printf(W - 4, 121, t.small, t.dim, TextAlign::TOP_RIGHT, tr("%u matches", "%u Treffer"), (unsigned) s.hits.size());
}

// Text for a field that is open on a TV
inline void draw_text(Display &it, const State &s, const Theme &t) {
  const int W = it.get_width();
  bool open = !s.field_entity.empty();
  it.print(4, TOP + 2, t.icons, open ? t.accent : t.dim, utf8(0xF0502).c_str());
  it.print(24, TOP, t.normal, open ? t.text : t.dim,
           fit(it, t.normal, open ? s.field_name : tr("Text field closed", "Textfeld geschlossen"), W - 28).c_str());
  // long text moves to the left so that the cursor stays visible
  int over = text_width(it, t.normal, s.input.substr(0, s.caret)) - (W - 16);
  input_line(it, t, t.normal, 8 - (over > 0 ? over : 0), TOP + 33, 16, s);
  it.horizontal_line(4, TOP + 54, W - 8, t.accent);
  std::string status;
  switch (s.text_status) {
    case State::TextStatus::None: break;
    case State::TextStatus::Sending: status = tr("Sending ...", "Senden ..."); break;
    case State::TextStatus::Sent: status = tr("Sent", "Gesendet"); break;
    case State::TextStatus::Failed: status = tr("Error: ", "Fehler: ") + s.text_error; break;
  }
  auto lines = wrap(it, t.small, status, W - 8);
  for (size_t i = 0; i < lines.size() && i < 2; i++) it.print(4, TOP + 60 + 14 * i, t.small, t.text, lines[i].c_str());
  it.print(W / 2, 122, t.small, t.dim, TextAlign::TOP_CENTER,
           open ? tr("Enter replaces the text on the TV", "Enter ersetzt den Text am TV") : tr("Esc: back", "Esc: zurück"));
}

// Bluetooth keyboard. The typed text is not shown: it may be a password.
inline void draw_keyboard(Display &it, const State &s, const Theme &t) {
  const int W = it.get_width();
  auto center = [&](int y, Font *f, Color c, const char *text) { it.print(W / 2, y, f, c, TextAlign::TOP_CENTER, text); };
  center(TOP + 2, t.normal, t.accent, tr("Bluetooth keyboard", "Bluetooth-Tastatur"));
  switch (s.keyboard) {
    case Keyboard::Passkey:
      center(TOP + 24, t.big, t.text, (s.keyboard_code + std::string(6 - s.keyboard_code.size(), '-')).c_str());
      center(TOP + 62, t.small, t.dim, tr("Type the code from the other device + Enter", "Code vom anderen Gerät tippen + Enter"));
      break;
    case Keyboard::Connected: center(TOP + 34, t.normal, t.text, tr("Connected", "Verbunden")); break;
    case Keyboard::Failed:
      center(TOP + 34, t.normal, t.text, tr("Bluetooth did not start", "Bluetooth startet nicht"));
      center(122, t.small, t.dim, tr("Any key: back", "Beliebige Taste: zurück"));
      return;
    default:
      center(TOP + 30, t.normal, t.text, tr("Waiting for a device ...", "Warte auf ein Gerät ..."));
      center(TOP + 52, t.small, t.dim, tr("Connect in its Bluetooth settings", "Dort in den Bluetooth-Einstellungen verbinden"));
  }
  it.printf(W / 2, 106, t.small, t.dim, TextAlign::TOP_CENTER, "Layout: %s", s.keyboard_layout);
  center(122, t.small, t.dim, tr("G0 ends · Fn+L layout", "G0 beendet · Fn+L Layout"));
}

inline void draw(Display &it, State &s, const Theme &t, const Status &st, uint32_t now_ms) {
  it.fill(Color::BLACK);
  draw_status_bar(it, s, t, st);
  if (s.keyboard != Keyboard::Off) return draw_keyboard(it, s, t);
  switch (s.view) {
    case View::Favorites: draw_favorites(it, s, t); break;
    case View::Control: draw_control(it, s, t); break;
    case View::Music: draw_music(it, s, t, now_ms); break;
    case View::Assist: draw_assist(it, s, t); break;
    case View::Search: draw_search(it, s, t); break;
    case View::Text: draw_text(it, s, t); break;
  }
}

}  // namespace ui
