"""Renders the Jinja templates of the HA package with test data (without Home Assistant).

Run: python3 tests/test_ha_templates.py   (inside nix develop; needs jinja2 and pyyaml)
The HA functions (expand, label_entities, states ...) are imitated here, so this does not replace a test in HA.
"""

import ast
from pathlib import Path
import re

import jinja2
import yaml

ROOT = Path(__file__).resolve().parent.parent / "homeassistant"
TEMPLATES = ROOT / "custom_templates"


class St:  # HA state object
    def __init__(self, entity_id, name, state, **attributes):
        self.entity_id, self.name, self.state, self.attributes = entity_id, name, state, attributes
        self.domain = entity_id.split(".")[0]


ENTITIES = [
    St("light.wz", "Wohnzimmer", "on", brightness=204, icon="mdi:ceiling-light"),
    St("climate.bad", "Bad;Heizung", "heat", temperature=21.5, current_temperature=20.8),
    St("lock.tuer", "Haustür", "locked"),
    St("cover.rollo", "Rollo", "open", current_position=40),
    St("media_player.k", "Küche", "playing", volume_level=0.35),
    St("light.aus", "Aus", "off", brightness=None),
    St("media_player.a", "Arbeitszimmer", "idle"),
    St("switch.kaffee", "Kaffee", "off"),
]
LABELS = {
    "cardputer_favorite": ["light.wz", "climate.bad", "lock.tuer", "cover.rollo", "media_player.k", "light.aus"],
    "cardputer": ["switch.kaffee", "light.wz"],
}
SENSORS = {  # text sensors of the device
    "sensor.cardputer_remote_active_player": "media_player.k",
    "sensor.cardputer_remote_active_entity": "cover.rollo",
    "sensor.cardputer_remote_settings": "en;cardputer_favorite;cardputer",
}


def expand(ids):
    ids = [ids] if isinstance(ids, str) else list(ids)
    return [e for e in ENTITIES if e.entity_id in ids]


def make_env(language):
    sensors = dict(SENSORS)
    sensors["sensor.cardputer_remote_settings"] = f"{language};cardputer_favorite;cardputer"
    env = jinja2.Environment(loader=jinja2.FileSystemLoader(TEMPLATES))
    env.tests["match"] = lambda value, pattern: re.match(pattern, value) is not None
    env.globals.update(
        label_entities=lambda label: LABELS.get(label, []),
        expand=expand,
        integration_entities=lambda integration: ["media_player.k", "sensor.x", "media_player.a"],
        states=lambda entity_id: sensors.get(entity_id, "unknown"),
    )
    return env


config = yaml.safe_load((ROOT / "packages" / "cardputer_remote.yaml").read_text())
automations = {a["id"]: a for a in config["automation"]}


def render(env, automation_id, field="items"):
    automation = automations[automation_id]
    variables = {k: env.from_string(v).render() for k, v in automation.get("variables", {}).items()}
    data = next(a["data"] for a in automation["actions"] if "data" in a)
    return env.from_string(data[field]).render(**variables)


en, de = make_env("en"), make_env("de")

favorites = ast.literal_eval(render(en, "cardputer_remote_favorites"))
assert favorites == [  # sorted by name, ';' in names replaced, state words, value per domain
    "light.aus;Aus;;off;off;0.0",
    "climate.bad;Bad,Heizung;;heat;20.8 °C;21.5",
    "lock.tuer;Haustür;;locked;locked;0",
    "media_player.k;Küche;;playing;playing;35.0",
    "cover.rollo;Rollo;;open;40 %;40",
    "light.wz;Wohnzimmer;ceiling-light;on;80 %;80.0",
], favorites

favorites_de = ast.literal_eval(render(de, "cardputer_remote_favorites"))
assert favorites_de[0] == "light.aus;Aus;;off;aus;0.0", favorites_de
assert favorites_de[1] == "climate.bad;Bad,Heizung;;heat;20,8 °C;21.5", favorites_de  # decimal comma

players = ast.literal_eval(render(en, "cardputer_remote_players"))
assert players == ["media_player.a;Arbeitszimmer", "media_player.k;Küche"], players

entities = ast.literal_eval(render(en, "cardputer_remote_entities"))
assert len(entities) == 7 and "switch.kaffee;Kaffee;switch" in entities, entities  # label + favorites, no duplicates

detail = render(en, "cardputer_remote_detail", "item")
assert detail == "cover.rollo;Rollo;;open;40 %;40", detail

now_playing_player = render(en, "cardputer_remote_now_playing", "player")
assert now_playing_player == "media_player.k", now_playing_player

# device offline: settings unavailable -> no labels, empty lists instead of errors
offline = make_env("en")
offline.globals["states"] = lambda entity_id: "unavailable"
assert ast.literal_eval(render(offline, "cardputer_remote_favorites")) == []

print("ha_templates: all tests passed")
