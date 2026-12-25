"""Home Assistant side of the Cardputer remote: sends lists and states to the device and runs its commands."""

from homeassistant.config_entries import ConfigEntry
from homeassistant.core import HomeAssistant

from .bridge import Bridge


async def async_setup_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    Bridge(hass, entry).async_start()
    return True


async def async_unload_entry(hass: HomeAssistant, entry: ConfigEntry) -> bool:
    return True  # everything is registered with entry.async_on_unload
