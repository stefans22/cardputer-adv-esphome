"""Runs the integration in a real Home Assistant core, with a simulated ESPHome device.

Run: ha-python tests/test_ha_integration.py   (inside nix develop)
Not covered: the real ESPHome integration and the device; the fake below accepts the same actions.
"""

import asyncio
from datetime import timedelta
import json
from pathlib import Path
import re
import sys
import tempfile
from types import MappingProxyType

from homeassistant import bootstrap, loader
from homeassistant.config_entries import ConfigEntries, ConfigEntry, ConfigEntryState
from homeassistant.const import MATCH_ALL
from homeassistant.core import CoreState, HomeAssistant, State, SupportsResponse
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import device_registry as dr, entity_registry as er, issue_registry as ir, label_registry as lr
from homeassistant.util import dt as dt_util

ROOT = Path(__file__).resolve().parent.parent
DOMAIN = "cardputer_remote"
PREFIX = "cardputer_remote_"  # ESPHome name cardputer-remote


def check_files():
    base = ROOT / "custom_components" / DOMAIN
    protocol = re.search(r"^PROTOCOL = (\d+)", (base / "const.py").read_text(), re.M)[1]
    bridge = (ROOT / "esphome/cardputer/packages/ha_bridge.yaml").read_text()
    assert f'protocol: "{protocol}"' in bridge, "protocol differs between firmware and integration"

    def keys(node):
        return {k: keys(v) for k, v in node.items()} if isinstance(node, dict) else None

    en, de = (json.loads((base / "translations" / f"{lang}.json").read_text()) for lang in ("en", "de"))
    assert keys(en) == keys(de), "translations differ"


def check_entries():
    from custom_components.cardputer_remote.entries import command_action, detail, entry

    light = State("light.a", "on", {"friendly_name": "A;B", "brightness": 204, "icon": "mdi:lamp"})
    climate = State("climate.a", "heat", {"friendly_name": "C", "temperature": 21.5, "current_temperature": 20.8})
    cover = State("cover.a", "open", {"friendly_name": "R", "current_position": 95})
    player = State("media_player.a", "playing", {"friendly_name": "P", "volume_level": 0.98})
    ir_tv = State("media_player.tv", "on", {"friendly_name": "TV", "assumed_state": True})
    lock = State("lock.a", "locked", {"friendly_name": "L"})
    for state, language, expected in [
        (light, "en", "light.a;A,B;lamp;on;80 %;80"),
        (State("light.a", "off", {"brightness": None}), "de", "light.a;a;;off;aus;0"),
        (climate, "en", "climate.a;C;;heat;20.8 °C;21.5"),
        (climate, "de", "climate.a;C;;heat;20,8 °C;21.5"),
        (State("climate.a", "off", {}), "en", "climate.a;a;;off;off;0"),
        (cover, "en", "cover.a;R;;open;95 %;95"),
        (player, "de", "media_player.a;P;;playing;spielt;98"),
        (ir_tv, "de", "media_player.tv;TV;;on;an;"),
        (State("button.a", "2026-12-25T12:00:00+00:00"), "en", "button.a;a;;2026-12-25T12:00:00+00:00;;0"),
        (State("button.a", "unavailable"), "en", "button.a;a;;unavailable;n/a;0"),
        (lock, "de", "lock.a;L;;locked;zu;0"),
        (State("sensor.a", "5", {"unit_of_measurement": "W"}), "en", "sensor.a;a;;5;5 W;0"),
        (State("switch.a", "unavailable", {}), "en", "switch.a;a;;unavailable;n/a;0"),
    ]:
        assert entry(state, language) == expected, entry(state, language)
    modes = {"supported_color_modes": ["color_temp", "hs"], "min_color_temp_kelvin": 2000, "max_color_temp_kelvin": 6000}
    red = State("light.c", "on", {"brightness": 255, "color_mode": "hs", "hs_color": (355, 90), **modes})
    warm = State("light.c", "on", {"brightness": 255, "color_mode": "color_temp", "hs_color": (30, 60),
                                   "color_temp_kelvin": 3000, **modes})
    remote = State("remote.tv", "on")
    for state, expected in [
        (red, "light.c;c;;on;100 %;100;0;0/0"),
        (warm, "light.c;c;;on;100 %;100;-1;3000/25"),
        (State("light.c", "off", {"color_mode": None, "hs_color": None, "color_temp_kelvin": None, **modes}),
         "light.c;c;;off;off;0;-1;0/0"),
        (State("light.c", "on", {"brightness": 255, "supported_color_modes": ["brightness"]}), "light.c;c;;on;100 %;100"),
        (lock, "lock.a;L;;locked;locked;0"),
    ]:
        assert detail(state, "en") == expected, detail(state, "en")
    for command, value, state, expected in [
        ("color", 2, red, ("light", "turn_on", {"hs_color": (46, 100)})),
        ("color", 2, light, None),
        ("white", 0.5, red, ("light", "turn_on", {"color_temp_kelvin": 4000})),
        ("white_step", 1, warm, ("light", "turn_on", {"color_temp_kelvin": 3200})),
        ("white_step", -1, red, ("light", "turn_on", {"color_temp_kelvin": 3800})),
        ("white", 0.5, light, None),
        ("up", 0, remote, ("remote", "send_command", {"command": ["up"], "delay_secs": 0})),
        ("turn_off", 0, remote, None),
        ("toggle", 0, light, ("homeassistant", "toggle", {})),
        ("toggle", 0, lock, ("lock", "unlock", {})),
        ("toggle", 0, climate, ("climate", "turn_off", {})),
        ("toggle", 0, State("scene.a", "unknown"), ("scene", "turn_on", {})),
        ("step", -1, light, ("light", "turn_on", {"brightness_step_pct": -10})),
        ("nudge", 1, light, ("light", "turn_on", {"brightness_step_pct": 1})),
        ("step", 1, climate, ("climate", "set_temperature", {"temperature": 22.0})),
        ("step", 1, cover, ("cover", "set_cover_position", {"position": 100})),
        ("step", 1, player, ("media_player", "volume_set", {"volume_level": 1})),
        ("toggle", 0, player, ("media_player", "media_play_pause", {})),
        ("toggle", 0, ir_tv, ("media_player", "toggle", {})),
        ("step", 1, ir_tv, ("media_player", "volume_up", {})),
        ("nudge", -1, ir_tv, ("media_player", "volume_down", {})),
        ("set", 0.3, light, ("light", "turn_on", {"brightness_pct": 30})),
        ("set", 0.3, lock, None),
        ("next", 0, player, ("media_player", "media_next_track", {})),
        ("next", 0, light, None),
    ]:
        assert command_action(command, value, state) == expected, (command, command_action(command, value, state))


class Device:
    """The firmware's API actions; records the calls."""

    def __init__(self, hass):
        self.hass, self.calls, self.asleep = hass, [], False
        for action in ("hello", "set_favorites", "set_players", "set_entities", "set_detail", "set_now_playing", "set_answer",
                       "set_tvs", "set_text_field", "set_text_result"):
            hass.services.async_register("esphome", PREFIX + action, self.call)

        hass.services.async_register("esphome", PREFIX + "take_text", self.take_text,
                                     supports_response=SupportsResponse.OPTIONAL)

    async def take_text(self, call):
        return {"text": self.typed}

    async def call(self, call):
        if self.asleep:
            raise HomeAssistantError("not connected")
        self.calls.append((call.service.removeprefix(PREFIX), dict(call.data)))

    def fire(self, event, **data):
        self.hass.bus.async_fire(f"esphome.cardputer_{event}", {"device_id": self.id, **data})

    async def taken(self, wait=0.0):
        await asyncio.sleep(wait)
        await self.hass.async_block_till_done()
        calls, self.calls = self.calls, []
        return calls


async def check_bridge(config_dir):
    hass = HomeAssistant(config_dir)
    loader.async_setup(hass)
    hass.config_entries = ConfigEntries(hass, {})
    await bootstrap.async_load_base_functionality(hass)
    hass.set_state(CoreState.running)

    esphome = ConfigEntry(
        domain="esphome", data={"device_name": "cardputer-remote"}, title="Cardputer", version=1, minor_version=1,
        source="user", unique_id="x", options={}, discovery_keys=MappingProxyType({}), subentries_data=(),
        state=ConfigEntryState.LOADED,
    )
    hass.config_entries._entries[esphome.entry_id] = esphome
    device = Device(hass)
    device.id = dr.async_get(hass).async_get_or_create(
        config_entry_id=esphome.entry_id, identifiers={("esphome", "x")}, name="Cardputer Remote"
    ).id

    labels, entities = lr.async_get(hass), er.async_get(hass)
    favorite = labels.async_create("cardputer_favorite").label_id
    search = labels.async_create("Search").label_id

    def add(entity_id, name, state, platform="test", label=None, **attributes):
        domain, object_id = entity_id.split(".")
        entities.async_get_or_create(domain, platform, object_id, suggested_object_id=object_id)
        if label:
            entities.async_update_entity(entity_id, labels={label})
        hass.states.async_set(entity_id, state, {"friendly_name": name, **attributes})

    for i in range(10):
        add(f"light.l{i}", f"Light {i}", "on", label=favorite, brightness=204)
    add("switch.coffee", "coffee", "off", label=search)
    add("switch.secret", "Secret", "off")
    add("media_player.kitchen", "Kitchen", "playing", "music_assistant", volume_level=0.3, media_title="Song",
        media_position=10, media_position_updated_at=dt_util.utcnow() - timedelta(seconds=5))

    actions = []

    async def record(call):
        actions.append((f"{call.domain}.{call.service}", dict(call.data)))

    hass.services.async_register("homeassistant", "toggle", record)

    async def process(call):
        if call.data["text"] == "fail":
            raise HomeAssistantError("agent failed")
        return {"response": {"speech": {"plain": {"speech": "Answer to " + call.data["text"]}}}}

    hass.services.async_register("conversation", "process", process, supports_response=SupportsResponse.OPTIONAL)

    # setup dialog: existing default label is preselected, a second setup is refused
    flow = hass.config_entries.flow
    form = await flow.async_init(DOMAIN, context={"source": "user"})
    assert form["type"] == "form", form
    defaults = {str(key): key.default() for key in form["data_schema"].schema if callable(key.default)}
    assert defaults == {"favorites_label": favorite}, defaults
    user_input = {"device_id": device.id, "favorites_label": favorite, "search_label": search}
    result = await flow.async_configure(form["flow_id"], user_input)
    assert result["type"] == "create_entry" and result["title"] == "Cardputer Remote", result
    entry = result["result"]
    await hass.async_block_till_done()
    assert entry.state is ConfigEntryState.LOADED
    assert await device.taken() == [("hello", {})]  # asks a connected device
    form = await flow.async_init(DOMAIN, context={"source": "user"})
    assert (await flow.async_configure(form["flow_id"], user_input))["reason"] == "already_configured"

    # old or newer firmware: a hint and no messages
    issues = ir.async_get(hass)
    for data, key in [({}, "firmware_too_old"), ({"protocol": "99"}, "firmware_too_new")]:
        device.fire("hello", **data)
        assert await device.taken() == []
        assert issues.async_get_issue(DOMAIN, f"firmware_{entry.entry_id}").translation_key == key

    hello = {"protocol": "2", "language": "de", "player": "media_player.kitchen", "entity": ""}
    device.fire("hello", **hello)
    calls = await device.taken()
    assert not issues.issues.get((DOMAIN, f"firmware_{entry.entry_id}"))
    assert [name for name, _ in calls] == ["set_favorites", "set_players", "set_entities", "set_tvs", "set_text_field",
                                          "set_now_playing"], calls
    sent = dict(calls)
    assert len(sent["set_favorites"]["items"]) == 9 and sent["set_favorites"]["items"][0] == "light.l0;Light 0;;on;80 %;80"
    assert sent["set_text_field"] == {"entity": "", "name": ""}
    assert sent["set_players"]["items"] == ["media_player.kitchen;Kitchen"]
    assert len(sent["set_entities"]["items"]) == 11 and sent["set_entities"]["items"][0] == "switch.coffee;coffee;switch"
    assert sent["set_now_playing"]["title"] == "Song" and 15 <= sent["set_now_playing"]["position"] < 17

    # another ESPHome device is ignored
    hass.bus.async_fire("esphome.cardputer_hello", {"device_id": "other", **hello})
    assert await device.taken() == []

    # states: merged, only on relevant changes
    hass.states.async_set("light.l0", "off", {"friendly_name": "Light 0"})
    hass.states.async_set("light.l1", "off", {"friendly_name": "Light 1"})
    calls = await device.taken(0.3)
    assert [name for name, _ in calls] == ["set_favorites"] and calls[0][1]["items"][1] == "light.l1;Light 1;;off;aus;0"
    hass.states.async_set("light.l0", "off", {"friendly_name": "Light 0", "irrelevant": 1})
    assert await device.taken(0.3) == []

    # opened from the search
    device.fire("active", player="media_player.kitchen", entity="switch.coffee")
    assert ("set_detail", {"item": "switch.coffee;coffee;;off;aus;0"}) in await device.taken()
    hass.states.async_set("switch.coffee", "on", {"friendly_name": "coffee"})
    assert await device.taken() == [("set_detail", {"item": "switch.coffee;coffee;;on;an;0"})]
    device.fire("active", player="", entity="switch.secret")
    assert await device.taken() == []

    # commands: only for labelled entities and players
    device.fire("command", command="toggle", entity="switch.coffee", value="0.000000")
    device.fire("command", command="toggle", entity="switch.secret", value="0.000000")
    await device.taken()
    assert actions == [("homeassistant.toggle", {"entity_id": "switch.coffee"})], actions

    # typed questions
    device.fire("question", text="hi")
    assert await device.taken() == [("set_answer", {"answer": "Answer to hi", "error": False})]
    device.fire("question", text="fail")
    assert await device.taken() == [("set_answer", {"answer": "agent failed", "error": True})]

    # new label on an entity
    entities.async_update_entity("switch.secret", labels={search})
    calls = await device.taken(1.2)
    assert [name for name, _ in calls] == ["set_entities"] and len(calls[0][1]["items"]) == 12, calls

    # text field on an Apple TV: only with a label, and the text never shows up in an event (the recorder stores them)
    apple_tv = ConfigEntry(
        domain="apple_tv", data={}, title="Living room TV", version=1, minor_version=1, source="user", unique_id="tv",
        options={}, discovery_keys=MappingProxyType({}), subentries_data=(), state=ConfigEntryState.LOADED,
    )
    hass.config_entries._entries[apple_tv.entry_id] = apple_tv
    keyboard = entities.async_get_or_create(
        "binary_sensor", "apple_tv", "tv", suggested_object_id="tv_keyboard", config_entry=apple_tv,
        translation_key="keyboard_focused",
    ).entity_id
    tv = entities.async_get_or_create("media_player", "apple_tv", "tv", suggested_object_id="tv", config_entry=apple_tv)
    texts, events = [], []

    async def set_keyboard_text(call):
        if call.data["text"] == "fail":
            raise HomeAssistantError("not focused")
        texts.append(dict(call.data))

    hass.services.async_register("apple_tv", "set_keyboard_text", set_keyboard_text)
    stop_listening = hass.bus.async_listen(MATCH_ALL, lambda event: events.append(repr(event.data)))
    hass.states.async_set(keyboard, "on")
    assert await device.taken(0.3) == []
    device.typed = "s3cret"
    device.fire("text", entity=keyboard)
    calls = await device.taken()
    assert [name for name, _ in calls] == ["set_text_result"] and calls[0][1]["error"] and texts == [], calls
    entities.async_update_entity(tv.entity_id, labels={search})
    remote = entities.async_get_or_create("remote", "apple_tv", "tv", suggested_object_id="tv", config_entry=apple_tv)
    hass.states.async_set(remote.entity_id, "on", {"friendly_name": "Living room"})
    calls = await device.taken(1.2)
    assert ("set_text_field", {"entity": keyboard, "name": "Living room TV"}) in calls
    assert ("set_tvs", {"items": ["remote.tv;Living room;media_player.tv"]}) in calls, calls
    hass.services.async_register("remote", "send_command", record)
    actions.clear()
    device.fire("command", command="select", entity="remote.tv", value="0.000000")
    await device.taken()
    assert actions == [("remote.send_command", {"entity_id": "remote.tv", "command": ["select"], "delay_secs": 0})], actions
    device.fire("text", entity=keyboard)
    assert await device.taken() == [("set_text_result", {"error": ""})]
    assert texts == [{"config_entry_id": apple_tv.entry_id, "text": "s3cret"}], texts
    device.typed = "fail"
    device.fire("text", entity=keyboard)
    assert await device.taken() == [("set_text_result", {"error": "not focused"})]
    assert events and not any("s3cret" in event for event in events)
    stop_listening()
    hass.states.async_set(keyboard, "off")
    assert await device.taken() == [("set_text_field", {"entity": "", "name": ""})]

    # firmware without text fields and remote keeps working
    hass.services.async_remove("esphome", PREFIX + "set_tvs")
    hass.services.async_remove("esphome", PREFIX + "set_text_field")
    hass.states.async_set(keyboard, "on")
    assert await device.taken() == []
    hass.services.async_register("esphome", PREFIX + "set_text_field", device.call)
    hass.states.async_set(keyboard, "off")
    await device.taken()

    # asleep: no errors; after waking everything is sent again
    device.asleep = True
    hass.states.async_set("light.l0", "on", {"friendly_name": "Light 0"})
    await device.taken(0.3)
    device.asleep = False
    hass.states.async_set("light.l0", "off", {"friendly_name": "Light 0"})
    assert await device.taken(0.3) == []
    device.fire("hello", **hello)
    assert len(await device.taken()) == 5  # without set_tvs

    # 1.x package still active
    hass.services.async_register("script", "cardputer_command", record)
    device.fire("hello", **hello)
    await device.taken()
    assert issues.async_get_issue(DOMAIN, f"old_package_{entry.entry_id}")

    # other labels: reload, and the hint disappears with the package
    hass.services.async_remove("script", "cardputer_command")
    form = await flow.async_init(DOMAIN, context={"source": "reconfigure", "entry_id": entry.entry_id})
    result = await flow.async_configure(form["flow_id"], {"favorites_label": search, "search_label": search})
    assert result["reason"] == "reconfigure_successful", result
    assert await device.taken(0.1) == [("hello", {})]
    assert not issues.async_get_issue(DOMAIN, f"old_package_{entry.entry_id}")
    device.fire("hello", **hello)
    assert len(dict(await device.taken())["set_favorites"]["items"]) == 2

    # removed: silence
    assert await hass.config_entries.async_unload(entry.entry_id)
    device.fire("hello", **hello)
    hass.states.async_set("switch.coffee", "off", {"friendly_name": "coffee"})
    assert await device.taken(0.3) == []
    await hass.async_stop(force=True)


if __name__ == "__main__":
    check_files()
    with tempfile.TemporaryDirectory() as config_dir:
        (Path(config_dir) / "custom_components").symlink_to(ROOT / "custom_components")
        sys.path.insert(0, config_dir)
        check_entries()
        asyncio.run(check_bridge(config_dir))
    print("ha_integration: all tests passed")
