// Turns Cardputer keys into USB HID key codes for the Bluetooth keyboard (ADR 0015).
// HID sends key positions, not characters; the tablet or phone applies its own layout. The Cardputer's keys are
// labelled in US layout, so the code to send for a character depends on the layout set on the other side.
// No ESPHome dependencies, host test: tests/test_hid_keys.cpp.
#pragma once
#include "ui_state.h"

namespace hid {

enum Mod : uint8_t { CTRL = 0x01, SHIFT = 0x02, ALT = 0x04, GUI = 0x08, ALTGR = 0x40 };

// US works for all ASCII characters everywhere. The German layouts differ only in the characters below AltGr/Option.
enum class Layout : uint8_t { DE_APPLE, DE, US };
constexpr uint8_t LAYOUTS = 3;
inline const char *layout_name(Layout l) {
  return l == Layout::DE_APPLE ? "Deutsch (Apple)" : l == Layout::DE ? "Deutsch (Android, PC)" : "US";
}

struct Stroke { uint8_t mods = 0, usage = 0; };
// Dead keys and composed characters need two strokes
struct Strokes {
  Stroke s[2];
  uint8_t n = 0;
  void add(uint8_t mods, uint8_t usage) { s[n++] = {mods, usage}; }
};

constexpr uint8_t SPACE = 0x2C;

inline uint8_t letter(char c, bool german) {  // c: a-z
  if (german && c == 'y') c = 'z';
  else if (german && c == 'z') c = 'y';
  return 0x04 + (c - 'a');
}

struct Symbol { char ch; uint8_t mods, usage; bool dead; };

constexpr Symbol SYMBOLS_US[] = {
    {'!', SHIFT, 0x1E, false}, {'@', SHIFT, 0x1F, false}, {'#', SHIFT, 0x20, false}, {'$', SHIFT, 0x21, false},
    {'%', SHIFT, 0x22, false}, {'^', SHIFT, 0x23, false}, {'&', SHIFT, 0x24, false}, {'*', SHIFT, 0x25, false},
    {'(', SHIFT, 0x26, false}, {')', SHIFT, 0x27, false}, {'-', 0, 0x2D, false}, {'_', SHIFT, 0x2D, false},
    {'=', 0, 0x2E, false}, {'+', SHIFT, 0x2E, false}, {'[', 0, 0x2F, false}, {'{', SHIFT, 0x2F, false},
    {']', 0, 0x30, false}, {'}', SHIFT, 0x30, false}, {'\\', 0, 0x31, false}, {'|', SHIFT, 0x31, false},
    {';', 0, 0x33, false}, {':', SHIFT, 0x33, false}, {'\'', 0, 0x34, false}, {'"', SHIFT, 0x34, false},
    {'`', 0, 0x35, false}, {'~', SHIFT, 0x35, false}, {',', 0, 0x36, false}, {'<', SHIFT, 0x36, false},
    {'.', 0, 0x37, false}, {'>', SHIFT, 0x37, false}, {'/', 0, 0x38, false}, {'?', SHIFT, 0x38, false},
};
// Same on both German layouts
constexpr Symbol SYMBOLS_DE[] = {
    {'!', SHIFT, 0x1E, false}, {'"', SHIFT, 0x1F, false}, {'$', SHIFT, 0x21, false}, {'%', SHIFT, 0x22, false},
    {'&', SHIFT, 0x23, false}, {'/', SHIFT, 0x24, false}, {'(', SHIFT, 0x25, false}, {')', SHIFT, 0x26, false},
    {'=', SHIFT, 0x27, false}, {'?', SHIFT, 0x2D, false}, {'`', SHIFT, 0x2E, true}, {'+', 0, 0x30, false},
    {'*', SHIFT, 0x30, false}, {'#', 0, 0x32, false}, {'\'', SHIFT, 0x32, false}, {'^', 0, 0x35, true},
    {',', 0, 0x36, false}, {';', SHIFT, 0x36, false}, {'.', 0, 0x37, false}, {':', SHIFT, 0x37, false},
    {'-', 0, 0x38, false}, {'_', SHIFT, 0x38, false}, {'<', 0, 0x64, false}, {'>', SHIFT, 0x64, false},
};
constexpr Symbol SYMBOLS_DE_PC[] = {
    {'@', ALTGR, 0x14, false}, {'[', ALTGR, 0x25, false}, {']', ALTGR, 0x26, false}, {'{', ALTGR, 0x24, false},
    {'}', ALTGR, 0x27, false}, {'\\', ALTGR, 0x2D, false}, {'|', ALTGR, 0x64, false}, {'~', ALTGR, 0x30, false},
};
constexpr Symbol SYMBOLS_DE_APPLE[] = {
    {'@', ALT, 0x0F, false}, {'[', ALT, 0x22, false}, {']', ALT, 0x23, false}, {'{', ALT, 0x25, false},
    {'}', ALT, 0x26, false}, {'\\', ALT | SHIFT, 0x24, false}, {'|', ALT, 0x24, false}, {'~', ALT, 0x11, true},
};

template<size_t N> inline bool find_symbol(const Symbol (&table)[N], char c, Strokes &out) {
  for (const auto &s : table) {
    if (s.ch != c) continue;
    out.add(s.mods, s.usage);
    if (s.dead) out.add(0, SPACE);  // a dead key followed by space gives the character itself
    return true;
  }
  return false;
}

inline Strokes strokes_for(char c, Layout layout) {
  Strokes out;
  bool german = layout != Layout::US;
  if (c >= 'a' && c <= 'z') out.add(0, letter(c, german));
  else if (c >= 'A' && c <= 'Z') out.add(SHIFT, letter(c + 32, german));
  else if (c >= '1' && c <= '9') out.add(0, 0x1E + (c - '1'));
  else if (c == '0') out.add(0, 0x27);
  else if (c == ' ') out.add(0, SPACE);
  else if (!german) find_symbol(SYMBOLS_US, c, out);
  else if (!find_symbol(SYMBOLS_DE, c, out)) {
    if (layout == Layout::DE) find_symbol(SYMBOLS_DE_PC, c, out);
    else find_symbol(SYMBOLS_DE_APPLE, c, out);
  }
  return out;
}

// Alt + a, o, u, s = ä, ö, ü, ß (with Shift Ä, Ö, Ü), Alt + e = €; the Cardputer has no keys for them.
// US layout: Option/Alt + u is a dead diaeresis on Apple devices and Android; it has no common key for €.
inline Strokes german_character(char c, Layout layout) {
  Strokes out;
  uint8_t shift = c >= 'A' && c <= 'Z' ? SHIFT : 0;
  char l = shift ? c + 32 : c;
  if (layout == Layout::US) {
    if (l == 's') out.add(ALT, letter('s', false));
    if (l != 'a' && l != 'o' && l != 'u') return out;
    out.add(ALT, letter('u', false));
    out.add(shift, letter(l, false));
    return out;
  }
  switch (l) {
    case 'a': out.add(shift, 0x34); break;
    case 'o': out.add(shift, 0x33); break;
    case 'u': out.add(shift, 0x2F); break;
    case 's': out.add(0, 0x2D); break;
    case 'e': out.add(layout == Layout::DE ? ALTGR : ALT, letter('e', true)); break;
  }
  return out;
}

// Key number and Cardputer modifiers (ui::Mod) to strokes; none for keys without a meaning on the other side
inline Strokes resolve(uint8_t key_number, uint8_t mods, Layout layout) {
  Strokes out;
  ui::Input in = ui::decode(key_number, mods);
  uint8_t held = (mods & ui::CTRL ? CTRL : 0) | (mods & ui::OPT ? GUI : 0) | (mods & ui::ALT ? ALT : 0);
  uint8_t usage = 0;
  switch (in.key) {
    case ui::Key::Char: {
      if (in.fn) return out;
      if (held == ALT) {
        out = german_character(in.ch, layout);
        if (out.n) return out;
      }
      out = strokes_for(in.ch, layout);
      for (uint8_t i = 0; i < out.n; i++) out.s[i].mods |= held;
      return out;
    }
    case ui::Key::Enter: usage = 0x28; break;
    case ui::Key::Escape: usage = 0x29; break;
    case ui::Key::Backspace: usage = 0x2A; break;
    case ui::Key::Tab: usage = 0x2B; break;
    case ui::Key::Delete: usage = 0x4C; break;
    case ui::Key::Right: usage = 0x4F; break;
    case ui::Key::Left: usage = 0x50; break;
    case ui::Key::Down: usage = 0x51; break;
    case ui::Key::Up: usage = 0x52; break;
    default: return out;
  }
  out.add(held | (mods & ui::SHIFT ? SHIFT : 0), usage);
  return out;
}

// One key down at a time: a new key releases the previous one, so overlapping fast typing arrives in order. The last
// stroke stays down until the key is released, which gives key repeat on the other side.
struct Typer {
  uint8_t held = 0;  // key number, 0 = none
  template<typename F> void press(uint8_t key, uint8_t mods, Layout layout, F send) {
    Strokes s = resolve(key, mods, layout);
    if (s.n == 0) return;
    if (held) send(Stroke{});
    for (uint8_t i = 0; i < s.n; i++) {
      if (i) send(Stroke{});
      send(s.s[i]);
    }
    held = key;
  }
  template<typename F> void release(uint8_t key, F send) {
    if (key != held) return;
    held = 0;
    send(Stroke{});
  }
};

inline Typer &typer() {
  static Typer t;
  return t;
}

}  // namespace hid
