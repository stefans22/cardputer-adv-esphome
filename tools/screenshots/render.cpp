// Draws example screens with the real include/ui_draw.h against the mock display (made-up data, English UI).
// Usage: render <favorites|search|music|text|keyboard>
#include <algorithm>
#include <string>
#include "ui_draw.h"

using namespace ui;

int main(int argc, char **argv) {
  std::string screen = argc > 1 ? argv[1] : "favorites";
  esphome::font::Font small{0}, normal{1}, big{2}, icons{3};
  Theme t{&small, &normal, &big, &icons, Color(0x202830u), Color(0x3D8BFDu), Color(0xFFFFFFu), Color(0x8A939Cu)};
  Status st{true, {}, true, 82.0f, -58.0f, true};
  State s;
  s.set_favorites({"light.living_room;Living room;;on;80 %;80", "light.kitchen;Kitchen;;off;off;0",
                   "climate.thermostat;Thermostat;;heat;20.8 °C;21.5", "lock.front_door;Front door;;locked;locked;0",
                   "cover.blinds;Blinds;;open;40 %;40"});
  s.set_entities({"light.living_room;Living room;light", "light.living_room_lamp;Living room lamp;light",
                  "switch.olive_tree_lights;Olive tree lights;switch", "cover.living_room_blinds;Living room blinds;cover",
                  "light.kitchen;Kitchen;light"});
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

  if (screen == "search") {
    s.open_tab(View::Search);
    s.input = "liv";
    s.caret = 3;
    s.update_search();
  } else if (screen == "text") {
    s.set_text_field("binary_sensor.apple_tv", "Living room Apple TV");
    s.input = "tiny computers";
    s.caret = s.input.size();
  } else if (screen == "keyboard") {
    s.keyboard = Keyboard::Passkey;
    s.keyboard_code = "4029";
    s.keyboard_layout = "US";
  } else if (screen == "music") {
    s.open_tab(View::Music);
  } else {
    s.cursor = 0;
    s.charge.charging = true;  // shows the charging bolt behind the battery level
  }
  Display it;
  draw(it, s, t, st, 0);
}
