"""What the device shows and what its commands mean, per domain. No I/O here."""

from collections.abc import Mapping
from typing import Any

from homeassistant.core import State

WORDS = {
    "en": {
        "heat": "heating", "cool": "cooling", "unavailable": "n/a", "unknown": "?",
    },
    "de": {
        "on": "an", "off": "aus", "playing": "spielt", "paused": "Pause", "idle": "bereit", "standby": "Standby",
        "locked": "zu", "unlocked": "offen", "open": "offen", "closed": "zu", "opening": "öffnet",
        "closing": "schließt", "heat": "heizen", "cool": "kühlen", "unavailable": "n. v.", "unknown": "?",
    },
}  # fmt: skip

# Hues of the palette in the firmware (COLORS in include/ui_draw.h)
COLOR_HUES = (0, 28, 46, 100, 160, 192, 222, 265, 325)
COLOR_MODES = {"hs", "rgb", "xy", "rgbw", "rgbww"}

# Keys of the Apple TV remote
TV_KEYS = {"up", "down", "left", "right", "select", "menu", "play_pause"}


def join(*fields: str) -> str:
    """One list entry for the device; ';' separates the fields."""
    return ";".join(field.replace(";", ",") for field in fields)


def entry(state: State, language: str) -> str:
    """Entry "entity_id;name;icon;state;text;value" for the favorites and the control view."""
    attr = state.attributes
    text = WORDS.get(language, WORDS["en"]).get(state.state, state.state)
    level: float | None = 0  # None: unknown, the device shows the text instead of a percentage
    match state.domain:
        case "light":
            level = round((attr.get("brightness") or 0) / 2.55)
            if state.state == "on":
                text = f"{level} %"
        case "climate":
            level = attr.get("temperature") or 0
            if (current := attr.get("current_temperature")) is not None:
                text = f"{current} °C"
                if language == "de":
                    text = text.replace(".", ",")
        case "media_player":
            volume = attr.get("volume_level")
            level = None if volume is None else round(volume * 100)
        case "cover":
            if (position := attr.get("current_position")) is not None:
                level = position
                text = f"{position} %"
        case "fan":
            level = attr.get("percentage") or 0
        case "button" | "input_button" | "scene" if state.state != "unavailable":
            text = ""  # the state is only the time of the last press
        case "sensor":
            text = f"{state.state} {attr.get('unit_of_measurement') or ''}".strip()
    icon = (attr.get("icon") or "").removeprefix("mdi:")
    return join(state.entity_id, state.name, icon, state.state, text, "" if level is None else f"{level:g}")


def detail(state: State, language: str) -> str:
    """Entry for the control view: for lights with ";color;kelvin/percent", empty if the light does not support it.

    color: position in COLOR_HUES, -1 for any other color or white; kelvin: 0 while the light shows a color.
    """
    result, attr = entry(state, language), state.attributes
    if state.domain != "light":
        return result
    modes = set(attr.get("supported_color_modes") or ())
    color = white = ""
    if modes & COLOR_MODES:
        color = "-1"
        hs = attr.get("hs_color")
        if state.state == "on" and attr.get("color_mode") in COLOR_MODES and hs and hs[1] >= 30:
            distance = [abs((hs[0] - hue + 180) % 360 - 180) for hue in COLOR_HUES]
            if min(distance) < 10:
                color = str(distance.index(min(distance)))
    if "color_temp" in modes and (span := _kelvin_range(attr)):
        kelvin = (attr.get("color_temp_kelvin") or 0) if attr.get("color_mode") == "color_temp" else 0
        percent = min(100, max(0, round((kelvin - span[0]) * 100 / (span[1] - span[0]))))
        white = f"{kelvin}/{percent}"
    return f"{result};{color};{white}" if color or white else result


def _kelvin_range(attr: Mapping[str, Any]) -> tuple[int, int] | None:
    low, high = attr.get("min_color_temp_kelvin"), attr.get("max_color_temp_kelvin")
    return (low, high) if low and high and low < high else None


def command_action(command: str, value: float, state: State) -> tuple[str, str, dict[str, Any]] | None:
    """Domain, action and data for a command from the device; None if the entity does not support it."""
    domain, attr = state.domain, state.attributes
    if command == "toggle":
        match domain:
            case "lock":
                return domain, "lock" if state.state == "unlocked" else "unlock", {}
            case "media_player":
                # A TV controlled by infrared reports nothing back: power is more useful than play there
                one_way = attr.get("assumed_state") and attr.get("volume_level") is None
                return domain, "toggle" if one_way else "media_play_pause", {}
            case "scene" | "script":
                return domain, "turn_on", {}
            case "button" | "input_button":
                return domain, "press", {}
            case "climate":
                return domain, "turn_on" if state.state == "off" else "turn_off", {}
        return "homeassistant", "toggle", {}

    if command in ("step", "nudge"):  # step: coarse (favorites list), nudge: fine (control view)
        fine, direction = command == "nudge", round(value)
        match domain:
            case "light":
                return domain, "turn_on", {"brightness_step_pct": (1 if fine else 10) * direction}
            case "climate":
                return domain, "set_temperature", {"temperature": (attr.get("temperature") or 20) + 0.5 * direction}
            case "media_player":
                if attr.get("volume_level") is None:
                    return domain, "volume_up" if direction > 0 else "volume_down", {}
                volume = attr["volume_level"] + (0.01 if fine else 0.05) * direction
                return domain, "volume_set", {"volume_level": round(min(1, max(0, volume)), 2)}
            case "cover":
                position = (attr.get("current_position") or 0) + (1 if fine else 10) * direction
                return domain, "set_cover_position", {"position": min(100, max(0, position))}
            case "fan":
                return domain, "increase_speed" if direction > 0 else "decrease_speed", {}
        return None

    if command == "set":
        percent = min(100, max(0, round(value * 100)))
        match domain:
            case "light":
                return domain, "turn_on", {"brightness_pct": percent}
            case "media_player":
                return domain, "volume_set", {"volume_level": percent / 100}
            case "cover":
                return domain, "set_cover_position", {"position": percent}
            case "fan":
                return domain, "set_percentage", {"percentage": percent}
        return None

    if domain == "light" and command == "color" and set(attr.get("supported_color_modes") or ()) & COLOR_MODES:
        return domain, "turn_on", {"hs_color": (COLOR_HUES[int(value) % len(COLOR_HUES)], 100)}
    if domain == "light" and command in ("white", "white_step") and (span := _kelvin_range(attr)):
        low, high = span
        if command == "white_step":  # from the middle if the light shows a color
            value = ((attr.get("color_temp_kelvin") or (low + high) / 2) - low) / (high - low) + 0.05 * value
        return domain, "turn_on", {"color_temp_kelvin": round(low + (high - low) * min(1, max(0, value)))}
    if domain == "remote":
        # without delay_secs Home Assistant waits 0.4 s after every key
        return (domain, "send_command", {"command": [command], "delay_secs": 0}) if command in TV_KEYS else None

    music = {"play_pause": "media_play_pause", "next": "media_next_track", "previous": "media_previous_track"}
    if domain == "media_player" and command in music:
        return domain, music[command], {}
    return None
