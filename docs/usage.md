# Usage

Only **Space** switches things on and off. **Enter** (printed "ok") and the digits open or confirm. The line at the bottom
shows which keys work right now, in the colors printed on the keys.

## Layers

The colored field in the bottom left corner shows which layer of the keyboard is on top:

| Field | Color | Meaning |
|---|---|---|
| fn | red | arrows, Esc and Del work directly; all other keys keep their normal meaning |
| abc | white | normal characters |
| Aa | blue | capital letters and the blue characters |
| opt | green | listening |
| ctrl, alt | grey | only for a Bluetooth device |

Every view puts the layer on top that it needs: abc in Assist, text fields and the Bluetooth keyboard, fn everywhere
else. **Fn** and **Aa** (Shift) bring up their layer by hand: hold the key, or tap it once for the next key. A second tap or five
seconds without a key end that.

## Connection to Home Assistant

While everything is connected, the status bar shows the name of the tab or device. Otherwise a text takes its place:

| Text | Color | Meaning |
|---|---|---|
| Connecting ... | amber | waking up (up to 15 seconds), or Home Assistant is still sending the current states |
| HA offline | red | Wi-Fi works, but Home Assistant is not connected |
| No Wi-Fi | red | no Wi-Fi |

The strength of the Wi-Fi signal is a sensor in Home Assistant.

After waking up, the favorites appear at once with their states from before the sleep. Until Home Assistant has confirmed
them, the states are amber as well. If they stay amber, the integration is missing or does not match the firmware
([setup](setup.md)). A connection that breaks without notice (e.g. Home Assistant loses power) can take
a few minutes to show; lost Wi-Fi shows at once.

## Tabs

The dots on the left of the status bar stand for the five tabs, the name of the current one is in the middle. **Tab**
goes to the next one, **Aa + Tab** to the previous one. The control view, the Apple TV remote and text fields show icon and
name of the device there instead, the music tab the name of the player, Assist what it is doing (listening, thinking,
answering).

| Tab | On top |
|---|---|
| Favorites (with the control view) | fn |
| Search | fn |
| Assist (green while listening) | abc |
| Music | fn |
| Keyboard (Bluetooth) | fn, abc for typing |

## Everywhere

| Key | Action |
|---|---|
| G0 | back to the favorites; also ends the Bluetooth keyboard |
| hold G0 for a second | emergency stop: playback, spoken answer, speaker and microphone off |
| hold Opt | talk to Assist; releasing ends the recording. Playback pauses until the answer. A short tap does nothing. |
| Esc | one step back; discards unfinished text |
| a letter outside of input fields | opens the search with it |
| any key or G0 while asleep | wake up; Wi-Fi and Home Assistant take a few seconds, the key itself has no effect |
| pick up or tap | display on (motion sensor) |
| any key while the display is dark | only wakes the display (the key has no effect); G0 and Opt work at once |

Unfinished text in Assist and in a text field stays when you leave with G0 or Tab, until deep sleep.

## Deep sleep

After `sleep_timeout_min` minutes (default 10) without a key, G0 or voice activity the device goes to deep sleep,
never during playback, a voice request or while charging. Motion only turns the display on; it neither wakes the device from deep
sleep nor delays it. The "Stay awake" switch in Home Assistant disables deep sleep, e.g. for updates.

Two diagnostic sensors show how the last sleep went: "Last sleep" is its length in minutes, "Wake-up cause" what
started the device (`keyboard`, `G0`, `power on`, `restart`, `brownout`, `crash` or `other`). Home Assistant keeps
showing the device as available while it sleeps, so these two and the battery curve are the way to tell sleep from
idling.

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

- RGB LED on the ESP module: **green** (half brightness) while the microphone runs, **blue** (dimmed) while sound
  plays, otherwise off.
- Charge LED (hardware, not controlled by the firmware): yellow while charging, green when full. It is a separate LED and stays on,
  the green of the microphone ends with the recording.

## Favorites

![Favorites as icons](images/icons.png) ![Favorites as a list](images/favorites.png)

Up to three favorites are shown as large icons, four or five as a list. They are chosen in Home Assistant (see
[Setup](setup.md#3-home-assistant)).

| Key | Action |
|---|---|
| `1`–`5`, Enter | open the control view |
| Space | switch the selected favorite: on/off, play/pause, lock, run a scene, script or button |
| list: up, down; icons: left, right | selection |
| list: left, right; icons: up, down | coarse −/+ on the selected favorite (light 10 %, heating 0.5 °C, volume 5 %, cover 10 %) |

## Control view (from favorites or search)

![Control view](images/light-color.png)

| Key | Action |
|---|---|
| Space | switch, as in the favorites |
| left, right | fine −/+ (1 %, heating 0.5 °C, white 5 %), next color |
| `1`–`9`, `0` | set value to 10–90 % or 100 % (light, volume, cover, fan); in the color row one of the nine colors |
| up, down | row: brightness, color, white. Only what the light supports is shown. |
| `[` `]` | media player: previous/next track |
| Esc, Backspace | back to favorites or to the search |

Digits only work half a second after the view has opened, so pressing a favorite's digit twice changes nothing.

## Infrared

Televisions set up with an infrared integration (see [Setup](setup.md#6-infrared-television)) are normal entities. Point
the infrared LED of the Cardputer at the television.

| Entity | Key | Action |
|---|---|---|
| media player | left, right | volume down/up, one step per press |
| media player | Space | power |
| button | Space | send this button |

- The television reports nothing back. LG and Samsung have separate codes for on and off and Home Assistant always
  assumes "on", so the media player only turns them off; use the "Power" button to turn them on.
- It needs Wi-Fi and Home Assistant, and works only while the Cardputer is awake: automations cannot send through it
  during deep sleep.

## Search

| Key | Action |
|---|---|
| typing | like Home Assistant's search: words separated by spaces must all match, in any order (`liv la` finds "Living room lamp"); each word matches a name start, word start or substring, from 3 characters also the entity_id; the type (light, switch ...) is shown on the right |
| right at the end | accept the grey suggestion |
| left, right | text cursor |
| up, down | select a match |
| Enter | open the match in the control view, Space switches it there. You don't have to wait for the matches: the best one opens as soon as it is there. |
| Fn + Enter | send the search text to Assist |

Home Assistant searches and sends the 12 best matches; what can be switched comes before sensors. So the search needs a
connection: right after waking it takes a few seconds until the first matches appear.

Space always types a space here. The characters `;` `,` `.` `/` and `` ` `` are arrows and Esc; search for another part of the name.

## Assist

The input field is at the bottom; above it is one history of spoken and typed questions (grey, indented) and
answers (white), at most 8 entries. Every question stands on its own; there is no conversation memory.

| Key | Action |
|---|---|
| Enter | send the question to the conversation agent |
| hold Opt | talk |
| Fn + `,` `/` | text cursor left/right |
| Fn + `;` `.` | earlier typed questions (the last 10, not kept across reboots) |
| Fn + Shift + `;` `.` | scroll the history |

## Music

| Key | Action |
|---|---|
| Space | play/pause |
| left, right | quieter/louder |
| `1`–`9`, `0` | volume 10–90 % or 100 % |
| up, down | previous/next player, wrapping |
| `[` `]` | previous/next track |
| Enter | player picker (up, down, Enter accepts, Esc closes) |
| Esc | back to favorites |

## Apple TV

![Apple TV remote](images/tv.png)

An Apple TV is an entity like any other: open it from the favorites or the search, and its control view is this remote. In the
search it appears once, as its media player.

| Key | Action |
|---|---|
| arrows, Enter | move and select on the Apple TV |
| Backspace | back ("Menu") |
| Space | play/pause |
| a letter | opens the text field again, if there is one |
| Esc | leave the remote |

### Text fields

![Text](images/text.png)

When a text field opens on an Apple TV, the favorites, the music view, the keyboard tab and the remote of this Apple TV switch
to this view, and back again when it closes. All other views stay as they are; opening the Apple TV then leads to the text
field as well. If there is unsent text, the view stays open until Esc.

| Key | Action |
|---|---|
| Enter | send the text; it replaces what is in the field on the TV |
| Fn + `,` `/` | text cursor left/right |
| Fn + Esc | back, the text is discarded. A letter on the remote opens the text field again. |

The text stays after sending, for corrections. At most 64 characters, without umlauts. It is visible on the display,
but neither the device log nor Home Assistant's database gets it.

## Bluetooth keyboard

![Bluetooth keyboard](images/keyboard.png)

For tablets, phones and computers without Home Assistant. Enter in the last tab stops playback on the device and
starts Bluetooth, **G0** ends it and frees the memory again. Meanwhile there is no push-to-talk and no playback; Home Assistant stays connected.

**Pairing (once per device):** press Enter in the last tab, choose "Cardputer Remote" in the Bluetooth settings of the other device, then
type the code it shows on the Cardputer and press Enter, within 30 seconds. Up to three devices are remembered; a fourth replaces the oldest. Afterwards they
reconnect on their own when the keyboard is on. Only one can be connected: to change, turn off Bluetooth on the other one.
If a device no longer connects, remove the keyboard there and pair it again.

| Key | Action |
|---|---|
| any character | types what is printed on the key, also with Shift |
| Alt + `a` `o` `u` `s` | ä ö ü ß, with Shift Ä Ö Ü (see below) |
| Fn + `;` `.` `,` `/` | arrow keys, with Shift to select text |
| Fn + `` ` ``, Fn + Backspace | Esc, Delete |
| Ctrl, Alt, Opt | Ctrl, Alt/Option, Command/Windows key: hold them or tap them before the other key |
| G0 | end the keyboard |

**Layout on the other device: US.** Bluetooth keyboards send key positions, so this makes every key type what is printed on
it. If y and z are swapped, the other device uses a German layout for this keyboard:

- **Android:** the settings for physical keyboards, usually under System > Languages & input. Umlauts need the "Default"
  layout; with "English (US)" Alt + `a` types only `a`.
- **iPhone, iPad:** Settings > General > Keyboard > Hardware Keyboard (only visible while connected): "U.S.".
- **Windows, Linux:** US layout; umlauts do not work there.

The typed text is neither shown nor logged. The device sleeps after the normal timeout; the keyboard is off after waking.
