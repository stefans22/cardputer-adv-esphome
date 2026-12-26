"""Home Assistant side of the Cardputer remote: sends lists and states to the device and runs its commands."""

from homeassistant.config_entries import ConfigEntry
from homeassistant.const import CONF_DEVICE_ID
from homeassistant.core import HomeAssistant
from homeassistant.helpers import device_registry as dr, entity_registry as er

from .bridge import Bridge
from .const import CONF_FAVORITES, MAX_FAVORITES, TITLES


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    Bridge(hass, entry).async_start()
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    return True  # everything is registered with entry.async_on_unload


async def async_migrate_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    """Only the minor version changes, so that older versions still work after going back."""
    # 1.1 (2.x) chose favorites and searchable entities by label. The first favorites stay, everything becomes searchable.
    # The labels stay in the data for going back.
    if entry.version == 1 and entry.minor_version < 2:
        labelled = er.async_entries_for_label(er.async_get(hass), entry.data.get("favorites_label", ""))
        labelled.sort(key=lambda e: ((e.name or e.original_name or e.entity_id).lower(), e.entity_id))
        favorites = [e.entity_id for e in labelled[:MAX_FAVORITES]]
        hass.config_entries.async_update_entry(entry, data={**entry.data, CONF_FAVORITES: favorites}, minor_version=2)
    # 1.2 was called like the device, unless the user gave it another name
    if entry.version == 1 and entry.minor_version < 3:
        device = dr.async_get(hass).async_get(entry.data[CONF_DEVICE_ID])
        names = {"Cardputer Remote", device and device.name, device and device.name_by_user}
        title = TITLES.get(hass.config.language, TITLES["en"]) if entry.title in names else entry.title
        hass.config_entries.async_update_entry(entry, title=title, minor_version=3)
    return True
