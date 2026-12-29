# Development log

Findings from building and testing each stage on the device, with ESPHome 2026.11.

## Stage 1: base

- The display showed noise before the first frame. The backlight now starts off and turns on after the first draw.
- The first build used `MAX_INPUT` as a member name, which clashes with a macro from `limits.h`.
- Free heap: 246 KB.

## Stage 2: favorites and music

- No lists arrived until "Allow the device to perform Home Assistant actions" was enabled. Events sent right after
  connecting were dropped as well, because HA subscribes to actions a moment later; the hello event is now delayed
  and repeated every 20 s until favorites arrive.
- Requests from testing: digits set the value in the control view, arrows fine-tune; Backspace on an empty field
  goes back; a tab bar shows where you are.
- Free heap: 243 KB.

## Stage 3: push-to-talk

- `voice_assistant.stop` reaches HA as an abort, not as "audio finished". Releasing G0 now mutes the microphone and
  HA's voice activity detection ends the recording.
- The microphone delivered only zeros: without MCLK the ES8311 clocks from BCLK, and ESPHome's coefficient table
  has no entry for 512 kHz (16 bits). 32 bits per channel (1.024 MHz) works.
- With 18 dB microphone gain speech clipped at −2 dBFS; 6 dB works.
- Answers sounded distorted: the speaker component sets the codec to 100 % (+32 dB) at start. A "Maximum volume"
  entity sets 65 % after boot.
- The speaker stopped in the middle of answers with its default 500 ms timeout.

## Media player

- Home Assistant's local URL was unreachable from the device's network and could not be changed, which led to the
  optional URL rewrite (ADR 0007). Music Assistant sends its own stream server address with a different port, so
  the rewrite keeps the port.
- `SpeakerMediaPlayer` is `final`; the rewrite is a front player instead of a subclass. It first showed
  "unavailable" because it published no initial state.
- Pausing a stream drained the heap to 1.5 KB through large TCP windows; they are off now.
- Push-to-talk during playback: the microphone cannot start while the speaker runs. `full_duplex` worked but
  distorted playback (shared slot configuration). Now G0 pauses, waits for the mixer inputs to stop, stops the
  speaker, then listens.
- Starting the I²S bus pops because the amplifier has no mute pin; battery life was preferred over a permanently
  running bus.

## Controls, text mode and search (stages 4 and 5)

- Four tabs replaced separate views; Tab always switches tabs (ADR 0008).
- `conversation.process` responses arrive wrapped in a `response` field.
- The search matches by name start, word start, substring and, from 3 characters, entity_id.

## Polish

- Fonts without anti-aliasing looked jagged; 4 bits per pixel costs about 10 KB of flash.
- The BMI270's interrupt pins are not connected, so motion can turn on the display but not wake from deep sleep.

## Deep sleep

- The first version was included from `cardputer-remote.yaml`, which existing setups did not have; all parts are now
  included through `cardputer/remote.yaml` with defaults for every option.
- Switching the codec off in one go popped in the speaker when falling asleep; ramping it down (volume 0, mute, DAC
  off, then the analog part) fixed it. Waking up does not pop.
- Pops when the audio bus started or stopped went away by keeping the DAC muted whenever nothing plays.
- Every wake-up is a boot, and ESPHome writes the safe-mode boot counter (and Wi-Fi fast-connect data) to flash by
  default. Both now use RTC storage; the lists are kept in RTC memory as well, never in flash.
- The Cardputer-Adv has no charge-status pin or VBUS sense (M5Stack docs: no charging status on Cardputer and
  Cardputer-Adv). Since the load draws straight from the cell, plugging in or out shows as a voltage jump of
  charge current x internal resistance; `ui::ChargeDetector` uses that, a slow drift and a comparison across deep
  sleep. Thresholds are estimates until measured on the device.

## Firmware from GitHub

- v1.1.0 loaded as a remote package failed on the header and component paths, which were relative to the
  configuration folder. Paths relative to the YAML file work in both cases (ADR 0011).

## Home Assistant integration

- `after_dependencies` on `music_assistant` made Home Assistant ask for that integration's Python packages even without
  Music Assistant. The integration looks everything up when needed and declares no dependencies.
- ESPHome forwards events without the permission for actions, so that setup step is gone. Events get no error back:
  a typed question now times out after 60 s, otherwise the device would wait and never sleep.
- `text` is not allowed as a variable name of an ESPHome API action.
- The recorder stores all events, also `call_service` with its data. Text for a TV may be a password, so it travels as
  an action response and not in an event (ADR 0014). Typed Assist questions are still sent in an event.

## Infrared

- ESPHome's LED strip takes 192 RMT symbols by default, all four transmit blocks of the ESP32-S3. One LED needs 24, so
  it now gets one block and the infrared transmitter another.
- The state of a Home Assistant button is the time of the last press; the favorites showed it and cut off the name.

## Bluetooth keyboard

- ESPHome has no Bluetooth keyboard, and its own stack (Bluedroid) is the larger one, so `ble_keyboard` uses NimBLE.
- By default the Bluetooth controller keeps code in RAM even while it is off; `BT_CTRL_RUN_IN_FLASH_ONLY` moves it to
  flash.
- NimBLE's own storage would write to flash whenever its data changes. It is off; the component stores pairings itself
  and only if the content differs.
- ESPHome 2026.12 replaced the key listeners of `tca8418` with a generated function (`KEY_PUBLISHER`), so v2.2.0-beta.2 did
  not build there. The component supports both; the release workflow now builds with the latest ESPHome first. 2026.12
  also moves from ESP-IDF 5.5 to 6.1.
- First test with Android 16: pairing failed at once with 1028 (0x404, confirm value failed). The keyboard showed the code
  and Android should have asked for it. Its `BondStateMachine` handles every keyboard as in classic Bluetooth instead: it
  makes up a PIN and submits it. Now the phone shows the code and the Cardputer takes the input.
- Free heap in Home Assistant while switching the keyboard on and off: 149 KB on, up to 213 KB right after turning it off,
  then 197 KB, the same after every round.

## Keyboard layers

- `remote.send_command` waits 0.4 s after every command by default, too slow for arrow keys in a row; the integration
  sends `delay_secs: 0`.
- A template binary sensor without an initial state does not count its first press as a change, so Opt would have been
  ignored once after every boot. It gets an initial state on boot.

## Sleep current

- One night in deep sleep lost about 11 % (3.917 V to 3.845 V in 12 h, read on a Li-ion curve), 13 to 16 mA on
  average. Home Assistant showed the device as available all night: with `deep_sleep` the ESPHome integration keeps
  entities available after an announced disconnect, so availability says nothing about sleep.
- Schematic: the NS4150B's CTRL has a 10 kΩ pull-up to 3.3 V and is only pulled low by the headphone detection
  (3 mA always). The SY7088 boost has EN on the battery rail and only feeds the 5 V outputs; 3.3 V comes from the
  SY8089 buck straight from the battery. The ST7789 sits on the always-on 3.3 V and got no sleep command.
- Fix: a hardware reset before sleeping puts the ST7789 into sleep-in; reset and chip select are held high during
  sleep. The mipi_spi component has no public sleep command in 2026.11.

## Movement

- Without `data_rate` the display bus runs at 10 MHz: 52 ms for a full frame (calculated). M5GFX uses 40 MHz for the
  Adv: 13 ms.
- Without PSRAM `mipi_spi` picks a quarter as buffer. 135 rows do not divide by four, so the lambda ran five times for a
  frame. `buffer_size: 34%` gives a third, exactly three passes, for 5.4 KB more RAM.
- With `auto_clear_enabled` (default with a lambda) every pass was cleared twice, by the driver and by the lambda.
- The log shows the measured time per frame after each movement ("Movement: ... ms for a frame", level DEBUG).

## Search in Home Assistant

- The target selector already mixes entities, devices, areas and labels. Its newer versions have their own "exclude", which
  Home Assistant applies when it resolves the target; the integration's exclude also covers types and works from 2026.8.
- Home Assistant does not tell integrations with stored entity IDs about a new ID. The labels never had that problem; now
  the bridge replaces the ID in its config entry.
