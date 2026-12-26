# 0014 Text fields on TVs

Status: accepted, labels changed by [0017](0017-search-in-home-assistant.md)
Date: 2026-12-25

## Context
Typing on a TV with its remote is slow, the Cardputer has a keyboard. Home Assistant has no general interface for text
fields: the Apple TV integration offers `apple_tv.set_keyboard_text` and a "keyboard focused" sensor, Android TV Remote
sends text through `remote.send_command`. The text may be a password, and Home Assistant's recorder stores every event
in the database for 10 days by default, including the data of action calls.

## Decision
- **Interface:** independent of the TV's brand. `set_text_field` (entity, name) tells the device which field is open,
  the event `esphome.cardputer_text` announces typed text, `take_text` fetches it, `set_text_result` reports success or
  the error. Only Apple TV is implemented, in `Bridge._keyboards` and `Bridge._on_text`.
- **Permission:** an Apple TV takes part once one of its entities has the favorites or the search label.
- **Whole text on Enter:** the text replaces the content of the field. One action per text instead of one per key, and
  a correction is just sent again.
- **No text in logs or database:** the device returns the text only as the response to `take_text`, because responses
  are not events. The integration calls the handler of `apple_tv.set_keyboard_text` directly, because a normal action
  call fires an event with its data. The firmware does not log keys in this view.
- **No interruption:** the view opens by itself only from the favorites and the music view, otherwise it is an extra
  tab (since ADR 0016 the last tab, and the remote switches as well). If the field closes while there is unsent text, the view stays, so that the next keys do not toggle favorites.
- **Protocol number unchanged:** old firmware lacks `set_text_field` and is left alone, an old integration never sends
  it.

## Consequences
Works for every app that uses the tvOS keyboard. Calling the handler directly skips the action's schema and relies on
`Service.job`; `tests/test_ha_integration.py` covers it with a stand-in for the Apple TV action.
