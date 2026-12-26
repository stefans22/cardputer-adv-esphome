# 0017 Home Assistant searches, favorites are chosen in the integration

Status: accepted
Date: 2026-12-26

Replaces the labels of [0012](0012-home-assistant-integration.md) and [0014](0014-text-fields-on-tvs.md), and the last tab of
[0016](0016-keyboard-layers.md), with an exception to its arrow keys.

## Context
The device kept a list of searchable entities and searched it itself. Without PSRAM that ended at 300 entities (about 45 KB),
so a label had to select them. All entities of a larger home would need more memory than is free. Favorites came from a
second label and were sorted by name; their order could not be chosen.

## Decision
- **Home Assistant searches.** After a pause of 150 ms the device sends the event `esphome.cardputer_search` with a request
  number; the integration answers with `set_matches`: that number and the 12 best matches in the format of the favorites,
  states included. The device drops answers to anything but its last request.
- **Typing ahead:** Enter before the answer opens the best match as soon as it arrives; any other key cancels that. Without an
  answer the device says so after 5 s, and asks again when Home Assistant connects.
- **Everything is searchable** except hidden, diagnostic and configuration entities. The setup dialog narrows it down with
  "include" and "exclude", each with types (domains) and Home Assistant's target selector (entities, devices, areas, floors,
  labels). All of these are combined with "or", exclude wins. There is no "and": "switches with this label" is a
  label that only switches have.
- **The same selection is the permission:** the device controls what is searchable, plus favorites, Music Assistant players
  and the Apple TVs with such an entity. There is no extra lock for doors: whoever holds the device can open them unless they
  are excluded.
- **Up to 5 favorites** are chosen and ordered in the dialog, stored by entity ID and updated when an entity is renamed.
- **Up to three favorites are large icons** side by side. There left/right selects and up/down changes the value, because
  that is how they are arranged. Four or five are the list, with the keys of ADR 0016.
- **An Apple TV is an entity like any other.** Its control view is the remote, or the text input while a text field is open on
  it. The search lists it once, as its media player. The last tab only starts the Bluetooth keyboard again.
- **Protocol number 3**, because the device's search needs the new integration.
- **From 2.x:** the first 5 favorites by name are taken over, the search label is not. Only the minor version of the config entry
  changes and the labels stay in it, so the old integration still works after going back.

## Consequences
The remote of an Apple TV that is no favorite is reached through the search. The search needs a connection, so it does not work in the first seconds after waking. Search texts are events and end up in
Home Assistant's database for as long as the recorder keeps them. An open text field on any Apple TV that is not
excluded switches the view. The list no longer takes memory on the device, and nothing is written to flash.
