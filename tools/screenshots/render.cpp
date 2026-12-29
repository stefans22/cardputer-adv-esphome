// Draws example screens with the real include/ui_draw.h against the mock display (made-up data, English UI).
// Usage: render <screen> [en|de] [offline|updating]; screens see below
#include <algorithm>
#include <string>
#include "ui_draw.h"

using namespace ui;

int main(int argc, char **argv) {
  std::string screen = argc > 1 ? argv[1] : "favorites";
  if (argc > 2) set_language(argv[2]);
  esphome::font::Font small{0}, normal{1}, big{2}, icons{3}, icons_big{4};
  Theme t{&small, &normal, &big, &icons, &icons_big, Color(0x202830u), Color(0x3D8BFDu), Color(0xFFFFFFu), Color(0x8A939Cu)};
  Status st{true, {}, true, 82.0f};
  State s;
  s.set_favorites({"light.living_room;Living room;;on;80 %;80", "light.kitchen;Kitchen;;off;off;0",
                   "climate.thermostat;Thermostat;;heat;20.8 °C;21.5", "lock.front_door;Front door;;locked;locked;0",
                   "cover.blinds;Blinds;;open;40 %;40"});
  s.set_players({"media_player.kitchen;Kitchen speaker", "media_player.office;Office", "media_player.cardputer;Cardputer"});
  NowPlaying np;
  np.state = "playing";
  np.title = "Episode 42: Tiny computers";
  np.artist = "Example Podcast";
  np.album = "Season 3";
  np.position = 754;
  np.duration = 2710;
  np.volume = 0.4f;
  s.set_now_playing("media_player.kitchen", np);

  s.set_tvs({"remote.tv;Living room;media_player.apple_tv"});
  auto starts = [&](const char *p) { return screen.rfind(p, 0) == 0; };
  auto open = [&](int i) { s.cursor = i; s.handle({Key::Enter}); };
  if (starts("assist")) {
    s.open_tab(View::Assist);
    if (screen != "assist-empty") {
      s.add_chat(true, "Is the bathroom window open?");
      s.add_chat(false, "No, the bathroom window is closed.");
      s.input = "Turn on the light in the k";
      s.caret = s.input.size();
    }
    if (screen == "assist-fn") s.mods = FN;
    if (screen == "assist-shift") s.mods = SHIFT;
    if (screen == "assist-talk") s.ptt_start();
  } else if (screen == "favorites-shift") {
    s.latched = SHIFT;
  } else if (starts("icons")) {
    if (screen == "icons-one")
      s.set_favorites({"light.living_room;Living room;;on;80 %;80"});
    else if (screen == "icons-two")
      s.set_favorites({"light.living_room;Living room;;on;80 %;80", "lock.front_door;Front door;;locked;locked;0"});
    else if (screen == "icons-long")
      s.set_favorites({"light.a;Living room ceiling lamp;;off;off;0", "sensor.b;Badezimmertemperatur;;x;a very long text state;0"});
    else
      s.set_favorites({"light.living_room;Living room;;on;80 %;80", "climate.thermostat;Thermostat;;heat;20.8 °C;21.5",
                       "lock.front_door;Front door;;locked;locked;0"});
  } else if (starts("light")) {
    open(0);
    if (screen != "light-plain") s.set_detail("light.living_room;Living room;;on;80 %;80;2;2700/16");
    if (screen == "light-color") s.handle({Key::Down});
  } else if (screen == "climate") {
    open(2);
  } else if (screen == "lock") {
    open(3);
  } else if (screen == "media") {
    s.set_favorites({"media_player.kitchen;Kitchen speaker;;playing;playing;40"});
    open(0);
    s.set_now_playing("media_player.kitchen", np);
  } else if (screen == "players") {
    s.open_tab(View::Music);
    s.handle({Key::Enter});
  } else if (screen == "keyboard-tab") {
    s.open_tab(View::Keyboard);
  } else if (starts("tv")) {
    s.set_favorites({"media_player.apple_tv;Living room"});
    s.handle({Key::Enter});
  } else if (screen == "text-fn") {
    s.set_text_field("binary_sensor.apple_tv", "Living room");
    s.mods = FN;
  } else if (screen == "bluetooth") {
    s.keyboard = Keyboard::Connected;
    s.latched = CTRL;
  } else if (screen == "nomatch") {
    s.open_tab(View::Search);
    s.input = "xyz";
    s.caret = 3;
    s.start_search();
    s.set_matches(s.search_id, {});
  } else if (screen == "search") {
    s.open_tab(View::Search);
    s.input = "liv";
    s.caret = 3;
    s.start_search();
    s.set_matches(s.search_id, {"light.living_room;Living room;;on;80 %;80", "cover.living_room_blinds;Living room blinds",
                                "light.living_room_lamp;Living room lamp", "sensor.living_room;Living room temperature",
                                "switch.olive_tree_lights;Olive tree lights"});
  } else if (screen == "text") {
    s.set_text_field("binary_sensor.apple_tv", "Living room Apple TV");
    s.input = "tiny computers";
    s.caret = s.input.size();
  } else if (screen == "keyboard") {
    s.keyboard = Keyboard::Passkey;
    s.keyboard_code = "4029";
  } else if (screen == "music") {
    s.open_tab(View::Music);
  } else {
    s.cursor = 0;
    s.charge.charging = true;  // shows the charging bolt behind the battery level
  }
  std::string link = argc > 3 ? argv[3] : "";
  s.link = link == "offline" ? Link::Offline : link == "updating" ? Link::Updating : Link::Ready;
  s.update_notice(true, State::CONNECT_MS);
  Display it;
  draw(it, s, t, st, 0);
}
