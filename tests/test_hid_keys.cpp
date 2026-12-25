// Host test for the Bluetooth keyboard's key codes: types on the Cardputer and decodes the result with a model of the
// receiving side's layout. g++ -std=c++17 -I esphome/cardputer/include
#include <cassert>
#include <cstdio>
#include <map>
#include <string>
#include <vector>
#include "hid_keys.h"

using namespace hid;

// The receiving side, written down independently from the layout charts: usage -> base, shift, AltGr or Option.
// Dead keys are marked with a leading '~'.
struct Cap { std::string base, shift, alt, alt_shift; };
static std::map<uint8_t, Cap> host(Layout l) {
  std::map<uint8_t, Cap> m;
  for (int i = 0; i < 26; i++) m[0x04 + i] = {std::string(1, 'a' + i), std::string(1, 'A' + i), "", ""};
  m[0x2C] = {" ", " ", "", ""};
  auto row = [&](uint8_t first, std::vector<const char *> base, std::vector<const char *> shift) {
    for (size_t i = 0; i < base.size(); i++) m[first + i] = {base[i], shift[i], "", ""};
  };
  if (l == Layout::US) {
    row(0x1E, {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"}, {"!", "@", "#", "$", "%", "^", "&", "*", "(", ")"});
    row(0x2D, {"-", "=", "[", "]", "\\"}, {"_", "+", "{", "}", "|"});
    row(0x33, {";", "'", "`", ",", ".", "/"}, {":", "\"", "~", "<", ">", "?"});
    m[0x18].alt = "~¨";
    m[0x16].alt = "ß";
    return m;
  }
  std::swap(m[0x1C], m[0x1D]);  // y, z
  row(0x1E, {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0"}, {"!", "\"", "§", "$", "%", "&", "/", "(", ")", "="});
  row(0x2D, {"ß", "~´", "ü", "+"}, {"?", "~`", "Ü", "*"});
  row(0x32, {"#", "ö", "ä", "~^", ",", ".", "-"}, {"'", "Ö", "Ä", "°", ";", ":", "_"});
  m[0x64] = {"<", ">", "", ""};
  m[0x08].alt = "€";
  if (l == Layout::DE) {
    m[0x14].alt = "@"; m[0x24].alt = "{"; m[0x25].alt = "["; m[0x26].alt = "]"; m[0x27].alt = "}";
    m[0x2D].alt = "\\"; m[0x30].alt = "~"; m[0x64].alt = "|";
  } else {
    m[0x0F].alt = "@"; m[0x22].alt = "["; m[0x23].alt = "]"; m[0x24].alt = "|"; m[0x24].alt_shift = "\\";
    m[0x25].alt = "{"; m[0x26].alt = "}"; m[0x11].alt = "~~";
  }
  return m;
}

static std::string decode_strokes(const std::vector<Stroke> &in, Layout l) {
  auto m = host(l);
  uint8_t third = l == Layout::DE ? ALTGR : ALT;
  std::string out, dead;
  uint8_t down = 0;
  for (const auto &s : in) {
    if (s.usage == 0) { down = 0; continue; }
    assert(down == 0);  // always released before the next key, otherwise the same key twice would be lost
    down = s.usage;
    const Cap &c = m.at(s.usage);
    assert((s.mods & ~(SHIFT | third)) == 0);
    std::string t = s.mods == 0 ? c.base : s.mods == SHIFT ? c.shift : s.mods == third ? c.alt : c.alt_shift;
    assert(!t.empty());
    if (t.size() > 1 && t[0] == '~') { dead = t.substr(1); continue; }
    if (dead == "¨") {
      static const std::map<std::string, std::string> U = {{"a", "ä"}, {"o", "ö"}, {"u", "ü"}, {"A", "Ä"}, {"O", "Ö"}, {"U", "Ü"}};
      t = U.at(t);
    } else if (!dead.empty()) {
      assert(t == " ");
      t = dead;
    }
    dead.clear();
    out += t;
  }
  assert(down == 0 && dead.empty());
  return out;
}

int main() {
  for (Layout l : {Layout::DE_APPLE, Layout::DE, Layout::US}) {
    std::vector<Stroke> sent;
    auto send = [&](Stroke s) { sent.push_back(s); };
    Typer t;
    auto type = [&](uint8_t key, uint8_t mods) {
      sent.clear();
      t.press(key, mods, l, send);
      t.release(key, send);
      return decode_strokes(sent, l);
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
    // Alt gives umlauts: a, o, u, s
    auto find = [](char ch) -> uint8_t {
      for (int n = 1; n < 70; n++) if (ui::decode(n, 0).key == ui::Key::Char && ui::decode(n, 0).ch == ch) return n;
      return 0;
    };
    assert(type(find('a'), ui::ALT) == "ä" && type(find('a'), ui::ALT | ui::SHIFT) == "Ä");
    assert(type(find('o'), ui::ALT) == "ö" && type(find('o'), ui::ALT | ui::SHIFT) == "Ö");
    assert(type(find('u'), ui::ALT) == "ü" && type(find('u'), ui::ALT | ui::SHIFT) == "Ü");
    assert(type(find('s'), ui::ALT) == "ß");
    if (l != Layout::US) assert(type(find('e'), ui::ALT) == "€");

    // shortcuts follow the letter, also where y and z are swapped
    Strokes z = resolve(find('z'), ui::CTRL, l);
    assert(z.n == 1 && z.s[0].mods == CTRL && z.s[0].usage == (l == Layout::US ? 0x1D : 0x1C));
    assert(resolve(find('c'), ui::OPT, l).s[0].mods == GUI);

    // special keys: Fn + ; is up, with Shift to select text; Fn + other keys send nothing
    Strokes up = resolve(find(';'), ui::FN | ui::SHIFT, l);
    assert(up.n == 1 && up.s[0].mods == SHIFT && up.s[0].usage == 0x52);
    assert(resolve(find('l'), ui::FN, l).n == 0);

    // overlapping keys: the first is released when the second goes down; its own release changes nothing
    sent.clear();
    t.press(find('7'), 0, l, send);
    t.press(find('/'), 0, l, send);  // the same key as 7 on German layouts
    t.release(find('7'), send);
    t.release(find('/'), send);
    assert(sent.size() == 4 && decode_strokes(sent, l) == "7/");
  }
  std::puts("hid_keys: all tests passed");
}
