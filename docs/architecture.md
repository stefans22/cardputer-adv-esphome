# Architecture

## Files

```
flake.nix                          development environment (nix develop)
scripts/check.sh                   local checks: host tests, HA integration test, yamllint, esphome config [--compile]
scripts/build.sh                   esphome config [--compile] with any ESPHome version, used by check.sh and before releases
tests/test_ui_state.cpp            host test: keyboard layout, state machine, search, Assist, languages
tests/test_hid_keys.cpp            host test: key codes of the Bluetooth keyboard against a model of a US layout
tests/test_url_rewrite.cpp         host test: stream URL rewrite
tests/test_ha_integration.py       runs the integration in a real Home Assistant core with a simulated device
tools/screenshots/                 renders README screenshots with include/ui_draw.h and the firmware fonts
esphome/                           firmware configuration
  cardputer-remote.yaml            the only file users copy: options, secrets, firmware version (ADR 0011)
  cardputer/remote.yaml            all packages and the default of every option
  secrets.yaml.example             template; secrets.yaml is git-ignored
  cardputer/packages/
    base.yaml                      board (esp-idf, 8 MB, no PSRAM), Wi-Fi, API, OTA, heap sensors, time
    hw_cardputer_adv.yaml          SPI, I²C, display, TCA8418, BMI270, backlight, RGB LED, infrared LED, battery
    ui.yaml                        C++ includes, fonts, icons, colors, key wiring, timeouts, display lambda
    ha_bridge.yaml                 API actions from HA, events to HA (commands, questions)
    favorites.yaml                 fixed favorites fallback (empty)
    audio.yaml                     I²S, ES8311, microphone, speaker, voice_assistant, talk key, G0, emergency stop, LED
    media_player.yaml              mixer, media player, URL rewrite
    sleep.yaml                     deep sleep: timeout, wake-up on keys and G0, Stay awake switch
    bluetooth_keyboard.yaml        Bluetooth keyboard: start, end, key wiring
  cardputer/include/
    ui_state.h                     state machine, keyboard layout, languages; no ESPHome dependency (host tests)
    ui_motion.h                    movement of selection bar, tab marker and content
    ui_draw.h                      layout of all views (240 × 135 px)
    hid_keys.h                     keys to HID key codes (US layout); no ESPHome dependency (host tests)
  cardputer/components/media_url_rewrite/  front media player that can rewrite stream URLs (ADR 0007)
  cardputer/components/ble_keyboard/  Bluetooth LE keyboard with NimBLE, pairing, storage of pairings (ADR 0015)
hacs.json                          makes the repository installable through the Marketplace (formerly HACS)
custom_components/cardputer_remote/  Home Assistant integration (ADR 0012)
  bridge.py                        events from the device, lists and states to the device
  search.py                        which entities the device may find and control, ranking of the matches
  entries.py                       entries "entity_id;name;icon;state;text;value", meaning of commands per domain
  config_flow.py                   setup dialog: device, favorites, searchable entities
  brand/                           icon, rendered from docs/images/icon.svg (256 and 512 px)
docs/                              documentation and ADRs
```

ESPHome loads `cardputer/` from GitHub at the version given in `cardputer-remote.yaml`. Paths to headers and
components are relative to the YAML file that names them. `scripts/build.sh` builds `esphome/local.yaml`, a generated
copy of `cardputer-remote.yaml` that uses the working tree instead. `audio.yaml` refers to IDs from `media_player.yaml` (pause while talking, emergency stop, LED).

## Firmware

- **Input:** `tca8418.on_key` delivers the key number, `ui::decode` turns it into a character or special key
  (modifiers arrive as binary sensors; `ui::State::layer` tells which layer is on top, ADR 0016). `ui::State::handle` updates the state and leaves outputs
  (`take_command`, `has_question`, `has_text`, `player_changed`, `active_entity_changed`, `keyboard_requested`) that the lambda in
  `ui.yaml` collects and hands to scripts.
- **Display:** `update_interval: never`; redrawn after keys, after data from HA, every 30 s (clock) and every second
  while a player is shown during playback. The lambda gathers fonts, colors and status values and calls `ui::draw`.
  Fonts use 4 bits per pixel (anti-aliasing); text on grey areas passes that background color.
- **Movement:** the selection bar glides to its new row in 120 ms, the tab marker in 160 ms while the content follows by
  24 px (`include/ui_motion.h`, host-tested). The `animation` script draws only while something moves. No movement
  while audio runs, for a Bluetooth keyboard or with the display off. A frame is drawn in three passes, so all of them
  use the same `ui::Pose`; only `Motion::tick` reads the time.
- **Motion:** the BMI270 (I²C 0x69) is polled every 100 ms; movement turns the display on. Its interrupt pins are
  not connected (schematic), so only the keyboard and G0 could wake the device from deep sleep.
- **Languages:** `ui::tr(en, de)` picks the text for the `language` substitution, set once at boot. The same value
  reaches Home Assistant with the hello event and selects the status texts there.

- **Deep sleep:** before sleeping the firmware keeps the lists (favorites with states and players, at
  most 6 KB) in RTC memory (`include/rtc_store.h`), stops audio, turns off backlight and LED, powers down the codec and
  the motion sensor via I²C, holds the backlight pin low and arms wake-up on GPIO11 (keyboard interrupt, 3.3 kΩ
  pull-up on the board) and G0. Waking is a reboot; Home Assistant resends everything after the hello event.

- **Connection to Home Assistant:** `ha_bridge.yaml` polls whether a client has subscribed to states, which only Home
  Assistant does, and then says hello. `ui::Link` is Updating until `set_favorites` arrives, because the lists from RTC memory
  may be out of date; unconfirmed states are amber. `ui::Notice` is the text the status bar shows meanwhile.

- **Bluetooth keyboard:** starting it stops audio, then `ble_keyboard` loads the Bluetooth controller and NimBLE; G0, deep
  sleep and OTA updates unload both. In between, `ui.yaml` ignores keys and `bluetooth_keyboard.yaml` turns every press
  and release into HID reports. The media player refuses to play meanwhile. Wi-Fi stays connected (ADR 0015).

## Data flow between device and Home Assistant

| Direction | Way | Content |
|---|---|---|
| device → HA | event `esphome.cardputer_hello` | on connect, and every 20 s until favorites arrive: protocol, language, active player and entity |
| HA → device | action `hello` | asks for a hello event, e.g. after the integration was reloaded |
| HA → device | action `set_favorites` | up to 5 entries with state, resent on every change |
| HA → device | action `set_players` | all Music Assistant players |
| HA → device | action `set_now_playing` | title, position, volume of the player on the display |
| device → HA | event `esphome.cardputer_search` | search text and request number, after a pause in typing (ADR 0017) |
| HA → device | action `set_matches` | request number and the 12 best matches, same format as the favorites |
| HA → device | action `set_detail` | state of the entity in the control view; lights add `;color;kelvin/percent` |
| device → HA | event `esphome.cardputer_active` | another player is shown, or the control view opened or closed |
| device → HA | event `esphome.cardputer_command` | toggle, step, nudge, set, color, white, white_step, play_pause, next, previous; keys of the Apple TV remote |
| device → HA | event `esphome.cardputer_question` | typed question for `conversation.process` |
| HA → device | action `set_answer` | answer or error; without one the device gives up after 60 s |
| HA → device | infrared entity | raw timings from a brand integration, sent by the infrared LED (ADR 0013) |
| HA → device | action `set_tvs` | Apple TVs: remote entity, name, media player, text field sensor |
| HA → device | action `set_text_field` | text field open on a TV (entity and name, empty = none) |
| device → HA | event `esphome.cardputer_text` | text for that field is ready; the event does not contain it (ADR 0014) |
| HA → device | action `take_text` | returns the text as its response |
| HA → device | action `set_text_result` | empty or an error; without it the device gives up after 15 s |
| both | voice_assistant | push-to-talk; audio and answer stream over the API |
| HA/MA → device | media player | stream URL, optionally rewritten to `http://<HA IP>:<port>` |

The integration listens to state changes of the favorites, the active player and the active entity and sends only what
changed. When a message cannot be delivered (deep sleep), it stays silent until the next hello.

## Audio

ES8311 without MCLK on one I²S bus, 16 kHz, 32 bits per channel; microphone and speaker never run at the same time
(ADR 0009). The mixer puts media and spoken answers on the speaker. The talk key pauses playback, empties the mixer inputs,
stops the speaker and then starts voice_assistant.

## Memory (no PSRAM)

| State | Free heap |
|---|---|
| base firmware, idle | 246 KB |
| with media player, idle | 223 KB |
| spoken answer | 189 KB |
| playback | 91 KB (largest block 36 KB) |
| paused during push-to-talk | 75 KB |
| Bluetooth keyboard on | 149 KB |
| Bluetooth keyboard turned off again | 197 KB |

The Bluetooth keyboard costs 6 KB all the time (code and data in RAM, taken from the build) and
about 50 to 65 KB more while it is on, which it gives back. It refuses to start below 90 KB of free heap, because NimBLE aborts when memory runs out.

Large TCP windows are disabled for streaming; with them the heap fell to 1.5 KB while paused.

## Longevity

The backlight runs at most at `backlight_brightness` (70 %), the speaker level is capped, the DAC is muted while
idle, and an empty battery sends the device to deep sleep (`ui::LowBattery`: three low readings in a row, never
while the voltage rises). Charging is guessed from the voltage (`ui::ChargeDetector`, read every 5 s): it blocks the
sleep timeout, and a 30 mV fall below the peak ends a wrong guess so it cannot drain the battery.

## Flash wear

Nothing is written to flash periodically or on boot. The safe-mode boot counter and Wi-Fi fast-connect data live in
RTC memory (`storage: rtc`), as does the list snapshot for deep sleep (about 6.4 KB of the 8 KB RTC slow memory).
Flash is written only when a user changes a rarely used setting (maximum volume, stay awake, mute), batched by
ESPHome at most once a minute. Bluetooth pairings are written once when a device is paired (about 0.4 KB), never on connecting or typing. The player volume changes often and is therefore kept in RTC memory only: it survives
deep sleep, and after a power loss it starts at 50 %.
