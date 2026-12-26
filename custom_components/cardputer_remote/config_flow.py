"""Setup dialog: which ESPHome device, which favorites, what the search finds."""

from typing import Any

import voluptuous as vol

from homeassistant.config_entries import ConfigFlow, ConfigFlowResult
from homeassistant.const import CONF_DEVICE_ID
from homeassistant.core import HomeAssistant
from homeassistant.data_entry_flow import section
from homeassistant.helpers import device_registry as dr
from homeassistant.helpers.selector import (
    DeviceSelector,
    DeviceSelectorConfig,
    EntitySelector,
    EntitySelectorConfig,
    SelectOptionDict,
    SelectSelector,
    SelectSelectorConfig,
    SelectSelectorMode,
    TargetSelector,
)
from homeassistant.helpers.translation import async_get_translations

from .const import CONF_DOMAINS, CONF_EXCLUDE, CONF_FAVORITES, CONF_INCLUDE, CONF_TARGET, DOMAIN, MAX_FAVORITES


async def _fields(hass: HomeAssistant, current: dict[str, Any]) -> dict[vol.Marker, Any]:
    # Types that exist here, and chosen ones that are gone for now, with Home Assistant's own names
    domains = {state.domain for state in hass.states.async_all()}
    for side in (CONF_INCLUDE, CONF_EXCLUDE):
        domains |= set(current.get(side, {}).get(CONF_DOMAINS, ()))
    titles = await async_get_translations(hass, hass.config.language, "title", domains)
    options = [SelectOptionDict(value=d, label=titles.get(f"component.{d}.title", d)) for d in domains]
    options.sort(key=lambda option: option["label"].lower())
    types = SelectSelector(SelectSelectorConfig(options=options, multiple=True, mode=SelectSelectorMode.DROPDOWN))
    side_schema = vol.Schema({vol.Optional(CONF_DOMAINS): types, vol.Optional(CONF_TARGET): TargetSelector()})
    return {
        vol.Optional(CONF_FAVORITES): EntitySelector(EntitySelectorConfig(multiple=True, reorder=True)),
        vol.Required(CONF_INCLUDE): section(side_schema, {"collapsed": not any(current.get(CONF_INCLUDE, {}).values())}),
        vol.Required(CONF_EXCLUDE): section(side_schema, {"collapsed": not any(current.get(CONF_EXCLUDE, {}).values())}),
    }


def _errors(user_input: dict[str, Any]) -> dict[str, str]:
    return {CONF_FAVORITES: "too_many_favorites"} if len(user_input.get(CONF_FAVORITES, ())) > MAX_FAVORITES else {}


class CardputerConfigFlow(ConfigFlow, domain=DOMAIN):
    VERSION = 1
    MINOR_VERSION = 2

    async def async_step_user(self, user_input: dict[str, Any] | None = None) -> ConfigFlowResult:
        errors: dict[str, str] = {}
        if user_input is not None:
            device_id = user_input[CONF_DEVICE_ID]
            await self.async_set_unique_id(device_id)
            self._abort_if_unique_id_configured()
            if not (errors := _errors(user_input)):
                device = dr.async_get(self.hass).async_get(device_id)
                title = (device and (device.name_by_user or device.name)) or "Cardputer Remote"
                return self.async_create_entry(title=title, data=user_input)
        device_selector = DeviceSelector(DeviceSelectorConfig(filter={"integration": "esphome"}))
        schema = vol.Schema({vol.Required(CONF_DEVICE_ID): device_selector, **await _fields(self.hass, user_input or {})})
        return self.async_show_form(
            step_id="user", data_schema=self.add_suggested_values_to_schema(schema, user_input), errors=errors
        )

    async def async_step_reconfigure(self, user_input: dict[str, Any] | None = None) -> ConfigFlowResult:
        entry = self._get_reconfigure_entry()
        errors: dict[str, str] = {}
        if user_input is not None and not (errors := _errors(user_input)):
            # an emptied field is missing in the input
            return self.async_update_reload_and_abort(entry, data_updates={CONF_FAVORITES: [], **user_input})
        current = dict(entry.data) if user_input is None else user_input
        schema = vol.Schema(await _fields(self.hass, current))
        return self.async_show_form(
            step_id="reconfigure", data_schema=self.add_suggested_values_to_schema(schema, current), errors=errors
        )
