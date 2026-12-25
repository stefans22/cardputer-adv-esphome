# 0015 Bluetooth keyboard with NimBLE, loaded on demand

Status: accepted
Date: 2026-12-25

## Context
Tablets and phones without a Home Assistant integration need a real keyboard. The ESP32-S3 has Bluetooth LE only, so it
has to be HID over GATT, which ESPHome does not offer. Without PSRAM, Bluetooth must not take memory from audio, it has
to be removable without a reboot, and its pairings must not wear out the flash.

Memory taken permanently, with Bluetooth compiled in but off (from the build, 341 KB in total):

| Firmware | Static RAM | Difference |
|---|---|---|
| without Bluetooth | 119.8 KB | |
| NimBLE, this component | 126.0 KB | +6.1 KB |
| ESPHome's `esp32_ble` + `esp32_ble_server` (Bluedroid, its defaults) | 150.3 KB | +30.4 KB |

Part of the difference is controller code that this component moves to flash; Bluedroid could do that too.

## Decision
- Own component `ble_keyboard` with NimBLE. `start()` loads controller and host, `stop()` ends both with ESP-IDF's
  `nimble_port_stop()` and `nimble_port_deinit()`. `BT_NIMBLE_STATIC_TO_DYNAMIC` puts the host's state on the heap and
  `BT_CTRL_RUN_IN_FLASH_ONLY` the controller's code in flash.
- Never together with audio: starting stops playback and voice, the player refuses to play, G0 ends the keyboard.
- Wi-Fi stays connected through ESP-IDF's software coexistence, which needs the Wi-Fi power save that is already on.
- Pairing with LE Secure Connections and a code that the other side shows and the user types here. The other way round
  fails on Android: when a keyboard shows a code, Android does not ask for it but uses one of its own. Without a code
  anyone nearby could connect while the keyboard waits and receive what is typed.
- NimBLE's flash storage is off. The component keeps up to three pairings in one ESPHome preference (0.4 KB) that is
  compared before writing: one or two writes when a device is paired, none when it connects or while typing.
- Only the US layout: HID has no characters, only key positions, and the Cardputer has US keys, so every key types what is
  printed on it. German layouts were built and dropped after the first test: a setting that must match the other device.
  Umlauts are typed as Alt + u (dead diaeresis) and the letter, which Apple devices and Android's default layout know.

## Consequences
- **No BLE proxy:** ESPHome's `bluetooth_proxy` needs Bluedroid, and ESP-IDF builds only one of the two stacks
  (`CONFLICTS_WITH`). The proxy, once planned as the last stage, was dropped in favour of this keyboard.
- The other device must use a US layout for this keyboard.
- Only one device is connected at a time, and the first remembered one in range gets the connection.
- Modifier keys are sent only together with another key; tapping them before it works, too (ADR 0016).
- Controller code in flash stalls during flash erases; OTA updates therefore end the keyboard first.
- Tested with Android 16: pairing, reconnecting, playback afterwards. Free heap was 149 KB with the keyboard on and
  returned to 197 KB after each use without falling over several rounds. The largest free block was not recorded.
