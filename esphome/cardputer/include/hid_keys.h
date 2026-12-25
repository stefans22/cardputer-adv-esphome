// Turns Cardputer keys into USB HID key codes for the Bluetooth keyboard (ADR 0015).
// HID sends key positions, not characters. The Cardputer has US keys, so with a US layout on the tablet or phone every
// key gives what is printed on it.
// No ESPHome dependencies, host test: tests/test_hid_keys.cpp.
#pragma once
#include <cstring>
#include "ui_state.h"

namespace hid {

enum Mod : uint8_t { CTRL = 0x01, SHIFT = 0x02, ALT = 0x04, GUI = 0x08 };

struct Stroke { uint8_t mods = 0, usage = 0; };
// Umlauts need two strokes
struct Strokes {
  Stroke s[2];
  uint8_t n = 0;
  void add(uint8_t mods, uint8_t usage) { s[n++] = {mods, usage}; }
};

// c: character of the key without Shift
inline uint8_t usage_of(char c) {
  if (c >= 'a' && c <= 'z') return 0x04 + (c - 'a');
  if (c >= '1' && c <= '9') return 0x1E + (c - '1');
  if (c == '0') return 0x27;
  if (c == ' ') return 0x2C;
  static constexpr char FROM_2D[] = "-=[]\\", FROM_33[] = ";'`,./";
  if (const char *p = strchr(FROM_2D, c)) return 0x2D + (p - FROM_2D);
  if (const char *p = strchr(FROM_33, c)) return 0x33 + (p - FROM_33);
  return 0;
}

// Key number and Cardputer modifiers (ui::Mod) to strokes; none for keys without a meaning on the other side
inline Strokes resolve(uint8_t key_number, uint8_t mods) {
  Strokes out;
  uint8_t shift = mods & ui::SHIFT ? SHIFT : 0;
  uint8_t held = (mods & ui::CTRL ? CTRL : 0) | (mods & ui::OPT ? GUI : 0) | (mods & ui::ALT ? ALT : 0);
  uint8_t usage = 0;
  ui::Input in = ui::decode(key_number, mods & ~ui::SHIFT);
  switch (in.key) {
    case ui::Key::Char:
      if (in.fn) return out;
      if (held == ALT && (in.ch == 'a' || in.ch == 'o' || in.ch == 'u')) {
        // ä ö ü: Alt + u is a dead diaeresis on Apple devices and in Android's default layout. Alt + s is ß there
        // anyway.
        out.add(ALT, usage_of('u'));
        out.add(shift, usage_of(in.ch));
        return out;
      }
      usage = usage_of(in.ch);
      break;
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
  out.add(held | shift, usage);
  return out;
}

// One key down at a time: a new key releases the previous one, so overlapping fast typing arrives in order. The last
// stroke stays down until the key is released, which gives key repeat on the other side.
struct Typer {
  uint8_t held = 0;  // key number, 0 = none
  template<typename F> void press(uint8_t key, uint8_t mods, F send) {
    Strokes s = resolve(key, mods);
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
