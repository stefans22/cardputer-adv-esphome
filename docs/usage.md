# Usage

## Tabs and keyboard modes

Four tabs sit on the left of the status bar as icons. **Tab** cycles through them, even with text in an input field.

| Tab | Icon | Keyboard |
|---|---|---|
| Favorites (with the control view) | star | NAV |
| Search | magnifier | abc |
| Assist | robot, red while listening | abc |
| Music | note | NAV |
| Text, only while a text field is open on an Apple TV | keyboard | abc |

In **NAV**, `;` `.` `,` `/` act as up/down/left/right; in **abc** they need Fn. A letter in NAV opens the search.
**Esc** (Fn + `` ` ``) returns to the favorites, and so does Backspace on an empty input field.

## Everywhere

| Key | Action |
|---|---|
| hold G0 | Assist tab, listen; releasing ends the recording. Playback pauses until the answer. |
| Ctrl + Space | emergency stop: playback, spoken answer, speaker and microphone off |
| Ctrl + Esc key (`` ` ``) | deep sleep now |
| any key or G0 while asleep | wake up; Wi-Fi and Home Assistant take a few seconds, the key itself has no effect |
| pick up or tap | display on (motion sensor) |
| any key while the display is dark | only wakes the display (the key has no effect) |
| Ctrl + B | Bluetooth keyboard on, G0 ends it (see [below](#bluetooth-keyboard)) |

## Deep sleep

After `sleep_timeout_min` minutes (default 10) without a key, G0 or voice activity the device goes to deep sleep,
never during playback, a voice request or while charging. Ctrl + Esc sleeps at once, also while charging. Motion only turns the display on; it neither wakes the device from deep
sleep nor delays it. The "Stay awake" switch in Home Assistant disables deep sleep, e.g. for updates.

## Empty battery

When the battery stays below `battery_empty_v` (default 3.3 V) for three minutes, the device shows "Battery empty"
for three seconds and goes to deep sleep to protect the cell. It does not do this while the voltage rises (charger
connected) or on implausible readings. A key wakes it again; without charging it sleeps again after three minutes.

## Charging

A dark amber lightning bolt behind the battery level shows that the device is charging; Home Assistant gets the same as the
"Charging" sensor. The Cardputer-Adv has no charge-status pin, so the firmware guesses from the battery voltage:
plugging in lifts it by a few tens of millivolts, unplugging drops it. The icon appears about 10 seconds after
plugging in, not while sound plays and not in the first 30 seconds after waking. A battery that is already full
when plugged in during deep sleep is not detected; the device then sleeps after the normal timeout. If the guess
is wrong while on battery, it ends once the voltage has fallen by 30 mV.

## LEDs

- RGB LED on the ESP module: **red** (full brightness) while the microphone runs, **blue** (dimmed) while sound
  plays, otherwise off.
- Charge LED (hardware, not controlled by the firmware): yellow while charging, green when full.

## Favorites

| Key | Action |
|---|---|
| `1`–`9` | toggle favorite |
| `;` `.` | selection up/down, pages after 5 entries |
| `,` `/` | coarse −/+ on the selected favorite (light 10 %, heating 0.5 °C, volume 5 %, cover 10 %) |
| Enter | open the control view |

## Control view (from favorites or search)

| Key | Action |
|---|---|
| `1`–`9`, `0` | set value to 10–90 % or 100 % (light, volume, cover, fan) |
| `,` `/` | fine −/+ (1 %, heating 0.5 °C) |
| `;` `.` | next/previous favorite (only when opened from favorites) |
| Enter | toggle |
| Esc, Backspace | back to favorites or to the search |

## Infrared

Televisions set up with an infrared integration (see [Setup](setup.md#6-infrared-television)) are normal entities. Point
the infrared LED of the Cardputer at the television.

| Entity | Key | Action |
|---|---|---|
| media player | `,` `/` | volume down/up, one step per press |
| media player | `1`–`9` in the favorites, Enter in the control view | power |
| button | `1`–`9` in the favorites, Enter in the control view | send this button |

- The television reports nothing back. LG and Samsung have separate codes for on and off and Home Assistant always
  assumes "on", so the media player only turns them off; use the "Power" button to turn them on.
- It needs Wi-Fi and Home Assistant, and works only while the Cardputer is awake: automations cannot send through it
  during deep sleep.

## Search

| Key | Action |
|---|---|
| typing | like Home Assistant's search: words separated by spaces must all match, in any order (`liv la` finds "Living room lamp"); each word matches a name start, word start or substring, from 3 characters also the entity_id; the type (light, switch ...) is shown on the right |
| Fn + `/` at the end | accept the grey suggestion |
| Fn + `,` | text cursor left |
| Fn + `;` `.` | select a match |
| Enter | open the match in the control view |
| Fn + Enter | send the search text to Assist |

## Assist

The input field is at the bottom; above it is one history of spoken and typed questions (grey, indented) and
answers (white), at most 8 entries. Every question stands on its own; there is no conversation memory.

| Key | Action |
|---|---|
| Enter | send the question to the conversation agent |
| Fn + `,` `/` | text cursor left/right |
| Fn + `;` `.` | earlier typed questions (the last 10, not kept across reboots) |
| Fn + Shift + `;` `.` | scroll the history |

## Music

| Key | Action |
|---|---|
| Space | play/pause |
| `,` `/` | previous/next track |
| `;` `.` | louder/quieter |
| `[` `]` | previous/next player, wrapping |
| Enter | player picker (`;` `.` select, Enter accept, Esc close) |
| Esc | back to favorites |

## Text (Apple TV)

![Text](images/text.png)

When a text field opens on an Apple TV with one of the labels, the favorites and the music view switch to this view.
Everywhere else only the keyboard icon appears; Tab gets you there. It closes together with the text field. If there is
unsent text, it stays open until Esc, so that the next keys do not toggle favorites.

| Key | Action |
|---|---|
| Enter | send the text; it replaces what is in the field on the TV |
| Fn + `,` `/` | text cursor left/right |
| Esc | back to favorites, the text is discarded |

The text stays after sending, for corrections. At most 64 characters, without umlauts. It is visible on the display,
but neither the device log nor Home Assistant's database gets it.

## Bluetooth keyboard

![Bluetooth keyboard](images/keyboard.png)

For tablets, phones and computers without Home Assistant. **Ctrl + B** stops playback and starts Bluetooth, **G0** ends it
and frees the memory again. Meanwhile there is no push-to-talk and no playback; Home Assistant stays connected.

**Pairing (once per device):** press Ctrl + B, choose "Cardputer Remote" in the Bluetooth settings of the other device, then
type the code it shows on the Cardputer and press Enter, within 30 seconds. Up to three devices are remembered; a fourth replaces the oldest. Afterwards they
reconnect on their own when the keyboard is on. Only one can be connected: to change, turn off Bluetooth on the other one.
If a device no longer connects, remove the keyboard there and pair it again.

| Key | Action |
|---|---|
| any character | types what is printed on the key, also with Shift |
| Alt + `a` `o` `u` `s` | ä ö ü ß, with Shift Ä Ö Ü |
| Alt + `e` | € (German layouts) |
| Fn + `;` `.` `,` `/` | arrow keys, with Shift to select text |
| Fn + `` ` ``, Fn + Backspace | Esc, Delete |
| Ctrl, Alt, Opt | Ctrl, Alt/Option, Command/Windows key, together with another key |
| Fn + `l` | next layout |
| Ctrl + Esc key | deep sleep, this also ends the keyboard |
| G0 | end the keyboard |

**Layout:** Bluetooth keyboards send key positions, so the layout shown on the Cardputer must match the hardware keyboard
layout set on the other device. If special characters or y/z come out wrong, change one of them:

| Layout | Set on the other device |
|---|---|
| Deutsch (Apple) | iPhone, iPad, Mac with German layout; the default with `language: de` |
| Deutsch (Android, PC) | Android, Windows, Linux with German layout |
| US | US layout; the default with `language: en`. Umlauts work on Apple devices and Android only |

The typed text is neither shown nor logged. The device sleeps after the normal timeout; the keyboard is off after waking.
