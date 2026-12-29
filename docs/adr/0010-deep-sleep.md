# 0010 Deep sleep with wake-up on keys

Status: accepted
Date: 2026-12-22

## Context
Staying connected with Wi-Fi power save drains the battery in about two days. Deep sleep lowers the idle current to
well below a milliamp but turns waking into a reboot of a few seconds.

## Decision
- Deep sleep after `sleep_timeout_min` minutes (default 10) without a key, G0 or voice activity, never during playback, a voice request or an OTA update; a "Stay awake" switch disables it. (Until ADR 0016 Ctrl + Esc slept at once.)
- Wake-up on any key and on G0 through ext1 (`ANY_LOW`) on GPIO11 and GPIO0, both RTC pins on the ESP32-S3. GPIO11 is
  the TCA8418 interrupt with a 3.3 kΩ pull-up on the board; the keyboard controller stays powered in deep sleep.
  The wake-up is set in a lambda because ESPHome cannot share the keyboard's interrupt pin with `deep_sleep`.
- Before sleeping: stop audio, backlight and LED off, ES8311 and BMI270 into power-down via I²C, hold the backlight
  pin (GPIO38, no RTC pin) low. The display controller gets a hardware reset, which leaves the ST7789 in sleep-in
  mode, and its reset and chip-select pins are held high.
- Motion only turns on the display; it cannot wake from deep sleep (interrupt pins not connected) and does not delay
  sleep, so carrying the device in a pocket does not keep it awake.
- Home Assistant actions to the device use `continue_on_error`, the device is offline while asleep.
- Lists survive the sleep in RTC memory (favorites with states, players, the search list if it fits in 6 KB), so the
  dashboard shows them right after waking until Home Assistant sends fresh ones. Boot counter and Wi-Fi data also
  use RTC storage: every wake-up is a boot, and flash must not be written per boot.

## Consequences
The first key after sleeping only wakes the device. A measured night (12 h, 3.917 V to 3.845 V, about 11 % of the
charge) came to 13 to 16 mA instead of well below 1 mA. Per schematic, two loads cannot be switched by firmware: the
NS4150B amplifier (CTRL pulled up, only the headphone detection pulls it low; 3 mA quiescent) and the SY7088 5 V boost
for Grove and EXT (EN on the battery rail). Most of the rest was the ST7789, which kept running without a sleep
command; it now sleeps. "Last sleep" and "Wake-up cause" report each sleep to Home Assistant.
