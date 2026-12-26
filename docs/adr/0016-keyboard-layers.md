# 0016 Keyboard layers, and only Space switches

Status: accepted, arrow keys in the favorites and the last tab changed by [0017](0017-search-in-home-assistant.md)
Date: 2026-12-25

Supersedes [0008](0008-controls.md).

## Context
Views were added one after the other and their keys contradicted each other: volume was left/right in the favorites and
up/down in the music view, Esc needed Fn in some views, digits switched favorites (in the music view even unseen, until
v2.2.1), and the NAV/abc label did not react to modifiers. Tests on the device also showed switching by accident.

## Decision
- **Layers as printed:** Fn (red), normal (white), Shift (blue). Every view puts one on top; keys without a function there
  fall through to the normal layer. Text input for sentences and passwords has the normal layer on top, everything else
  Fn. The search has Fn on top as well: letters fall through, and names hardly need `; , . /`.
- **Exceptions:** Backspace stays Backspace unless Fn is held, although Del is printed in red. A shifted character
  without a function does nothing instead of falling through.
- **Modifiers** work while held, or tapped (under 0.4 s) for the next key; a second tap or 5 s end that.
- **Only Space switches.** Enter and digits open or confirm. On the Apple TV remote Enter is the select button.
  Digits set values in the control view, but only 0.5 s after it opened.
- **Arrows:** up/down selects, left/right changes a value, in every view.
- **G0** leads to the favorites from everywhere, held for 1 s it is the emergency stop. **Opt** is the talk key. Recording
  starts at once, but the view changes only after 0.3 s; a shorter tap is discarded. Recording ends after 60 s at the
  latest, in case the keyboard's release event gets lost.
- **Status LED** green while the microphone runs, like Opt on the display. ADR 0008 avoided green because the charge LED
  is green when the battery is full; that is a separate LED, and matching the talk key matters more.
- **No Ctrl shortcuts.** Ctrl, Alt and Opt are modifiers only for a Bluetooth device. Deep sleep comes from the timeout.
- **Last tab:** Apple TV and Bluetooth keyboard. The Apple TV remote uses `remote.send_command`; it turns into the text
  input while a text field is open (ADR 0014).
- **Protocol number unchanged:** `set_tvs` and the extra fields in `set_detail` are optional on both sides.

## Consequences
Switching a favorite takes two keys (digit, Space) or one if it is already selected. There is no key for deep sleep; the
device does not sleep while charging. The entity "Talk key" now reports Opt.
