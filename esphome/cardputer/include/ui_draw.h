// Drawing of all views. The logic lives in ui_state.h; this is only the layout for 240 x 135 px.
// Called from the display lambda in packages/ui.yaml.
#pragma once
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>
#include "esphome/components/display/display.h"
#include "esphome/components/font/font.h"
#include "ui_motion.h"
#include "ui_state.h"

namespace ui {

using esphome::Color;
using esphome::display::Display;
using esphome::display::TextAlign;
using esphome::font::Font;

// The display with a horizontal offset, so that a view can slide in without knowing about it
class Canvas {
 public:
  explicit Canvas(Display &display) : it_(display) {}
  int dx = 0;
  int hint_left = 0;  // width of the layer in the left corner of the hint line

  int get_width() { return it_.get_width(); }
  void fill(Color c) { it_.fill(c); }
  void get_text_bounds(int x, int y, const char *t, Font *f, TextAlign a, int *x1, int *y1, int *w, int *h) {
    it_.get_text_bounds(x, y, t, f, a, x1, y1, w, h);
  }
  void print(int x, int y, Font *f, Color c, TextAlign a, const char *t, Color bg = Color::BLACK) {
    it_.print(x + dx, y, f, c, a, t, bg);
  }
  void print(int x, int y, Font *f, Color c, const char *t, Color bg = Color::BLACK) {
    it_.print(x + dx, y, f, c, TextAlign::TOP_LEFT, t, bg);
  }
  template<typename... Args>
  void printf(int x, int y, Font *f, Color c, Color bg, TextAlign a, const char *format, Args... args) {
    it_.printf(x + dx, y, f, c, bg, a, format, args...);
  }
  template<typename... Args>
  void printf(int x, int y, Font *f, Color c, TextAlign a, const char *format, Args... args) {
    it_.printf(x + dx, y, f, c, a, format, args...);
  }
  void strftime(int x, int y, Font *f, Color c, Color bg, TextAlign a, const char *format, esphome::ESPTime time) {
    it_.strftime(x + dx, y, f, c, bg, a, format, time);
  }
  void filled_rectangle(int x, int y, int w, int h, Color c) { it_.filled_rectangle(x + dx, y, w, h, c); }
  void rectangle(int x, int y, int w, int h, Color c) { it_.rectangle(x + dx, y, w, h, c); }
  void horizontal_line(int x, int y, int w, Color c) { it_.horizontal_line(x + dx, y, w, c); }
  void vertical_line(int x, int y, int h, Color c) { it_.vertical_line(x + dx, y, h, c); }

 private:
  Display &it_;
};

struct Theme {
  Font *small, *normal, *big, *icons, *icons_big;
  Color bar, accent, text, dim;
};

// Values for the status bar, read from the sensors in the lambda
struct Status {
  bool time_valid;
  esphome::ESPTime now;
  bool has_battery;
  float battery;
};

static constexpr int TOP = 22, LINE = 19;  // content starts below the status bar; row height of lists
static constexpr int HINT = 120;           // line with the keys that work right now

// Colors printed on the Cardputer-Adv: Fn functions red, shifted characters blue, Opt green, Ctrl and Alt grey.
// The normal characters are black there and white on the black display.
static const Color KEY_FN(0xFF4B3A), KEY_SHIFT(0x2F68A4), KEY_SHIFT_TEXT(0x6AA5E8), KEY_OPT(0x30CC96), KEY_GREY(0xC8CCD0);
static const Color TRACK(0x46505A);  // empty part of a bar on a selected row
static const Color STALE(0xFFB020);  // states that Home Assistant has not confirmed yet

// Palette of the control view; the integration has the matching hues (COLOR_HUES in entries.py)
static constexpr uint32_t COLORS[State::COLOR_COUNT] = {0xFF4040, 0xFF8A30, 0xFFD23A, 0x7ADB4A, 0x35D6A0,
                                                        0x40C8F0, 0x5A8CFF, 0xA56BFF, 0xFF6BC0};

inline int text_width(Canvas &it, Font *f, const std::string &t) {
  int x, y, w, h;
  it.get_text_bounds(0, 0, t.c_str(), f, TextAlign::TOP_LEFT, &x, &y, &w, &h);
  return w;
}

// Color of a state: amber while it may be out of date
inline Color state_color(const State &s, Color fresh) { return s.link == Link::Ready ? fresh : STALE; }

// The row the selection bar covers most; while the bar moves, that one looks selected
inline int bar_row(const Pose &p) { return int(p.bar + 0.5f); }

// Shorten text until it fits max_w pixels without cutting UTF-8 characters
inline std::string fit(Canvas &it, Font *f, const std::string &t, int max_w) {
  std::string r = t;
  while (!r.empty() && text_width(it, f, r) > max_w) {
    r.pop_back();
    while (!r.empty() && (r.back() & 0xC0) == 0x80) r.pop_back();
  }
  return r;
}

// Wrap text at spaces into lines of at most max_w pixels
inline std::vector<std::string> wrap(Canvas &it, Font *f, const std::string &t, int max_w) {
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

inline void bar(Canvas &it, const Theme &t, int x, int y, int w, int h, float frac) {
  frac = frac < 0 ? 0 : (frac > 1 ? 1 : frac);
  it.filled_rectangle(x, y, w, h, TRACK);
  if (frac > 0) it.filled_rectangle(x, y, int(w * frac), h, t.accent);
}

// Input line with text cursor and an optional grey suggestion after the cursor
inline void input_line(Canvas &it, const Theme &t, Font *f, int x, int y, int h, const State &s,
                       const std::string &suggestion = "") {
  it.print(x, y, f, t.text, s.input.c_str());
  int cx = x + (s.caret > 0 ? text_width(it, f, s.input.substr(0, s.caret)) : 0);
  if (!suggestion.empty()) it.print(cx + 1, y, f, t.dim, suggestion.c_str());
  it.vertical_line(cx, y, h, t.accent);
}

// Arrow as printed on the keys: d is one of ^ v < >
inline void arrow(Canvas &it, char d, int x, int y, Color c) {
  for (int i = 0; i < 4; i++) {
    if (d == '^') it.horizontal_line(x + 3 - i, y + 5 + i, 1 + 2 * i, c);
    if (d == 'v') it.horizontal_line(x + i, y + 5 + i, 7 - 2 * i, c);
    if (d == '<') it.vertical_line(x + i, y + 7 - i, 1 + 2 * i, c);
    if (d == '>') it.vertical_line(x + 3 - i, y + 7 - i, 1 + 2 * i, c);
  }
}

// One part of the hint line. Keys have the color of their print, what they do is grey.
struct Hint {
  enum Kind : uint8_t { Arrows, Space, Fn, Shift, Opt, Key, Text } kind;
  const char *s = "";  // Arrows: ^ v < >
};

inline void hints(Canvas &it, const Theme &t, std::initializer_list<Hint> parts) {
  auto width = [&](const Hint &h) {
    return h.kind == Hint::Arrows ? 9 * (int) strlen(h.s) : h.kind == Hint::Space ? 13
           : text_width(it, t.small, h.s) + (h.kind == Hint::Text ? 8 : 3);
  };
  int w = -8;
  for (const auto &h : parts) w += width(h);
  int x = std::max((it.get_width() - w) / 2, it.hint_left + 4);  // centered unless the layer is in the way
  for (const auto &h : parts) {
    if (h.kind == Hint::Arrows) {
      for (int i = 0; h.s[i]; i++) arrow(it, h.s[i], x + 9 * i, HINT, KEY_FN);
    } else if (h.kind == Hint::Space) {
      it.horizontal_line(x, HINT + 10, 10, t.text);
      it.vertical_line(x, HINT + 7, 3, t.text);
      it.vertical_line(x + 9, HINT + 7, 3, t.text);
    } else {
      Color c = h.kind == Hint::Fn ? KEY_FN : h.kind == Hint::Shift ? KEY_SHIFT_TEXT : h.kind == Hint::Opt ? KEY_OPT
                : h.kind == Hint::Key ? t.text : t.dim;
      it.print(x, HINT, t.small, c, h.s);
    }
    x += width(h);
  }
}

// What Space does with this entity
inline const char *space_label(const Favorite &f) {
  std::string d = domain_of(f.entity);
  if (d == "media_player") return f.state == "playing" ? tr("pause", "Pause") : tr("play", "Start");
  if (d == "button" || d == "input_button" || d == "scene" || d == "script") return tr("run", "auslösen");
  if (d == "lock") return f.state == "unlocked" ? tr("lock", "abschließen") : tr("unlock", "aufschließen");
  if (d == "cover") return is_active(f.state) ? tr("close", "schließen") : tr("open", "öffnen");
  return is_active(f.state) ? tr("off", "aus") : tr("on", "an");
}

// The keys that work now; follows the layer, so a held or tapped modifier changes the line
inline void draw_hints(Canvas &it, const State &s, const Theme &t) {
  using H = Hint;
  const Layer layer = s.layer();
  const H ok{H::Key, "ok"}, space{H::Space}, esc{H::Fn, "esc"}, ud{H::Arrows, "^v"}, lr{H::Arrows, "<>"};
  const H back{H::Text, tr("back", "zurück")}, open{H::Text, tr("open", "öffnen")};
  if (s.talking)
    return hints(it, t, {{H::Opt, "opt"}, {H::Text, tr("release to send", "loslassen: Frage senden")}});
  if (layer == Layer::Shift && s.has_input())
    return hints(it, t, {{H::Shift, "A-Z !?"}, {H::Text, tr("next character", "nächstes Zeichen")}, {H::Key, "tab"}, back});
  if (layer == Layer::Shift)
    return hints(it, t, {{H::Shift, "A-Z"}, {H::Text, tr("search", "Suche")}, {H::Key, "tab"}, {H::Text, tr("previous tab", "Reiter zurück")}});
  switch (s.view) {
    case View::Favorites: {
      static constexpr const char *KEYS[] = {"", "1 ok", "1-2 ok", "1-3 ok", "1-4 ok", "1-5 ok"};
      const char *keys = KEYS[s.favorites.size()];
      if (!s.favorites.empty())
        hints(it, t, {{H::Key, keys}, open, space, {H::Text, tr("switch", "schalten")}, s.tiles() ? ud : lr,
                      {H::Text, tr("value", "Wert")}});
      break;
    }
    case View::Control: {
      const Favorite &f = s.detail;
      const H sp{H::Text, space_label(f)}, value{H::Text, tr("value", "Wert")}, rows{H::Text, tr("row", "Zeile")};
      std::string d = domain_of(f.entity);
      if (d == "media_player")
        hints(it, t, {lr, {H::Text, tr("volume", "laut")}, space, sp, {H::Key, "[ ]"}, {H::Text, tr("track", "Titel")}, esc, back});
      else if (s.rows().size() > 1)
        hints(it, t, {{H::Key, s.selected_row() == State::Row::Color ? "1-9" : "0-9"}, lr, value, ud, rows, space, sp, esc, back});
      else if (d == "climate")
        hints(it, t, {lr, value, space, sp, esc, back});
      else if (d == "light" || d == "cover" || d == "fan")
        hints(it, t, {{H::Key, "0-9"}, lr, value, space, sp, esc, back});
      else
        hints(it, t, {space, sp, esc, back});
      break;
    }
    case View::Music:
      if (s.player_list)
        hints(it, t, {ud, {H::Text, tr("select", "wählen")}, ok, {H::Text, tr("accept", "übernehmen")}, esc, back});
      else if (!s.players.empty())
        hints(it, t, {lr, {H::Text, tr("volume", "laut")}, ud, {H::Text, "Player"}, space,
                      {H::Text, s.np.state == "playing" ? tr("pause", "Pause") : tr("play", "Start")}, {H::Key, "[ ]"},
                      {H::Text, tr("track", "Titel")}});
      break;
    case View::Search:
      if (!s.input.empty() && s.hits.empty())
        hints(it, t, {{H::Fn, "fn"}, ok, {H::Text, tr("ask Assist", "Assist fragen")}, esc, back});
      else if (!s.hits.empty())
        hints(it, t, {ud, {H::Text, tr("match", "Treffer")}, {H::Arrows, ">"}, {H::Text, tr("complete", "ergänzen")}, ok, open});
      break;
    case View::Assist:
      if (layer == Layer::Fn)
        hints(it, t, {ud, {H::Text, tr("past questions", "alte Fragen")}, lr, {H::Text, "Cursor"}, esc, back});
      else
        hints(it, t, {ok, {H::Text, tr("ask", "fragen")}, {H::Fn, "fn"}, {H::Text, tr("arrows, esc", "Pfeile, esc")}, {H::Opt, "opt"},
                      {H::Text, tr("talk", "sprechen")}});
      break;
    case View::Keyboard:
      hints(it, t, {ok, {H::Text, tr("start", "starten")}, esc, back});
      break;
    case View::Tv:
      hints(it, t, {{H::Fn, "del"}, back, space, {H::Text, tr("play/pause", "Pause")}, esc, {H::Text, tr("leave", "verlassen")}});
      break;
    case View::Text:
      if (layer == Layer::Fn)
        hints(it, t, {lr, {H::Text, "Cursor"}, {H::Fn, "del"}, {H::Text, tr("delete", "entfernen")}, esc, {H::Text, tr("discard", "verwerfen")}});
      else if (s.field_entity.empty())
        hints(it, t, {{H::Fn, "fn"}, {H::Text, "+"}, esc, back});
      else
        hints(it, t, {ok, {H::Text, tr("replaces TV text", "ersetzt den TV-Text")}, {H::Fn, "fn"}, {H::Text, tr("arrows, esc", "Pfeile, esc")}});
      break;
  }
}

// Layer that is on top now, in the left corner of the hint line; looks like the print on the keys
inline void draw_layer(Canvas &it, const State &s, const Theme &t) {
  struct Look { const char *name; Color bg, fg; };
  const Look looks[] = {{"fn", KEY_FN, Color::BLACK}, {"abc", t.text, Color::BLACK}, {"Aa", KEY_SHIFT, t.text},
                        {"ctrl", KEY_GREY, Color::BLACK}, {"opt", KEY_OPT, Color::BLACK}, {"alt", KEY_GREY, Color::BLACK}};
  const Look &l = looks[(int) s.layer()];
  it.hint_left = text_width(it, t.small, l.name) + 4;
  it.filled_rectangle(0, HINT + 1, it.hint_left, 14, l.bg);
  it.print(2, HINT, t.small, l.fg, l.name, l.bg);
}

// A dot for each tab on the left, the name of the tab in the middle, battery and time on the right. Without a connection
// the reason takes the place of the name.
inline void draw_status_bar(Canvas &it, const State &s, const Theme &t, const Status &st, const Pose &p) {
  const int W = it.get_width();
  it.filled_rectangle(0, 0, W, 18, t.bar);
  const char *names[] = {tr("Favorites", "Favoriten"), tr("Search", "Suche"), "Assist", tr("Music", "Musik"),
                         tr("Keyboard", "Tastatur")};
  const int active = int(p.tab + 0.5f);
  const bool talk = active == 2 && s.voice == Voice::Listening;  // green while listening, like Opt
  for (int i = 0; i < 5; i++) it.filled_rectangle(5 + i * 8, 7, 4, 4, t.dim);
  it.filled_rectangle(5 + int(p.tab * 8 + 0.5f), 7, 4, 4, talk ? KEY_OPT : t.accent);  // slides to the new tab
  const char *title = names[active];
  Color color = talk ? KEY_OPT : t.text;
  switch (s.notice()) {
    case Notice::None: break;
    case Notice::Connecting: title = tr("Connecting ...", "Verbinde ..."); color = STALE; break;
    case Notice::NoHomeAssistant: title = tr("HA offline", "HA getrennt"); color = KEY_FN; break;
    case Notice::NoWifi: title = tr("No Wi-Fi", "Kein WLAN"); color = KEY_FN; break;
  }
  it.print(W / 2, 2, t.small, color, TextAlign::TOP_CENTER, title, t.bar);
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
  }
}

// Up to three favorites side by side with equal gaps, the name in up to two lines
inline void draw_tiles(Canvas &it, const State &s, const Theme &t, const Pose &p) {
  const int n = s.favorites.size(), w = n == 1 ? 160 : n == 2 ? 100 : 78, h = HINT - TOP - 2;
  auto left = [&](int i) { return (it.get_width() - n * w) * (i + 1) / (n + 1) + i * w; };
  const int from = int(p.bar);
  it.filled_rectangle(left(from) + int((p.bar - from) * (left(from + 1) - left(from)) + 0.5f), TOP - 1, w, h, t.bar);
  for (int i = 0; i < n; i++) {
    const auto &f = s.favorites[i];
    const int x = left(i), cx = x + w / 2;
    bool sel = i == bar_row(p), on = is_active(f.state);
    Color bg = sel ? t.bar : Color::BLACK;
    it.printf(x + 5, TOP, t.normal, t.text, bg, TextAlign::TOP_LEFT, "%d", i + 1);
    it.print(cx, TOP + 5, t.icons_big, on ? t.accent : t.dim, TextAlign::TOP_CENTER, icon_for(f).c_str(), bg);
    auto lines = wrap(it, t.small, f.name, w - 6);
    if (lines.size() > 2) lines = {lines[0], f.name.substr(lines[0].size() + 1)};
    int y = TOP + (lines.size() > 1 ? 49 : 56);
    for (const auto &line : lines) {
      it.print(cx, y, t.small, sel ? t.text : t.dim, TextAlign::TOP_CENTER, fit(it, t.small, line, w - 6).c_str(), bg);
      y += 14;
    }
    it.print(cx, TOP + 79, t.small, state_color(s, on ? t.text : t.dim), TextAlign::TOP_CENTER, fit(it, t.small, f.text, w - 6).c_str(), bg);
  }
}

inline void draw_favorites(Canvas &it, const State &s, const Theme &t, const Pose &p) {
  const int W = it.get_width();
  if (s.favorites.empty()) {
    it.print(W / 2, 55, t.normal, t.dim, TextAlign::CENTER, tr("No favorites", "Keine Favoriten"));
    it.print(W / 2, 80, t.small, t.dim, TextAlign::CENTER,
             s.favorites_from_ha ? tr("Choose them in the integration", "In der Integration auswählen")
                                 : tr("Waiting for Home Assistant ...", "Warte auf Home Assistant ..."));
    return;
  }
  if (s.tiles()) return draw_tiles(it, s, t, p);
  it.filled_rectangle(0, TOP - 1 + int(p.bar * LINE + 0.5f), W, LINE, t.bar);
  for (int i = 0; i < (int) s.favorites.size(); i++) {
    const auto &f = s.favorites[i];
    int y = TOP - 1 + i * LINE;
    bool sel = i == bar_row(p), on = is_active(f.state);
    Color bg = sel ? t.bar : Color::BLACK;  // anti-aliasing blends with the background
    it.printf(4, y, t.normal, t.text, bg, TextAlign::TOP_LEFT, "%d", i + 1);  // white like the key
    it.print(18, y + 1, t.icons, on ? t.accent : t.dim, icon_for(f).c_str(), bg);
    std::string text = fit(it, t.small, f.text, W / 2);
    int tw = text.empty() ? 0 : text_width(it, t.small, text);
    it.print(W - 4, y + 2, t.small, state_color(s, on ? t.text : t.dim), TextAlign::TOP_RIGHT, text.c_str(), bg);
    it.print(38, y, t.normal, sel ? t.text : t.dim, fit(it, t.normal, f.name, W - 46 - tw).c_str(), bg);
  }
}

// Title, progress and volume of a player; volume < 0: unknown
inline void draw_player(Canvas &it, const State &s, const Theme &t, uint32_t now_ms, float volume) {
  const int W = it.get_width();
  const auto &np = s.np;
  bool playing = np.state == "playing";
  it.print(4, 45, t.icons, playing ? t.accent : t.dim, utf8(playing ? 0xF040A : 0xF03E4).c_str());
  it.print(24, 43, t.normal, t.text, fit(it, t.normal, np.title.empty() ? "–" : np.title, W - 28).c_str());
  std::string by = np.artist + (np.artist.empty() || np.album.empty() ? "" : " · ") + np.album;
  it.print(24, 62, t.small, t.dim, fit(it, t.small, by, W - 28).c_str());
  if (np.duration > 0) {
    float pos = s.position_now(now_ms);
    it.print(4, 81, t.small, t.dim, mmss(pos).c_str());
    bar(it, t, 40, 87, 160, 4, pos / np.duration);
    it.print(W - 4, 81, t.small, t.dim, TextAlign::TOP_RIGHT, mmss(np.duration).c_str());
  }
  if (volume < 0) return;
  it.print(4, 98, t.icons, t.dim, utf8(0xF057E).c_str());
  bar(it, t, 40, 104, 160, 6, volume);
  it.printf(W - 4, 99, t.small, t.text, TextAlign::TOP_RIGHT, "%.0f %%", volume * 100);
}

// Light with color or color temperature: one row for each value
inline void draw_light_rows(Canvas &it, const State &s, const Theme &t, const Pose &p) {
  const int W = it.get_width();
  const Favorite &f = s.detail;
  const auto rows = s.rows();
  char value[16];
  it.filled_rectangle(0, 46 + int(p.bar * 23 + 0.5f), W, 22, t.bar);
  for (size_t i = 0; i < rows.size(); i++) {
    int y = 46 + i * 23;
    bool sel = (int) i == bar_row(p);
    Color bg = sel ? t.bar : Color::BLACK, fg = sel ? t.text : t.dim;
    const char *names[] = {tr("Brightness", "Helligkeit"), tr("Color", "Farbe"), tr("White", "Weißton")};
    it.print(6, y + 4, t.small, fg, names[(int) rows[i]], bg);
    if (rows[i] == State::Row::Color) {
      for (int c = 0; c < State::COLOR_COUNT; c++) {
        int x = 72 + c * 18;
        it.filled_rectangle(x, y + 3, 16, 16, Color(COLORS[c]));
        it.printf(x + 8, y + 4, t.small, Color::BLACK, Color(COLORS[c]), TextAlign::TOP_CENTER, "%d", c + 1);
        if (c == f.color) it.rectangle(x - 1, y + 2, 18, 18, t.text);
      }
      continue;
    }
    bool white = rows[i] == State::Row::White;
    if (white && f.kelvin == 0) snprintf(value, sizeof(value), "–");
    else snprintf(value, sizeof(value), white ? "%.0f K" : "%.0f %%", white ? (float) f.kelvin : f.level);
    bar(it, t, 72, y + 8, 110, 6, (white ? f.white : f.level) / 100.0f);
    it.print(W - 6, y + 4, t.small, fg, TextAlign::TOP_RIGHT, value, bg);
  }
}

inline void draw_control(Canvas &it, const State &s, const Theme &t, uint32_t now_ms, const Pose &p) {
  const int W = it.get_width();
  const Favorite *f = s.selected();
  if (f == nullptr) return;
  std::string d = domain_of(f->entity);
  bool on = is_active(f->state), rows = s.rows().size() > 1, media = d == "media_player";
  int tw = rows || media ? text_width(it, t.small, f->text) + 8 : 0;
  it.print(4, TOP + 1, t.icons, on ? t.accent : t.dim, icon_for(*f).c_str());
  it.print(24, TOP, t.normal, t.text, fit(it, t.normal, f->name, W - 28 - tw).c_str());
  if (tw) it.print(W - 4, TOP + 2, t.small, state_color(s, t.dim), TextAlign::TOP_RIGHT, f->text.c_str());
  if (media) {
    draw_player(it, s, t, now_ms, f->level < 0 ? -1 : f->level / 100.0f);
  } else if (rows) {
    draw_light_rows(it, s, t, p);
  } else if (d == "climate") {
    it.printf(W / 2, TOP + 26, t.big, state_color(s, t.text), TextAlign::TOP_CENTER, "%.1f °C", f->level);
    it.printf(W / 2, TOP + 62, t.small, t.dim, TextAlign::TOP_CENTER, tr("Target · now %s", "Soll · Ist %s"), f->text.c_str());
  } else if (f->level >= 0 && (d == "light" || d == "cover" || d == "fan")) {  // value in percent
    it.printf(W / 2, TOP + 24, t.big, state_color(s, on ? t.text : t.dim), TextAlign::TOP_CENTER, "%.0f %%", f->level);
    bar(it, t, 20, TOP + 62, W - 40, 6, f->level / 100.0f);
  } else {
    it.print(W / 2, TOP + 32, t.normal, state_color(s, t.text), TextAlign::TOP_CENTER, fit(it, t.normal, f->text, W - 8).c_str());
  }
}

inline void draw_music(Canvas &it, const State &s, const Theme &t, uint32_t now_ms, const Pose &p) {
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
    it.filled_rectangle(0, TOP - 1 + int(p.bar * LINE + 0.5f), W, LINE, t.bar);
    for (int i = first; i < first + rows && i < (int) s.players.size(); i++) {
      int y = TOP - 1 + (i - first) * LINE;
      bool sel = i - first == bar_row(p);
      Color bg = sel ? t.bar : Color::BLACK;
      it.print(4, y + 1, t.icons, i == (int) s.player ? t.accent : t.dim, speaker.c_str(), bg);
      it.print(24, y, t.normal, sel ? t.text : t.dim, fit(it, t.normal, s.players[i].name, W - 28).c_str(), bg);
    }
    return;
  }
  it.print(4, TOP + 1, t.icons, t.accent, speaker.c_str());
  it.print(24, TOP, t.normal, t.text, fit(it, t.normal, s.players[s.player].name, W - 80).c_str());
  if (s.players.size() > 1) {
    char count[24];
    snprintf(count, sizeof(count), "%d/%d", (int) s.player + 1, (int) s.players.size());
    it.print(W - 4, TOP + 2, t.small, t.dim, TextAlign::TOP_RIGHT, count);
    int x = W - 24 - text_width(it, t.small, count);
    arrow(it, '^', x, TOP + 2, KEY_FN);
    arrow(it, 'v', x + 9, TOP + 2, KEY_FN);
  }
  draw_player(it, s, t, now_ms, s.np.volume);
}

// History (newest entry at the bottom), the phase above it if active, the input field and the hints at the bottom.
// Clamps chat_scroll to what can be scrolled, hence State is not const.
inline void draw_assist(Canvas &it, State &s, const Theme &t) {
  const int W = it.get_width(), bottom = 99, lh = 14;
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
  if (s.chat.empty()) it.print(W / 2, 55, t.small, t.dim, TextAlign::CENTER, tr("Type a question or hold opt to talk", "Frage tippen oder zum Sprechen opt halten"));
  it.horizontal_line(0, bottom, W, t.bar);
  input_line(it, t, t.small, 4, bottom + 3, 14, s);
}

inline void draw_search(Canvas &it, const State &s, const Theme &t, const Pose &p) {
  const int W = it.get_width();
  input_line(it, t, t.normal, 4, TOP, 16, s, s.suggestion);
  it.horizontal_line(0, TOP + 21, W, t.bar);  // as in Assist
  const char *note = s.input.empty() ? tr("Type a part of the name", "Teil des Namens eintippen")
                     : s.search == State::Search::Failed ? tr("Home Assistant does not answer", "Home Assistant antwortet nicht")
                     : !s.hits.empty() ? nullptr
                     : s.search == State::Search::Waiting ? tr("Searching ...", "Suche ...") : tr("No matches", "Keine Treffer");
  if (note) {
    it.print(W / 2, 75, t.small, t.dim, TextAlign::CENTER, note);
    return;
  }
  // Four matches, the selected one stays visible; domain on the right
  const int rows = 4, rl = 18, y0 = TOP + 26;
  int first = s.hit_cursor < (size_t) rows ? 0 : (int) s.hit_cursor - rows + 1;
  it.filled_rectangle(0, y0 - 1 + int(p.bar * rl + 0.5f), W, rl, t.bar);
  for (int i = first; i < first + rows && i < (int) s.hits.size(); i++) {
    const auto &e = s.hits[i];
    int y = y0 + (i - first) * rl;
    bool sel = i - first == bar_row(p);
    Color bg = sel ? t.bar : Color::BLACK;
    it.print(4, y + 1, t.icons, sel ? t.accent : t.dim, icon_for(e).c_str(), bg);
    std::string type = domain_label(domain_of(e.entity));
    it.print(W - 4, y + 2, t.small, t.dim, TextAlign::TOP_RIGHT, type.c_str(), bg);
    int dw = text_width(it, t.small, type);
    it.print(24, y + 1, t.small, sel ? t.text : t.dim, fit(it, t.small, e.name, W - 34 - dw).c_str(), bg);
  }
}

// Start of the Bluetooth keyboard
inline void draw_keyboard_tab(Canvas &it, const Theme &t) {
  const int W = it.get_width();
  it.print(W / 2, TOP + 4, t.icons_big, t.accent, TextAlign::TOP_CENTER, utf8(0xF030C).c_str());
  it.print(W / 2, TOP + 47, t.normal, t.text, TextAlign::TOP_CENTER, tr("Bluetooth keyboard", "Bluetooth-Tastatur"));
  it.print(W / 2, TOP + 69, t.small, t.dim, TextAlign::TOP_CENTER, tr("for tablet, phone, computer", "für Tablet, Handy, Computer"));
  it.print(W / 2, TOP + 83, t.small, t.dim, TextAlign::TOP_CENTER, tr("Stops playback on this device", "Stoppt die Wiedergabe auf diesem Gerät"));
}

// Remote for an Apple TV
inline void draw_tv(Canvas &it, const State &s, const Theme &t) {
  const int W = it.get_width(), cx = W / 2, cy = 80;
  if (s.tv >= s.tvs.size()) return;
  it.print(4, TOP + 1, t.icons, t.accent, utf8(0xF0502).c_str());
  it.print(24, TOP, t.normal, t.text, fit(it, t.normal, s.tvs[s.tv].name, W - 28).c_str());
  auto button = [&](char d, int x, int y) {
    it.filled_rectangle(x - 16, y - 10, 32, 20, t.bar);
    arrow(it, d, x - 3, y - 7, KEY_FN);
  };
  button('^', cx, cy - 24);
  button('v', cx, cy + 24);
  button('<', cx - 36, cy);
  button('>', cx + 36, cy);
  it.filled_rectangle(cx - 16, cy - 10, 32, 20, t.accent);
  it.print(cx, cy - 7, t.small, Color::BLACK, TextAlign::TOP_CENTER, "ok", t.accent);
}

// Text for a field that is open on a TV
inline void draw_text(Canvas &it, const State &s, const Theme &t) {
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
}

// Bluetooth keyboard. The typed text is not shown: it may be a password.
inline void draw_keyboard(Canvas &it, const State &s, const Theme &t) {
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
      center(HINT, t.small, t.dim, tr("Any key: back", "Beliebige Taste: zurück"));
      return;
    default:
      center(TOP + 30, t.normal, t.text, tr("Waiting for a device ...", "Warte auf ein Gerät ..."));
      center(TOP + 52, t.small, t.dim, tr("Connect in its Bluetooth settings", "Dort in den Bluetooth-Einstellungen verbinden"));
  }
  hints(it, t, {{Hint::Key, "G0"}, {Hint::Text, tr("ends the keyboard", "beendet die Tastatur")}});
}

inline void draw(Display &display, State &s, const Theme &t, const Status &st, uint32_t now_ms, const Pose &p) {
  Canvas it(display);
  it.fill(Color::BLACK);
  draw_status_bar(it, s, t, st, p);
  draw_layer(it, s, t);
  if (s.keyboard != Keyboard::Off) return draw_keyboard(it, s, t);
  it.dx = p.slide;
  switch (s.view) {
    case View::Favorites: draw_favorites(it, s, t, p); break;
    case View::Control: draw_control(it, s, t, now_ms, p); break;
    case View::Music: draw_music(it, s, t, now_ms, p); break;
    case View::Assist: draw_assist(it, s, t); break;
    case View::Search: draw_search(it, s, t, p); break;
    case View::Keyboard: draw_keyboard_tab(it, t); break;
    case View::Tv: draw_tv(it, s, t); break;
    case View::Text: draw_text(it, s, t); break;
  }
  it.dx = 0;
  draw_hints(it, s, t);
}

// Without movement, e.g. for the screenshots
inline void draw(Display &display, State &s, const Theme &t, const Status &st, uint32_t now_ms) {
  draw(display, s, t, st, now_ms, Motion::rest(s));
}

}  // namespace ui
