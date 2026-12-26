"""Which entities the device may find and control, and how they are ranked."""

from collections.abc import Iterable, Mapping
from typing import Any

from homeassistant.core import HomeAssistant, State
from homeassistant.helpers import entity_registry as er
from homeassistant.helpers.target import TargetSelection, async_extract_referenced_entity_ids

from .const import CONF_DOMAINS, CONF_EXCLUDE, CONF_INCLUDE, CONF_TARGET

# Domains that only show something; the others come first in the search
READ_ONLY = {
    "air_quality", "binary_sensor", "calendar", "conversation", "device_tracker", "event", "geo_location", "image",
    "person", "sensor", "stt", "sun", "tts", "wake_word", "weather", "zone",
}  # fmt: skip


class EntityFilter:
    """The entities chosen in the setup dialog, resolved for the moment: create a new one for every use.

    Types and targets are combined with "or", exclude wins over include, and an empty include means everything.
    Hidden, diagnostic and configuration entities only count when they are chosen themselves or by a label.
    """

    def __init__(self, hass: HomeAssistant, config: Mapping[str, Any]) -> None:
        self._registry = er.async_get(hass)
        include, exclude = config.get(CONF_INCLUDE) or {}, config.get(CONF_EXCLUDE) or {}
        self._include_domains = set(include.get(CONF_DOMAINS) or ())
        self._exclude_domains = set(exclude.get(CONF_DOMAINS) or ())
        include_target = TargetSelection(include.get(CONF_TARGET) or {})
        self._include = _resolve(hass, include_target, primary_only=True)
        self._exclude = _resolve(hass, TargetSelection(exclude.get(CONF_TARGET) or {}), primary_only=False)
        self._everything = not self._include_domains and not include_target.has_any_target

    def __contains__(self, entity_id: str) -> bool:
        domain = entity_id.partition(".")[0]
        if domain in self._exclude_domains or entity_id in self._exclude:
            return False
        if entity_id in self._include:
            return True
        if not self._everything and domain not in self._include_domains:
            return False
        entry = self._registry.async_get(entity_id)
        return entry is None or (entry.hidden_by is None and entry.entity_category is None)


def _resolve(hass: HomeAssistant, target: TargetSelection, primary_only: bool) -> set[str]:
    selected = async_extract_referenced_entity_ids(
        hass, target, expand_group=False, primary_entities_only=primary_only
    )
    return selected.referenced | selected.indirectly_referenced


def _word_rank(name: str, entity_id: str, word: str) -> int | None:
    """0: name starts with it, 1: a word in the name does, 2: name contains it, 3: entity ID does (3+ characters)."""
    if name.startswith(word):
        return 0
    if any(separator + word in name for separator in " -_("):
        return 1
    if word in name:
        return 2
    return 3 if len(word) >= 3 and word in entity_id else None  # shorter is too vague


def search(states: Iterable[State], text: str, limit: int) -> list[State]:
    """Best matches first. Like Home Assistant's search every word must match, in any order ("liv la")."""
    words = text.lower().split()
    if not words:
        return []
    found = []
    for state in states:
        name = state.name.lower()
        ranks = [_word_rank(name, state.entity_id, word) for word in words]
        if None in ranks:
            continue
        rank = max(ranks)
        # what can be switched comes before sensors, unless it matches only somewhere inside
        found.append(((rank >= 2, state.domain in READ_ONLY, rank, name, state.entity_id), state))
    return [state for _, state in sorted(found, key=lambda item: item[0])[:limit]]
