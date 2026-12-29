// Host test for keyboard layout and state machine: g++ -std=c++17 -I esphome/cardputer/include
#include <cassert>
#include <cstdio>
#include "ui_motion.h"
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
  assert(s.layer() == Layer::Fn && s.view == View::Favorites);
  s.set_favorites({"light.a;A;;on;80 %;80", "light.b;B", "light.c;C", "light.d;D"});
  s.handle(decode(k(5, 7), 0));  // '.' = down, Fn is on top
  assert(s.cursor == 1);
  s.handle(decode(k(5, 6), 0));  // ';' = up
  s.handle(decode(k(5, 6), 0));
  assert(s.cursor == 0);         // not below 0
  // Tab cycles: Favorites -> Search -> Assist -> Music -> Keyboard -> Favorites, with Shift backwards
  for (View v : {View::Search, View::Assist, View::Music, View::Keyboard, View::Favorites}) {
    s.handle(decode(k(0, 1), 0));
    assert(s.view == v && s.layer() == (v == View::Assist ? Layer::Abc : Layer::Fn));
  }
  for (View v : {View::Keyboard, View::Music, View::Assist, View::Search, View::Favorites}) {
    s.handle(decode(k(0, 1), SHIFT));
    assert(s.view == v);
  }
  s.handle(decode(k(1, 2), 0));  // 'a' opens the search
  assert(s.view == View::Search && s.input == "a");
  s.handle(decode(k(5, 6), 0));  // ';' is an arrow there as well
  assert(s.input == "a");
  s.handle(decode(k(5, 6), SHIFT));  // the shifted character is not
  assert(s.input == "a:");
  s.handle(decode(k(6, 4), 0));  // Backspace
  assert(s.input == "a");
  // Text cursor: "ab", Left, insert 'x' -> "axb"
  s.handle(decode(k(3, 7), 0));     // 'b'
  s.handle(decode(k(5, 0), 0));     // '0'
  assert(s.input == "ab0" && s.caret == 3);
  s.handle(decode(k(5, 3), 0));     // , = Left
  s.handle(decode(k(5, 3), FN));    // Fn changes nothing
  assert(s.caret == 1);
  s.handle(decode(k(2, 3), 0));     // 'x'
  assert(s.input == "axb0" && s.caret == 2);
  s.handle(decode(k(6, 4), FN));    // Fn + Backspace = Del (deletes after the cursor)
  assert(s.input == "ax0");
  s.handle(decode(k(6, 4), 0));     // Backspace deletes before the cursor, although Fn is on top
  assert(s.input == "a0" && s.caret == 1);
  s.handle(decode(k(6, 3), 0));     // / = Right
  s.handle(decode(k(6, 3), 0));     // the cursor stops at the end
  assert(s.caret == 2);
  s.handle(decode(k(0, 0), 0));  // ` = Esc
  assert(s.view == View::Favorites && s.input.empty() && s.caret == 0);
  // Backspace on an empty field does nothing
  s.handle(decode(k(1, 2), 0));  // 'a'
  s.handle(decode(k(6, 4), 0));
  assert(!s.handle(decode(k(6, 4), 0)) && s.view == View::Search && s.input.empty());

  // ---------- Modifiers: held, or tapped for the next key ----------
  {
    State m;
    m.open_tab(View::Assist);
    auto press = [&](uint8_t key, uint32_t now) { m.now_ms = now; return m.handle(decode(key, m.take_mods(key))); };
    const uint8_t a = k(1, 2), up = k(5, 6), shift = k(0, 6), fn = k(0, 2);
    auto tap = [&](Mod mod, uint8_t key, uint32_t now) {
      m.set_mod(mod, true, now);
      press(key, now);  // a modifier arrives as a key, too
      m.set_mod(mod, false, now + 100);
    };
    assert(m.layer() == Layer::Abc);
    tap(SHIFT, shift, 1000);
    assert(m.layer() == Layer::Shift);
    press(a, 1500);
    press(a, 1600);
    assert(m.input == "Aa" && m.layer() == Layer::Abc);   // only the next key
    m.set_mod(SHIFT, true, 2000);                         // held: for all keys, nothing left afterwards
    press(a, 2100);
    press(a, 2150);
    assert(!m.set_mod(SHIFT, true, 2160) && m.layer() == Layer::Shift);
    m.tapping = 0;
    assert(m.set_mod(SHIFT, false, 2200) && m.layer() == Layer::Abc && m.input == "AaAA");
    tap(SHIFT, shift, 3000);                              // second tap ends it
    tap(SHIFT, shift, 3300);
    assert(m.layer() == Layer::Abc);
    tap(FN, fn, 4000);                                    // forgotten after a while
    assert(!m.expire_mods(5000) && m.layer() == Layer::Fn);
    assert(m.expire_mods(9200) && m.layer() == Layer::Abc);
    m.set_mod(FN, true, 10000);                           // held for long without another key: nothing
    m.set_mod(FN, false, 11000);
    assert(m.layer() == Layer::Abc);
    tap(CTRL, k(0, 3), 12000);                            // Ctrl means nothing here ...
    assert(m.layer() == Layer::Abc && !m.latched);
    assert(!m.handle(decode(a, CTRL)) && m.input == "AaAA");
    m.keyboard = Keyboard::Connected;                     // ... but on a Bluetooth device
    tap(CTRL, k(0, 3), 13000);
    assert(m.layer() == Layer::Ctrl && m.take_mods(a) == CTRL && m.layer() == Layer::Abc);
    m.keyboard = Keyboard::Off;
    m.home();
    tap(FN, fn, 14000);                                   // Fn is on top already: Backspace must stay Backspace
    assert(!m.latched && m.layer() == Layer::Fn);
    // Ctrl + Space was the emergency stop once and must not switch the selected favorite now
    m.set_favorites({"light.a;A"});
    assert(!m.handle(decode(k(6, 7), CTRL)) && !m.has_command);
    (void) up;
  }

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
  assert(t.favorites.size() == 5 && t.favorites_from_ha && !t.tiles());  // at most 5
  t.set_favorites({"light.x;X"}, false);
  assert(t.favorites.size() == 5);

  // Space switches the selection; a digit opens, and pressing it twice changes nothing
  t.now_ms = 10000;
  t.handle(decode(k(1, 0), 0));  // '2'
  assert(!t.take_command(c) && t.view == View::Control && t.detail.entity == "light.b" && t.cursor == 1);
  assert(t.active_entity() == "light.b" && t.active_entity_changed);
  t.now_ms = 10300;
  t.handle(decode(k(1, 0), 0));
  assert(!t.take_command(c));
  t.handle(decode(k(6, 7), 0));  // Space works at once
  assert(t.take_command(c) && c.command == "toggle" && c.entity == "light.b");
  t.handle(decode(k(0, 0), 0));  // Esc without Fn
  assert(t.view == View::Favorites && t.cursor == 1 && t.active_entity().empty());
  t.handle(decode(k(6, 7), 0));
  assert(t.take_command(c) && c.command == "toggle" && c.entity == "light.b");
  assert(!t.take_command(c));    // collected only once
  // dimming the selected favorite: ',' = -1, '/' = +1
  t.handle(decode(k(6, 3), 0));
  assert(t.take_command(c) && c.command == "step" && c.entity == "light.b" && c.value == 1);
  t.handle(decode(k(5, 3), 0));
  assert(t.take_command(c) && c.value == -1);
  // the cursor stops at the end of the list
  for (int i = 0; i < 20; i++) t.handle(decode(k(5, 7), 0));
  assert(t.cursor == 4);
  // Enter opens the control view and never switches anything
  t.handle(decode(k(6, 6), 0));
  assert(t.view == View::Control);
  assert(!t.handle(decode(k(6, 6), 0)) && !t.take_command(c));
  t.now_ms += 1000;
  // In the control view: digits set the value, arrows fine-tune
  t.handle(decode(k(2, 0), 0));  // '4'
  assert(t.take_command(c) && c.command == "set" && c.entity == "light.e" && c.value == 0.4f);
  assert(t.view == View::Control && t.cursor == 4);  // no change of favorite
  t.handle(decode(k(5, 0), 0));  // '0' = 100 %
  assert(t.take_command(c) && c.command == "set" && c.value == 1.0f);
  t.handle(decode(k(6, 3), 0));  // '/'
  assert(t.take_command(c) && c.command == "nudge" && c.value == 1);
  t.handle(decode(k(0, 0), FN));
  assert(t.view == View::Favorites && t.cursor == 4);  // selection kept
  // list gets shorter: cursor follows
  t.set_favorites({"light.a;A", "light.b;B"});
  assert(t.cursor == 1);
  // up to three as icons side by side: left/right selects, up/down changes the value
  assert(t.tiles());
  t.handle(decode(k(5, 3), 0));  // ','
  assert(t.cursor == 0 && !t.take_command(c));
  t.handle(decode(k(6, 3), 0));  // '/'
  assert(t.cursor == 1 && !t.take_command(c));
  t.handle(decode(k(5, 6), 0));  // ';' = up
  assert(t.take_command(c) && c.command == "step" && c.entity == "light.b" && c.value == 1 && t.cursor == 1);
  t.handle(decode(k(5, 7), 0));  // '.' = down
  assert(t.take_command(c) && c.value == -1 && t.cursor == 1);
  t.set_favorites({"light.a;A", "light.b;B", "light.c;C"});
  assert(t.tiles());
  t.set_favorites({"light.a;A", "light.b;B", "light.c;C", "light.d;D"});
  assert(!t.tiles());

  // Music
  t.set_players({"media_player.kueche;Küche", "media_player.bad;Bad", "media_player.buero;Büro"});
  assert(t.active_player() == "media_player.kueche" && t.player_changed);
  t.player_changed = false;
  t.open_tab(View::Music);
  assert(t.view == View::Music);
  t.handle(decode(k(6, 7), 0));  // Space
  assert(t.take_command(c) && c.command == "play_pause" && c.entity == "media_player.kueche");
  t.handle(decode(k(1, 0), 0));  // '2' = volume of the player, never a favorite nobody sees
  assert(t.take_command(c) && c.command == "set" && c.value == 0.2f && c.entity == "media_player.kueche");
  t.handle(decode(k(6, 1), 0));  // ']' = next track
  assert(t.take_command(c) && c.command == "next");
  t.handle(decode(k(6, 3), 0));  // '/' = louder
  assert(t.take_command(c) && c.command == "step" && c.value == 1 && c.entity == "media_player.kueche");
  t.handle(decode(k(5, 6), 0));  // ';' = previous player, wrapping
  assert(t.active_player() == "media_player.buero" && t.player_changed);
  t.handle(decode(k(5, 7), 0));  // '.'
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
  assert(v.view == View::Search && v.voice == Voice::Listening && v.layer() == Layer::Opt);  // maybe only tapped
  assert(!v.handle(decode(k(1, 2), 0)) && v.input == "a");  // no typing while talking
  v.ptt_show();
  v.talking = false;
  assert(v.view == View::Assist && v.layer() == Layer::Abc);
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
  v.handle(decode(k(5, 6), FN | SHIFT));
  assert(v.chat_scroll == 1);
  v.handle(decode(k(5, 7), FN | SHIFT));
  v.handle(decode(k(5, 7), FN | SHIFT));
  assert(v.chat_scroll == 0);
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
  // unfinished text survives G0 and Tab, only Esc discards it
  v.input = "half";
  v.home();
  assert(v.view == View::Favorites && v.input.empty());
  v.open_tab(View::Assist);
  assert(v.input == "half" && v.caret == 4);
  v.handle(decode(k(0, 0), FN));
  assert(v.view == View::Favorites);
  v.open_tab(View::Assist);
  assert(v.input.empty());

  // ---------- Search ----------
  assert(lower("Küche ÄÖÜ AbC") == "küche äöü abc");
  State w;
  auto type = [&](uint8_t key, uint8_t mods = 0) { return w.handle(decode(key, mods)); };
  type(k(1, 1));  // 'w' from favorites opens the search and asks HA
  assert(w.view == View::Search && w.search == State::Search::Waiting && w.search_requested && w.hits.empty());
  uint32_t first = w.search_id;
  type(k(5, 1));  // 'p'
  type(k(6, 4));  // Backspace
  assert(w.input == "w" && w.search_id != first);
  assert(!w.set_matches(first, {"light.old;Old"}) && w.hits.empty());  // answer to an earlier request
  assert(w.set_matches(w.search_id, {"light.wohnzimmer;Wohnzimmer Licht;;on;80 %;80", "cover.wohnzimmer;Rollo Wohnzimmer", ""}));
  assert(w.search == State::Search::Done && w.hits.size() == 2 && w.hits[0].text == "80 %");
  assert(w.suggestion == "ohnzimmer Licht");
  assert(!w.set_matches(w.search_id, {}) && w.hits.size() == 2);  // only one answer per request
  // cursor keys do not ask again, and the suggestion only shows at the end
  w.search_requested = false;
  type(k(5, 3));
  assert(w.suggestion.empty() && !w.search_requested);
  type(k(6, 3));
  assert(w.suggestion == "ohnzimmer Licht");
  type(k(6, 3), FN);  // at the end: accept the suggestion
  assert(w.input == "Wohnzimmer Licht" && w.caret == w.input.size() && w.suggestion.empty() && w.search_requested);
  assert(w.hits.size() == 2);  // the previous matches stay until the answer
  w.set_matches(w.search_id, {"light.wohnzimmer;Wohnzimmer Licht", "cover.wohnzimmer;Rollo Wohnzimmer"});
  // umlauts in the suggestion
  w.input = "KÜ";
  w.caret = w.input.size();
  w.start_search();
  w.set_matches(w.search_id, {"light.kueche;Küche Decke"});
  assert(w.suggestion == "che Decke");
  // more than MAX_MATCHES, and a match in the middle of a name has no suggestion
  w.input = "zimmer";
  w.caret = 6;
  w.start_search();
  std::vector<std::string> many(20, "light.x;Badezimmer");
  w.set_matches(w.search_id, many);
  assert(w.hits.size() == State::MAX_MATCHES && w.suggestion.empty());
  w.start_search();
  w.set_matches(w.search_id, {"light.wohnzimmer;Wohnzimmer Licht;;on;80 %;80", "cover.wohnzimmer;Rollo Wohnzimmer;;open;50 %;50"});
  type(k(5, 7), FN);  // next match
  assert(w.hit_cursor == 1);
  type(k(6, 6));      // Enter opens the control view, with the state at once
  assert(w.view == View::Control && w.detail_active && w.active_entity_changed && w.detail.level == 50);
  std::string opened = w.active_entity();
  assert(opened == "cover.wohnzimmer");
  w.active_entity_changed = false;
  w.now_ms += 1000;
  assert(!w.set_detail("light.anders;X;;on;an;0"));
  assert(w.set_detail(opened + ";Rollo Wohnzimmer;;open;40 %;40") && w.detail.level == 40);
  type(k(1, 0));      // '2' sets 20 % on the opened entity
  assert(w.take_command(c) && c.command == "set" && c.entity == opened && c.value == 0.2f);
  type(k(0, 0), FN);  // Esc: back to the search, input and matches kept
  assert(w.view == View::Search && w.input == "zimmer" && w.hits.size() == 2 && !w.detail_active);
  assert(w.active_entity_changed && w.active_entity().empty());

  // Enter before the answer: opens the best match once it is there, unless another key follows
  type(k(1, 2));      // 'a'
  assert(!type(k(6, 6)) && w.view == View::Search && w.open_match);
  w.now_ms = 50000;
  assert(w.set_matches(w.search_id, {"lock.a;A"}) && w.view == View::Control && w.detail.entity == "lock.a");
  assert(w.opened_ms == 50000);
  type(k(0, 0));
  type(k(1, 2));
  type(k(6, 6));
  type(k(6, 4));      // Backspace
  w.set_matches(w.search_id, {"lock.a;A"});
  assert(w.view == View::Search);
  type(k(1, 2));
  type(k(6, 6));
  w.home();           // left in the meantime: nothing opens
  assert(!w.set_matches(w.search_id, {"lock.a;A"}) && w.view == View::Favorites);

  // no answer: a message; Enter or a new connection asks again
  type(k(1, 2));
  assert(w.search_timeout() && w.search == State::Search::Failed && w.hits.empty() && !w.search_timeout());
  w.search_requested = false;
  type(k(6, 6));
  assert(w.search == State::Search::Waiting && w.search_requested);
  w.search_timeout();
  assert(w.repeat_search() && w.search == State::Search::Waiting);
  assert(w.set_matches(w.search_id, {}) && w.search == State::Search::Done && !w.repeat_search());
  assert(!type(k(6, 6)) && w.view == View::Search);  // no match: nothing to open
  type(k(6, 4));
  assert(w.input.empty() && w.search == State::Search::Idle);
  w.input = "zimmer";
  w.caret = 6;

  // Fn + Enter: search text as a question to Assist
  w.handle(decode(k(6, 6), FN));
  assert(w.view == View::Assist && w.has_question && w.question == "zimmer" && w.input.empty());

  // snapshot for deep sleep: round trip
  {
    State a;
    a.set_favorites({"light.wz;Wohnzimmer;ceiling-light;on;80 %;80", "climate.bad;Bad;;heat;20,8 °C;21.5", "media_player.tv;TV;;on;an;"});
    a.set_players({"media_player.k;Küche", "media_player.b;Bad"});
    State b;
    b.restore(a.snapshot());
    assert(b.favorites.size() == 3 && b.favorites[2].level == -1 && b.favorites[1].level == 21.5f && b.favorites[1].text == "20,8 °C");
    assert(b.favorites[0].icon == "ceiling-light" && !b.favorites_from_ha);  // HA still has to confirm
    assert(b.players.size() == 2 && b.active_player() == "media_player.k");
    State d;
    d.restore("");  // empty or broken snapshot: nothing restored, no crash
    assert(d.favorites.empty() && d.players.empty());

    // RTC block: round trip, corruption and size limit
    std::string out;
    rtc_store::block.magic = 0;
    assert(!rtc_store::load(out));
    assert(rtc_store::save(a.snapshot()) && rtc_store::load(out) && out == a.snapshot());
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

  // control view of a light with color and color temperature
  {
    State l;
    l.set_favorites({"light.a;A;;on;80 %;80", "media_player.x;X;;playing;spielt;40", "lock.c;C"});
    l.now_ms = 1000;
    l.handle({Key::Enter});
    assert(l.rows().size() == 1 && !l.handle({Key::Down}));
    assert(l.set_detail("light.a;A;;on;80 %;80;-1;2700/16") && l.rows().size() == 3);
    assert(l.detail.kelvin == 2700 && l.detail.white == 16);
    l.now_ms = 2000;
    l.handle({Key::Down});
    assert(l.selected_row() == State::Row::Color);
    l.handle({Key::Right});
    assert(l.take_command(c) && c.command == "color" && c.value == 0 && l.detail.color == 0);
    l.handle({Key::Left});  // wraps
    assert(l.take_command(c) && c.value == 8);
    l.handle({Key::Char, '3'});
    assert(l.take_command(c) && c.value == 2);
    assert(!l.handle({Key::Char, '0'}) && !l.has_command);
    l.handle({Key::Down});
    l.handle({Key::Char, '5'});
    assert(l.take_command(c) && c.command == "white" && c.value == 0.5f);
    l.handle({Key::Left});
    assert(l.take_command(c) && c.command == "white_step" && c.value == -1);
    l.set_detail("light.a;A;;on;80 %;80;;");  // fewer rows than before: the selection stays valid
    assert(l.rows().size() == 1 && l.selected_row() == State::Row::Level);
    // a player in the control view shows its own title, afterwards the one of the music tab
    l.set_players({"media_player.k;K"});
    l.home();
    l.handle({Key::Char, '2'});
    assert(l.shows_media() && l.shown_player() == "media_player.x");
    NowPlaying n;
    n.title = "T";
    assert(l.set_now_playing("media_player.x", n) && !l.set_now_playing("media_player.k", n));
    l.handle({Key::Char, ']'});
    assert(l.take_command(c) && c.command == "next" && c.entity == "media_player.x");
    l.active_entity_changed = false;
    l.home();
    assert(l.shown_player() == "media_player.k" && l.np.title.empty() && l.active_entity_changed);
  }

  // text field on a TV
  {
    auto type = [](State &s, const char *t) { for (; *t; t++) s.handle({Key::Char, *t}); };
    State t;
    t.set_favorites({"light.a;A", "light.b;B"});
    t.set_text_field("binary_sensor.tv", "TV");
    assert(t.view == View::Text && t.layer() == Layer::Abc);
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
    t.handle({Key::Tab});  // the next tab after the one it opened from
    assert(t.view == View::Search && t.input.empty());
    t.home();
    t.set_text_field("binary_sensor.tv", "TV");  // sent again after a reconnect: does not open once more
    assert(t.view == View::Favorites);
    t.set_favorites({"media_player.tv;TV"});
    t.set_tvs({"remote.tv;TV;media_player.tv;binary_sensor.tv"});
    t.handle({Key::Enter});                      // the Apple TV leads back to the field: the text is still there
    assert(t.view == View::Text && t.input == "x" && t.text_unsent && t.tab_index() == 0);
    t.home();
    t.set_text_field("", "");                    // closed: forgotten, it may be a password
    assert(t.text_draft.empty());

    // never interrupts typing, talking or the control view
    State u;
    u.open_tab(View::Search);
    type(u, "li");
    u.set_text_field("binary_sensor.tv", "TV");
    assert(u.view == View::Search && u.input == "li");
    State v;
    v.set_favorites({"light.a;A"});
    v.handle({Key::Enter});
    v.set_text_field("binary_sensor.tv", "TV");
    assert(v.view == View::Control);
    State w;
    w.open_tab(View::Assist);
    w.set_text_field("binary_sensor.tv", "TV");
    assert(w.view == View::Assist);
  }

  // Apple TV remote
  {
    State r;
    r.set_favorites({"light.a;A", "media_player.tv;TV"});
    r.set_tvs({"remote.tv;Living room;media_player.tv;binary_sensor.tv", "remote.bed;Bedroom;;binary_sensor.bed"});
    r.handle({Key::Char, '2'});  // like any other entity
    assert(r.view == View::Tv && r.tv == 0 && r.tab_index() == 0 && r.layer() == Layer::Fn && !r.has_command);
    struct { uint8_t key; const char *cmd; } keys[] = {{k(5, 6), "up"}, {k(5, 7), "down"}, {k(5, 3), "left"}, {k(6, 3), "right"},
                                                       {k(6, 6), "select"}, {k(6, 4), "menu"}, {k(6, 7), "play_pause"}};
    for (auto &i : keys) {
      r.handle(decode(i.key, 0));
      assert(r.take_command(c) && c.command == i.cmd && c.entity == "remote.tv");
    }
    r.set_tvs({"remote.a;A", "remote.bed;Bedroom;;binary_sensor.bed", "remote.tv;Living room;media_player.tv;binary_sensor.tv"});
    assert(r.view == View::Tv && r.tv == 2);  // the open one stays
    r.set_text_field("binary_sensor.bed", "Bedroom");  // a field on another Apple TV does not take over the remote
    assert(r.view == View::Tv);
    r.set_text_field("", "");
    // a text field opens and closes: text input and back to the remote
    r.set_text_field("binary_sensor.tv", "TV");
    assert(r.view == View::Text);
    r.set_text_field("", "");
    assert(r.view == View::Tv);
    r.set_text_field("binary_sensor.tv", "TV");
    r.handle({Key::Escape});  // remote although the field is open; a letter leads back to it
    assert(r.view == View::Tv);
    r.handle({Key::Char, 'q'});
    assert(r.view == View::Text && r.input == "q" && r.text_unsent);
    r.handle({Key::Escape});
    r.handle({Key::Escape});
    assert(r.view == View::Favorites && r.cursor == 1);
    r.set_text_field("", "");
    // from the music view back to the music view
    r.open_tab(View::Music);
    r.set_text_field("binary_sensor.tv", "TV");
    r.set_text_field("", "");
    assert(r.view == View::Music);
    // from the search, here by its remote entity: Esc leads back there
    r.open_tab(View::Search);
    r.handle({Key::Char, 'b'});
    r.set_matches(r.search_id, {"remote.bed;Bedroom"});
    r.handle({Key::Enter});
    assert(r.view == View::Tv && r.tv == 1 && r.tab_index() == 1);
    r.handle({Key::Escape});
    assert(r.view == View::Search && r.input == "b" && r.hits.size() == 1);
    // the open Apple TV disappears
    r.handle({Key::Enter});
    r.set_tvs({"remote.a;A"});
    assert(r.view == View::Favorites);
  }

  // Tab passes the Bluetooth keyboard without starting it
  State b;
  b.handle({Key::Tab, 0, false, SHIFT});
  assert(b.view == View::Keyboard && !b.keyboard_requested);
  b.handle({Key::Enter});
  assert(b.keyboard_requested);
  // pairing code: six digits, then Enter
  for (char c : std::string("04x1378")) assert(!b.code_key({Key::Char, c}));
  assert(b.keyboard_code == "041378");
  assert(!b.code_key({Key::Char, '9'}) && b.keyboard_code.size() == 6);
  assert(b.code_key({Key::Enter}));
  b.code_key({Key::Backspace});
  assert(b.keyboard_code == "04137" && !b.code_key({Key::Enter}));

  // Link to Home Assistant: the states count as current only once HA has sent them
  State l;
  l.restore("light.a;A;;on;80 %;80\x1f\x1e");
  assert(l.favorites.size() == 1 && l.link == Link::Offline);
  assert(!l.set_connected(false));
  l.set_favorites({"light.a;A;;on;80 %;80"});  // before the connection was noticed
  assert(l.link == Link::Offline);
  assert(l.set_connected(true) && l.link == Link::Updating);
  assert(!l.set_connected(true));
  l.set_favorites({"light.a;A;;off;off;0"});
  assert(l.link == Link::Ready && !l.set_connected(true) && l.link == Link::Ready);
  l.reconnected();  // the old connection was not noticed as lost
  assert(l.link == Link::Updating);
  l.set_favorites({});  // no favorites chosen is an answer as well
  assert(l.link == Link::Ready);
  assert(l.set_connected(false) && l.link == Link::Offline);
  l.reconnected();  // the next poll has to notice the new connection
  assert(l.link == Link::Offline);

  // What the status bar says about the connection
  State fresh;
  assert(fresh.notice() == Notice::Connecting);
  assert(!fresh.update_notice(false, 14999));  // waking up without Wi-Fi is normal at first
  assert(fresh.update_notice(false, 15000) && fresh.notice() == Notice::NoWifi);
  assert(fresh.update_notice(true, 16000) && fresh.notice() == Notice::NoHomeAssistant);
  assert(!fresh.update_notice(true, 17000));
  fresh.set_connected(true);
  assert(fresh.update_notice(true, 18000) && fresh.notice() == Notice::Connecting);
  fresh.set_favorites({});
  assert(fresh.notice() == Notice::None);  // at once, without the next poll
  assert(fresh.update_notice(true, 19000) && !fresh.update_notice(true, 20000));
  State lost;
  lost.set_connected(true);
  lost.set_connected(false);
  assert(lost.update_notice(true, 3000) && lost.notice() == Notice::NoHomeAssistant);  // it was connected before

  // Movement: 120 ms in lists, 160 ms for tabs
  State a;
  a.set_favorites({"light.a;A", "light.b;B", "light.c;C", "light.d;D", "light.e;E"});
  Motion m;
  assert(m.pose(a, true).bar == 0 && !m.active());  // the first frame stands still
  a.handle({Key::Down});
  Pose p = m.pose(a, true);  // the first frame after the key already moves; all passes of a frame are equal
  assert(p.bar > 0 && p.bar < 1 && p.slide == 0 && m.pose(a, true).bar == p.bar && m.active());
  uint32_t ms = 1000;
  float last = p.bar;
  m.tick(a, ms);
  assert(m.pose(a, true).bar > last && m.pose(a, true).bar < 1);
  last = m.pose(a, true).bar;
  a.handle({Key::Down});  // another key on the way: on from where the bar is
  p = m.pose(a, true);
  assert(p.bar > last && p.bar < 2);
  for (int i = 0; i < 4; i++) m.tick(a, ms += 33);
  assert(!m.active() && m.pose(a, true).bar == 2);
  a.handle({Key::Tab});  // content comes from the right, the marker moves on; the bar belongs to another list
  p = m.pose(a, true);
  assert(p.tab > 0 && p.tab < 1 && p.slide > 0 && p.slide <= Motion::SLIDE_PX && p.bar == 0);
  m.tick(a, ms);
  assert(m.active());
  a.handle({Key::Tab, 0, false, SHIFT});  // back before it has arrived
  p = m.pose(a, true);
  assert(p.slide < 0 && p.tab < 1);
  for (int i = 0; i < 5; i++) m.tick(a, ms += 33);
  p = m.pose(a, true);
  assert(!m.active() && p.tab == 0 && p.slide == 0 && p.bar == 2);
  a.handle({Key::Tab, 0, false, SHIFT});  // from the first tab back to the last one
  assert(m.pose(a, true).slide < 0);
  p = m.pose(a, false);  // no movement while audio runs
  assert(p.tab == 4 && p.slide == 0 && !m.active());
  a.handle({Key::Tab});
  assert(m.pose(a, true).slide > 0);
  m.tick(a, UINT32_MAX - 10);  // millis() starts over
  assert(m.active());
  m.tick(a, 200);
  assert(!m.active() && m.pose(a, true).tab == 0);

  // A light that loses a row: the bar stands where the keys act
  State lamp;
  lamp.set_favorites({"light.a;A;;on;80 %;80"});
  lamp.handle({Key::Enter});
  lamp.set_detail("light.a;A;;on;80 %;80;2;2700/16");
  lamp.handle({Key::Down});
  lamp.handle({Key::Down});
  assert(lamp.selected_row() == State::Row::White && Motion::rest(lamp).bar == 2);
  lamp.set_detail("light.a;A;;on;80 %;80;2");
  assert(lamp.selected_row() == State::Row::Level && Motion::rest(lamp).bar == 0);

  // language switch
  assert(std::string(tr("Error", "Fehler")) == "Error");
  assert(domain_label("cover") == "Cover" && domain_label("weather") == "weather");
  set_language("de");
  assert(std::string(tr("Error", "Fehler")) == "Fehler");
  assert(domain_label("cover") == "Rollladen" && domain_label("fan") == "Lüfter");
  set_language("en");

  std::puts("ui_state: all tests passed");
}
