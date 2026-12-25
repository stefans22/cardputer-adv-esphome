// Host test for keyboard layout and state machine: g++ -std=c++17 -I esphome/cardputer/include
#include <cassert>
#include <cstdio>
#include "ui_state.h"
#include "rtc_store.h"

using namespace ui;
static uint8_t k(int row, int col) { return row * 10 + col + 1; }  // ESPHome numbering

int main() {
  // Layout: samples from the matrix table
  assert(decode(k(0, 5), 0).ch == 'q');
  assert(decode(k(0, 5), SHIFT).ch == 'Q');
  assert(decode(k(5, 0), 0).ch == '0');
  assert(decode(k(6, 7), 0).ch == ' ');
  assert(decode(k(6, 6), 0).key == Key::Enter);
  assert(decode(k(6, 4), 0).key == Key::Backspace);
  assert(decode(k(0, 1), 0).key == Key::Tab);
  assert(decode(k(0, 2), 0).key == Key::Modifier);  // Fn
  assert(decode(k(1, 3), 0).key == Key::Modifier);  // Alt
  assert(decode(k(7, 0), 0).key == Key::None);      // outside the matrix
  assert(decode(0, 0).key == Key::None);

  // Fn + ; is arrow up, ; alone a character
  assert(decode(k(5, 6), FN).key == Key::Up);
  assert(decode(k(5, 6), 0).ch == ';');
  assert(decode(k(5, 6), FN | SHIFT).key == Key::Up);  // Fn before Shift
  assert(decode(k(0, 0), FN).key == Key::Escape);

  // every one of the 56 positions yields something
  for (int r = 0; r < 7; r++)
    for (int c = 0; c < 8; c++) assert(decode(k(r, c), 0).key != Key::None);

  // State machine
  State s;
  assert(s.mode == Mode::NAV && s.view == View::Favorites);
  s.set_favorites({"light.a;A;;on;80 %;80", "light.b;B"});
  s.handle(decode(k(5, 7), 0));  // '.' = down in NAV
  assert(s.cursor == 1);
  s.handle(decode(k(5, 6), 0));  // ';' = up
  s.handle(decode(k(5, 6), 0));
  assert(s.cursor == 0);         // not below 0
  // Tab cycles: Favorites -> Search -> Assist -> Music -> Favorites, even with text in the field
  s.handle(decode(k(0, 1), 0));
  assert(s.view == View::Search && s.mode == Mode::ABC && s.input.empty());
  s.handle(decode(k(1, 2), 0));  // 'a'
  s.handle(decode(k(0, 1), 0));
  assert(s.view == View::Assist && s.mode == Mode::ABC && s.input.empty());
  s.handle(decode(k(0, 1), 0));
  assert(s.view == View::Music && s.mode == Mode::NAV);
  s.handle(decode(k(0, 1), 0));
  assert(s.view == View::Favorites && s.mode == Mode::NAV);
  s.handle(decode(k(1, 2), 0));  // 'a' opens the search
  assert(s.mode == Mode::ABC && s.view == View::Search && s.input == "a");
  s.handle(decode(k(5, 6), 0));  // ';' is a character now
  assert(s.input == "a;");
  s.handle(decode(k(6, 4), 0));  // Backspace
  assert(s.input == "a");
  // Text cursor: "ab", Fn+Left, insert 'x' -> "axb"
  s.handle(decode(k(3, 7), 0));     // 'b'
  s.handle(decode(k(5, 0), 0));     // '0'
  assert(s.input == "ab0" && s.caret == 3);
  s.handle(decode(k(5, 3), FN));    // Fn + , = Left
  s.handle(decode(k(5, 3), FN));
  assert(s.caret == 1);
  s.handle(decode(k(2, 3), 0));     // 'x'
  assert(s.input == "axb0" && s.caret == 2);
  s.handle(decode(k(6, 4), FN));    // Fn + Backspace = Del (deletes after the cursor)
  assert(s.input == "ax0");
  s.handle(decode(k(6, 4), 0));     // Backspace deletes before the cursor
  assert(s.input == "a0" && s.caret == 1);
  s.handle(decode(k(6, 3), FN));    // Fn + / = Right
  s.handle(decode(k(6, 3), FN));    // the cursor stops at the end
  assert(s.caret == 2);
  s.handle(decode(k(0, 0), FN));  // Fn + ` = Esc
  assert(s.mode == Mode::NAV && s.input.empty() && s.caret == 0);
  // Backspace on an empty field goes back to favorites
  s.handle(decode(k(1, 2), 0));  // 'a'
  s.handle(decode(k(6, 4), 0));  // field empty, stays in the search
  assert(s.mode == Mode::ABC && s.input.empty());
  s.handle(decode(k(6, 4), 0));
  assert(s.mode == Mode::NAV && s.view == View::Favorites);

  // ---------- Favorites and music ----------
  assert(split("a;b;;c").size() == 4 && split("a;b;;c")[2].empty());
  Favorite f = parse_favorite("light.wz;Wohnzimmer;mdi:ceiling-light;on;80 %;80");
  assert(f.entity == "light.wz" && f.name == "Wohnzimmer" && f.text == "80 %" && f.level == 80);
  assert(parse_favorite("lock.tuer").name == "lock.tuer");
  assert(parse_favorite("media_player.tv;TV;;on;an;").level == -1);  // infrared TV: volume unknown
  assert(icon_for(f) == utf8(0xF0769));
  assert(icon_for(parse_favorite("lock.tuer;Tür;;unlocked")) == utf8(0xF033F));  // domain default
  assert(icon_for(parse_favorite("vacuum.x;X;mdi:unbekannt")) == utf8(0xF04CE));  // star
  assert(utf8(0xF0335) == "\xf3\xb0\x8c\xb5");
  assert(is_active("on") && is_active("playing") && !is_active("off") && !is_active("unavailable"));

  State t;
  Command c;
  // the YAML fallback only applies until HA sends a list
  t.set_favorites({"light.x;X"}, false);
  assert(t.favorites.size() == 1 && !t.favorites_from_ha);
  t.set_favorites({"light.a;A", "light.b;B", "light.c;C", "light.d;D", "light.e;E", "light.f;F", "light.g;G",
                   "light.h;H", "light.i;I", "light.j;J"});
  assert(t.favorites.size() == 9 && t.favorites_from_ha);  // at most 9
  t.set_favorites({"light.x;X"}, false);
  assert(t.favorites.size() == 9);

  // a digit toggles directly
  t.handle(decode(k(1, 0), 0));  // '2'
  assert(t.take_command(c) && c.command == "toggle" && c.entity == "light.b" && t.cursor == 1);
  assert(!t.take_command(c));    // collected only once
  // dimming the selected favorite: ',' = -1, '/' = +1
  t.handle(decode(k(6, 3), 0));
  assert(t.take_command(c) && c.command == "step" && c.entity == "light.b" && c.value == 1);
  t.handle(decode(k(5, 3), 0));
  assert(t.take_command(c) && c.value == -1);
  // cursor crosses the page, not past the list
  for (int i = 0; i < 20; i++) t.handle(decode(k(5, 7), 0));
  assert(t.cursor == 8);
  // Enter opens the control view, Enter there toggles, Esc goes back
  t.handle(decode(k(6, 6), 0));
  assert(t.view == View::Control);
  t.handle(decode(k(6, 6), 0));
  assert(t.take_command(c) && c.command == "toggle" && c.entity == "light.i");
  // In the control view: digits set the value, arrows fine-tune
  t.handle(decode(k(2, 0), 0));  // '4'
  assert(t.take_command(c) && c.command == "set" && c.entity == "light.i" && c.value == 0.4f);
  assert(t.view == View::Control && t.cursor == 8);  // no change of favorite
  t.handle(decode(k(5, 0), 0));  // '0' = 100 %
  assert(t.take_command(c) && c.command == "set" && c.value == 1.0f);
  t.handle(decode(k(6, 3), 0));  // '/'
  assert(t.take_command(c) && c.command == "nudge" && c.value == 1);
  t.handle(decode(k(0, 0), FN));
  assert(t.view == View::Favorites && t.cursor == 8);  // selection kept
  // list gets shorter: cursor follows
  t.set_favorites({"light.a;A", "light.b;B"});
  assert(t.cursor == 1);

  // Music
  t.set_players({"media_player.kueche;Küche", "media_player.bad;Bad", "media_player.buero;Büro"});
  assert(t.active_player() == "media_player.kueche" && t.player_changed);
  t.player_changed = false;
  t.open_tab(View::Music);
  assert(t.view == View::Music);
  t.handle(decode(k(6, 7), 0));  // Space
  assert(t.take_command(c) && c.command == "play_pause" && c.entity == "media_player.kueche");
  assert(!t.handle(decode(k(1, 0), 0)) && !t.take_command(c));  // '2' must not switch a favorite nobody sees
  t.handle(decode(k(6, 3), 0));  // '/' = next track, not dimming
  assert(t.take_command(c) && c.command == "next");
  t.handle(decode(k(5, 6), 0));  // ';' = louder
  assert(t.take_command(c) && c.command == "step" && c.value == 1 && c.entity == "media_player.kueche");
  t.handle(decode(k(5, 5), 0));  // '[' = previous player, wrapping
  assert(t.active_player() == "media_player.buero" && t.player_changed);
  t.handle(decode(k(6, 1), 0));  // ']'
  assert(t.active_player() == "media_player.kueche");
  // a reply for another player is dropped
  NowPlaying n;
  n.title = "Alt";
  assert(!t.set_now_playing("media_player.bad", n));
  n.title = "Neu";
  n.state = "playing";
  n.position = 10;
  n.duration = 12;
  n.at_ms = 1000;
  assert(t.set_now_playing("media_player.kueche", n) && t.np.title == "Neu");
  assert(t.position_now(2000) == 11 && t.position_now(99000) == 12);  // advances, stops at duration
  // player picker: Enter opens, down, Enter selects
  t.handle(decode(k(6, 6), 0));
  assert(t.player_list);
  t.handle(decode(k(5, 7), 0));
  t.handle(decode(k(6, 6), 0));
  assert(!t.player_list && t.active_player() == "media_player.bad" && t.np.title.empty());
  // player list changes: the active one stays active
  t.player_changed = false;
  t.set_players({"media_player.bad;Bad", "media_player.neu;Neu"});
  assert(t.active_player() == "media_player.bad" && t.player == 0 && !t.player_changed);
  // Esc back to favorites
  t.handle(decode(k(0, 0), FN));
  assert(t.view == View::Favorites);

  // ---------- Assist: voice and text ----------
  State v;
  v.handle(decode(k(1, 2), 0));  // 'a' -> search
  v.ptt_start();
  assert(v.view == View::Assist && v.mode == Mode::ABC && v.voice == Voice::Listening);
  v.ptt_stop();
  assert(v.voice == Voice::Thinking);
  v.voice = Voice::Error;
  v.ptt_stop();
  assert(v.voice == Voice::Error);  // stop only changes listening
  // typed question: Enter sends, entry in the history, field empty
  v.handle(decode(k(1, 1), 0));  // 'w'
  v.handle(decode(k(2, 7), 0));  // 'c'
  v.handle(decode(k(6, 6), 0));  // Enter
  assert(v.has_question && v.question == "wc" && v.input.empty() && v.voice == Voice::Thinking);
  assert(v.chat.size() == 1 && v.chat[0].user && v.chat[0].text == "wc");
  v.has_question = false;
  v.handle(decode(k(6, 6), 0));  // Enter on an empty field: nothing
  assert(!v.has_question);
  // scroll the history with Fn + Shift + ; / .
  v.mods = SHIFT;
  v.handle(decode(k(5, 6), FN | SHIFT));
  assert(v.chat_scroll == 1);
  v.handle(decode(k(5, 7), FN | SHIFT));
  v.handle(decode(k(5, 7), FN | SHIFT));
  assert(v.chat_scroll == 0);
  v.mods = 0;
  // input history with Fn + ; / .: "wc", then "ab"; unfinished input "x" is kept
  v.handle(decode(k(1, 2), 0));  // 'a'
  v.handle(decode(k(3, 7), 0));  // 'b'
  v.handle(decode(k(6, 6), 0));  // Enter
  v.has_question = false;
  v.handle(decode(k(2, 3), 0));  // 'x'
  v.handle(decode(k(5, 6), FN));  // up: last question
  assert(v.input == "ab" && v.caret == 2);
  v.handle(decode(k(5, 6), FN));
  assert(v.input == "wc");
  assert(!v.handle(decode(k(5, 6), FN)) && v.input == "wc");  // nothing older
  v.handle(decode(k(5, 7), FN));
  v.handle(decode(k(5, 7), FN));
  assert(v.input == "x" && v.history_pos == -1);              // back to the unfinished input
  v.handle(decode(k(5, 3), FN));                               // Fn + , : cursor left
  assert(v.caret == 0);
  for (int i = 0; i < 15; i++) { v.input = "q" + std::to_string(i); v.caret = v.input.size(); v.handle(decode(k(6, 6), 0)); }
  assert(v.history.size() == State::MAX_HISTORY && v.history.back() == "q14");
  v.has_question = false;
  for (int i = 0; i < 12; i++) v.add_chat(i % 2, "x");
  assert(v.chat.size() == State::MAX_CHAT);
  // emergency stop: Ctrl + Space, also in abc mode (no space in the field)
  v.voice = Voice::Replying;
  v.mods = CTRL;
  v.handle(decode(k(6, 7), CTRL));
  v.mods = 0;
  assert(v.stop_audio && v.voice == Voice::Idle && v.input.empty());
  // Backspace on an empty field: back to favorites
  v.handle(decode(k(6, 4), 0));
  assert(v.view == View::Favorites && v.mode == Mode::NAV);
  // emergency stop in NAV too, without toggling a favorite
  v.stop_audio = false;
  v.mods = CTRL;
  v.handle(decode(k(6, 7), CTRL));
  assert(v.stop_audio && !v.has_command);

  // ---------- Search ----------
  assert(lower("Küche ÄÖÜ AbC") == "küche äöü abc");
  State w;
  w.set_entities({"light.wohnzimmer;Wohnzimmer Licht;light", "light.kueche;Küche Decke;light",
                  "switch.kaffee;Kaffeemaschine;switch", "cover.wohnzimmer;Rollo Wohnzimmer;cover",
                  "sensor.x;;sensor", ""});
  assert(w.entities.size() == 5 && w.entities[4].name == "sensor.x");
  w.handle(decode(k(1, 1), 0));  // 'w' from favorites opens the search
  assert(w.view == View::Search && w.hits.size() == 2);
  assert(w.entities[w.hits[0]].entity == "light.wohnzimmer");  // prefix before word start
  assert(w.entities[w.hits[1]].entity == "cover.wohnzimmer");
  assert(w.suggestion == "ohnzimmer Licht");
  w.handle(decode(k(6, 3), FN));  // Fn + / at the end: accept the suggestion
  assert(w.input == "Wohnzimmer Licht" && w.caret == w.input.size() && w.suggestion.empty() && w.hits.size() == 1);
  // substring and umlauts
  w.input = "KÜ";
  w.caret = 2;
  w.update_search();
  assert(w.hits.size() == 1 && w.entities[w.hits[0]].entity == "light.kueche");
  w.input = "maschine";
  w.caret = 8;
  w.update_search();
  assert(w.hits.size() == 1 && w.suggestion.empty());  // substring: no suggestion
  w.input = "zimmer";
  w.caret = 6;
  w.update_search();
  assert(w.hits.size() == 2);
  w.input = "kaf";
  w.caret = 3;
  w.update_search();
  assert(w.hits.size() == 1);  // name, not counted twice via the entity_id
  w.input = "switch";
  w.caret = 6;
  w.update_search();
  assert(w.hits.size() == 1 && w.entities[w.hits[0]].entity == "switch.kaffee");  // via the entity_id
  w.input = "zimmer";
  w.caret = 6;
  w.update_search();
  w.handle(decode(k(5, 7), FN));  // Fn + . : next match
  assert(w.hit_cursor == 1);
  w.handle(decode(k(6, 6), 0));   // Enter opens the control view
  assert(w.view == View::Control && w.detail_active && w.active_entity_changed);
  assert(w.active_entity() == w.entities[w.hits[1]].entity);
  std::string opened = w.active_entity();
  w.active_entity_changed = false;
  assert(!w.set_detail("light.anders;X;;on;an;0"));
  assert(w.set_detail(opened + ";Rollo Wohnzimmer;;open;40 %;40") && w.detail.level == 40);
  w.handle(decode(k(1, 0), 0));   // '2' sets 20 % on the opened entity
  assert(w.take_command(c) && c.command == "set" && c.entity == opened && c.value == 0.2f);
  w.handle(decode(k(0, 0), FN));  // Esc: back to the search, input kept
  assert(w.view == View::Search && w.mode == Mode::ABC && w.input == "zimmer" && !w.detail_active);
  assert(w.active_entity_changed && w.active_entity().empty());
  // several words, each must match (like HA): "woh li" finds "Wohnzimmer Licht" only
  w.input = "woh li";
  w.caret = 6;
  w.update_search();
  assert(w.hits.size() == 1 && w.entities[w.hits[0]].entity == "light.wohnzimmer" && w.suggestion.empty());
  w.input = "zimmer  rollo ";  // order and extra spaces don't matter
  w.caret = w.input.size();
  w.update_search();
  assert(w.hits.size() == 1 && w.entities[w.hits[0]].entity == "cover.wohnzimmer");
  w.input = "woh xyz";
  w.caret = 7;
  w.update_search();
  assert(w.hits.empty());
  w.input = "Wohnzimmer L";  // whole input is a name prefix: suggestion still works
  w.caret = 12;
  w.update_search();
  assert(w.suggestion == "icht");
  w.input = "zimmer";
  w.caret = 6;
  w.update_search();

  // Fn + Enter: search text as a question to Assist
  w.handle(decode(k(6, 6), FN));
  assert(w.view == View::Assist && w.has_question && w.question == "zimmer" && w.input.empty());

  // snapshot for deep sleep: round trip with and without the search list
  {
    State a;
    a.set_favorites({"light.wz;Wohnzimmer;ceiling-light;on;80 %;80", "climate.bad;Bad;;heat;20,8 °C;21.5", "media_player.tv;TV;;on;an;"});
    a.set_players({"media_player.k;Küche", "media_player.b;Bad"});
    a.set_entities({"light.wz;Wohnzimmer;light", "switch.k;Kaffee;switch"});
    State b;
    b.restore(a.snapshot(true));
    assert(b.favorites.size() == 3 && b.favorites[2].level == -1 && b.favorites[1].level == 21.5f && b.favorites[1].text == "20,8 °C");
    assert(b.favorites[0].icon == "ceiling-light" && !b.favorites_from_ha);  // HA still has to confirm
    assert(b.players.size() == 2 && b.active_player() == "media_player.k");
    assert(b.entities.size() == 2 && b.entities[1].domain == "switch");
    State c;
    c.restore(a.snapshot(false));
    assert(c.favorites.size() == 3 && c.entities.empty());
    State d;
    d.restore("");  // empty or broken snapshot: nothing restored, no crash
    assert(d.favorites.empty() && d.players.empty());
    assert(a.snapshot(true).size() > a.snapshot(false).size());

    // RTC block: round trip, corruption and size limit
    std::string out;
    rtc_store::block.magic = 0;
    assert(!rtc_store::load(out));
    assert(rtc_store::save(a.snapshot(true)) && rtc_store::load(out) && out == a.snapshot(true));
    rtc_store::block.data[0] ^= 1;  // flipped bit, as after power-on
    assert(!rtc_store::load(out));
    assert(!rtc_store::save(std::string(rtc_store::CAPACITY + 1, 'x')));
  }

  // low battery: three readings below the threshold, not while charging, not on bad readings
  {
    LowBattery lb{3.3f};
    assert(!lb.update(3.25f) && !lb.update(3.24f) && lb.update(3.23f));
    LowBattery dip{3.3f};
    assert(!dip.update(3.25f) && !dip.update(3.6f) && !dip.update(3.25f) && !dip.update(3.24f));  // short dip only
    LowBattery charging{3.3f};
    assert(!charging.update(3.1f) && !charging.update(3.15f) && !charging.update(3.2f) && !charging.update(3.25f));
    LowBattery bad{3.3f};
    assert(!bad.update(0.0f) && !bad.update(0.1f) && !bad.update(0.0f) && !bad.update(9.9f));
  }

  // charging guessed from voltage jumps (confirmed by the next reading), slow drift, and across deep sleep
  {
    ChargeDetector c;
    uint32_t t = 0;
    auto feed = [&](float v, bool quiet = true) { c.update(v, t += 5000, quiet); return c.charging; };
    assert(!feed(3.80f) && !feed(3.80f));
    assert(!feed(3.86f) && feed(3.86f));      // plugged in: jump, confirmed
    assert(feed(3.87f) && !feed(3.80f) && !feed(3.79f));  // unplugged: the sag ends it at once  // unplugged
    assert(!feed(3.84f) && !feed(3.80f));     // noise spike, not confirmed
    assert(!feed(3.90f, false) && !feed(3.83f));  // sound changes the load: ignored, then a fresh start
    for (int i = 0; i < 61; i++) feed(3.83f + i * 0.0004f);  // slow rise of 24 mV in 5 min
    assert(c.charging);
    for (int i = 0; i < 61; i++) feed(3.85f - i * 0.0004f);  // slow fall
    assert(!c.charging);
    assert(!feed(0.0f) && !feed(9.9f));       // bad readings ignored
    c.charging = true;                        // wrong guess on battery: ends after a 30 mV sag
    c.peak = 3.83f;
    for (int i = 0; i < 20; i++) feed(3.83f - i * 0.0015f);
    assert(c.charging);
    for (int i = 20; i < 30; i++) feed(3.83f - i * 0.0015f);
    assert(!c.charging);
    ChargeDetector w;
    w.restore(3.70f, false);  // charged during deep sleep
    t = 20000;
    w.update(3.90f, t, true);
    w.update(3.90f, t + 5000, true);
    assert(w.charging);
    w.restore(4.10f, true);   // unplugged during deep sleep
    w.update(4.02f, t, true);
    w.update(4.02f, t + 5000, true);
    assert(!w.charging);
  }

  // Ctrl + Esc key requests deep sleep, without leaving the view
  State z;
  z.mods = CTRL;
  z.handle(decode(k(0, 0), CTRL));
  assert(z.sleep_requested && z.view == View::Favorites);
  z.sleep_requested = false;
  z.mods = CTRL | FN;
  z.handle(decode(k(0, 0), CTRL | FN));
  assert(z.sleep_requested);

  // text field on a TV
  {
    auto type = [](State &s, const char *t) { for (; *t; t++) s.handle({Key::Char, *t}); };
    State t;
    t.set_favorites({"light.a;A", "light.b;B"});
    t.set_text_field("binary_sensor.tv", "TV");
    assert(t.view == View::Text && t.mode == Mode::ABC);
    type(t, "ab1");
    assert(t.input == "ab1" && t.text_unsent && !t.has_command && !t.has_text);
    t.handle({Key::Enter});
    assert(t.has_text && t.text_status == State::TextStatus::Sending && t.input == "ab1");
    assert(t.take_text() == "ab1" && t.take_text().empty());
    t.set_text_result("");
    assert(t.text_status == State::TextStatus::Sent && !t.text_unsent);
    t.set_text_field("", "");  // closed after sending: back to the favorites, text forgotten
    assert(t.view == View::Favorites && t.input.empty());

    t.set_text_field("binary_sensor.tv", "TV");
    type(t, "12");
    t.set_text_field("", "");  // closed while typing: the next digits must not toggle favorites
    type(t, "1");
    assert(t.view == View::Text && t.input == "121" && !t.has_command);
    t.has_text = false;
    assert(!t.handle({Key::Enter}) && !t.has_text);
    t.handle({Key::Escape});
    assert(t.view == View::Favorites);

    t.set_text_field("binary_sensor.tv", "TV");
    type(t, "x");
    t.handle({Key::Enter});
    t.set_text_result("no");
    assert(t.text_status == State::TextStatus::Failed && t.text_unsent);
    t.handle({Key::Tab});
    assert(t.view == View::Favorites && t.input.empty());
    t.set_text_field("binary_sensor.tv", "TV");  // sent again after a reconnect: does not open once more
    assert(t.view == View::Favorites);

    // never interrupts typing, talking or the control view; reachable with Tab
    State u;
    u.open_tab(View::Search);
    type(u, "li");
    u.set_text_field("binary_sensor.tv", "TV");
    assert(u.view == View::Search && u.input == "li");
    u.handle({Key::Tab});
    u.handle({Key::Tab});
    u.handle({Key::Tab});
    assert(u.view == View::Text);
    State v;
    v.set_favorites({"light.a;A"});
    v.handle({Key::Enter});
    v.set_text_field("binary_sensor.tv", "TV");
    assert(v.view == View::Control);
    State w;
    w.ptt_start();
    w.set_text_field("binary_sensor.tv", "TV");
    assert(w.view == View::Assist);
    for (int i = 0; i < 4; i++) w.handle({Key::Tab});
    assert(w.view == View::Search);
  }

  // Ctrl + B requests the Bluetooth keyboard and types nothing
  State b;
  b.open_tab(View::Search);
  b.mods = CTRL;
  b.handle(Input{Key::Char, 'b'});
  assert(b.keyboard_requested && b.input.empty() && b.view == View::Search);
  // pairing code: six digits, then Enter
  for (char c : std::string("04x1378")) assert(!b.code_key({Key::Char, c}));
  assert(b.keyboard_code == "041378");
  assert(!b.code_key({Key::Char, '9'}) && b.keyboard_code.size() == 6);
  assert(b.code_key({Key::Enter}));
  b.code_key({Key::Backspace});
  assert(b.keyboard_code == "04137" && !b.code_key({Key::Enter}));

  // language switch
  assert(std::string(tr("Error", "Fehler")) == "Error");
  assert(domain_label("cover") == "Cover" && domain_label("weather") == "weather");
  set_language("de");
  assert(std::string(tr("Error", "Fehler")) == "Fehler");
  assert(domain_label("cover") == "Rollladen" && domain_label("fan") == "Lüfter");
  set_language("en");

  std::puts("ui_state: all tests passed");
}
