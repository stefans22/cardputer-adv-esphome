"""Home Assistant side of the Cardputer remote: sends lists and states to the device and runs its commands."""

from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant
from homeassistant.helpers import entity_registry as er

from .bridge import Bridge
from .const import CONF_FAVORITES, MAX_FAVORITES


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    Bridge(hass, entry).async_start()
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    return True  # everything is registered with entry.async_on_unload


async def async_migrate_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """1.1 (2.x) chose favorites and searchable entities by label.

    The first favorites stay, everything becomes searchable. The labels stay in the data, and only the minor version
    changes, so that 2.x still works after going back.
    """
    if entry.version == 1 and entry.minor_version < 2:
        labelled = er.async_entries_for_label(er.async_get(hass), entry.data.get("favorites_label", ""))
        labelled.sort(key=lambda e: ((e.name or e.original_name or e.entity_id).lower(), e.entity_id))
        favorites = [e.entity_id for e in labelled[:MAX_FAVORITES]]
        hass.config_entries.async_update_entry(entry, data={**entry.data, CONF_FAVORITES: favorites}, minor_version=2)
    return True
