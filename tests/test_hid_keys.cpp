// Host test for the Bluetooth keyboard's key codes: types on the Cardputer and decodes the result with a model of a US
// layout on the receiving side. g++ -std=c++17 -I esphome/cardputer/include
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "hid_keys.h"

using namespace hid;

static char us_layout(uint8_t usage, bool shift) {  // HID usage table, keyboard page, from 0x04
  static const std::string base = "abcdefghijklmnopqrstuvwxyz1234567890\n\x1b\b\t -=[]\\#;'`,./";
  static const std::string shifted = "ABCDEFGHIJKLMNOPQRSTUVWXYZ!@#$%^&*()\n\x1b\b\t _+{}|~:\"~<>?";
  return (shift ? shifted : base).at(usage - 0x04);
}

static std::string decode_strokes(const std::vector<Stroke> &in) {
  static const std::map<char, std::string> UMLAUTS = {{'a', "ä"}, {'o', "ö"}, {'u', "ü"}, {'A', "Ä"}, {'O', "Ö"}, {'U', "Ü"}};
  std::string out;
  bool down = false, dead = false;
  for (const auto &s : in) {
    if (s.usage == 0) { down = false; continue; }
    assert(!down);  // always released before the next key, otherwise the same key twice would be lost
    down = true;
    char c = us_layout(s.usage, s.mods & SHIFT);
    if (s.mods & ALT) {
      if (c == 'u') dead = true;
      else if (c == 's') out += "ß";
      else assert(false);
    } else if (dead) {
      out += UMLAUTS.at(c);
      dead = false;
    } else {
      out += c;
    }
  }
  assert(!down && !dead);
  return out;
}

static uint8_t find(char ch) {
  for (int n = 1; n < 70; n++)
    if (ui::decode(n, 0).key == ui::Key::Char && ui::decode(n, 0).ch == ch) return n;
  assert(false);
  return 0;
}

int main() {
  std::vector<Stroke> sent;
  auto send = [&](Stroke s) { sent.push_back(s); };
  Typer t;
  auto type = [&](uint8_t key, uint8_t mods) {
    sent.clear();
    t.press(key, mods, send);
    t.release(key, send);
    return decode_strokes(sent);
  };
  // every printable key of the Cardputer, with and without Shift, gives the character printed on it
  int printable = 0;
  for (int r = 0; r < 7; r++)
    for (int c = 0; c < 8; c++)
      for (uint8_t mods : {0, (int) ui::SHIFT}) {
        uint8_t key = r * 10 + c + 1;
        ui::Input in = ui::decode(key, mods);
        if (in.key != ui::Key::Char) continue;
        assert(type(key, mods) == std::string(1, in.ch));
        printable++;
      }
  assert(printable == 47 * 2 + 2);  // 47 character keys and space

  assert(type(find('a'), ui::ALT) == "ä" && type(find('a'), ui::ALT | ui::SHIFT) == "Ä");
  assert(type(find('o'), ui::ALT) == "ö" && type(find('o'), ui::ALT | ui::SHIFT) == "Ö");
  assert(type(find('u'), ui::ALT) == "ü" && type(find('u'), ui::ALT | ui::SHIFT) == "Ü");
  assert(type(find('s'), ui::ALT) == "ß");

  // shortcuts
  Strokes z = resolve(find('z'), ui::CTRL | ui::SHIFT);
  assert(z.n == 1 && z.s[0].mods == (CTRL | SHIFT) && z.s[0].usage == 0x1D);
  assert(resolve(find('c'), ui::OPT).s[0].mods == GUI);

  // special keys: Fn + ; is up, with Shift to select text; Fn + other keys send nothing
  Strokes up = resolve(find(';'), ui::FN | ui::SHIFT);
  assert(up.n == 1 && up.s[0].mods == SHIFT && up.s[0].usage == 0x52);
  assert(resolve(find('l'), ui::FN).n == 0);

  // overlapping keys: the first is released when the second goes down; its own release changes nothing
  sent.clear();
  t.press(find('7'), 0, send);
  t.press(find('/'), 0, send);
  t.release(find('7'), send);
  t.release(find('/'), send);
  assert(sent.size() == 4 && decode_strokes(sent) == "7/");
  std::puts("hid_keys: all tests passed");
}
