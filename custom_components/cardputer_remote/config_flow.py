"""Setup dialog: which ESPHome device, which labels."""

from typing import Any

import voluptuous as vol

from homeassistant.config_entries import ConfigFlow, ConfigFlowResult
from homeassistant.const import CONF_DEVICE_ID
from homeassistant.core import HomeAssistant
from homeassistant.helpers import device_registry as dr, label_registry as lr
from homeassistant.helpers.selector import DeviceSelector, DeviceSelectorConfig, LabelSelector

from .const import CONF_FAVORITES_LABEL, CONF_SEARCH_LABEL, DOMAIN

# preselected if these labels exist (the defaults of the 1.x firmware)
DEFAULT_LABELS = {CONF_FAVORITES_LABEL: "cardputer_favorite", CONF_SEARCH_LABEL: "cardputer"}


def _label_fields(hass: HomeAssistant, current: dict[str, Any]) -> dict[vol.Marker, Any]:
    labels = lr.async_get(hass)
    fields: dict[vol.Marker, Any] = {}
    for key, default in DEFAULT_LABELS.items():
        value = current.get(key, default)
        fields[vol.Required(key, default=value if labels.async_get_label(value) else vol.UNDEFINED)] = LabelSelector()
    return fields


class CardputerConfigFlow(ConfigFlow, domain=DOMAIN):
    VERSION = 1

    async def async_step_user(self, user_input: dict[str, Any] | None = None) -> ConfigFlowResult:
        if user_input is not None:
            device_id = user_input[CONF_DEVICE_ID]
            await self.async_set_unique_id(device_id)
            self._abort_if_unique_id_configured()
            device = dr.async_get(self.hass).async_get(device_id)
            title = (device and (device.name_by_user or device.name)) or "Cardputer Remote"
            return self.async_create_entry(title=title, data=user_input)
        device_selector = DeviceSelector(DeviceSelectorConfig(filter={"integration": "esphome"}))
        return self.async_show_form(
            step_id="user",
            data_schema=vol.Schema({vol.Required(CONF_DEVICE_ID): device_selector, **_label_fields(self.hass, {})}),
        )

    async def async_step_reconfigure(self, user_input: dict[str, Any] | None = None) -> ConfigFlowResult:
        entry = self._get_reconfigure_entry()
        if user_input is not None:
            return self.async_update_reload_and_abort(entry, data_updates=user_input)
        return self.async_show_form(
            step_id="reconfigure", data_schema=vol.Schema(_label_fields(self.hass, dict(entry.data)))
        )
