"""Link between Home Assistant and one Cardputer (docs/adr/0012).

The device fires esphome.cardputer_* events, Home Assistant answers with the device's ESPHome actions.
"""

import asyncio
from collections.abc import Iterable
import logging
from typing import Any

import voluptuous as vol

from homeassistant.config_entries import ConfigEntry
from homeassistant.const import CONF_DEVICE_ID
from homeassistant.core import CALLBACK_TYPE, Event, EventStateChangedData, HomeAssistant, ServiceCall, State, callback
from homeassistant.exceptions import HomeAssistantError
from homeassistant.helpers import device_registry as dr, entity_registry as er, issue_registry as ir
from homeassistant.helpers.debounce import Debouncer
from homeassistant.helpers.event import async_track_state_change_event
from homeassistant.helpers.start import async_at_started
from homeassistant.util import dt as dt_util

from .const import CONF_FAVORITES_LABEL, CONF_SEARCH_LABEL, DOMAIN, PROTOCOL
from .entries import command_action, detail, entry as format_entry, join

_LOGGER = logging.getLogger(__name__)

# limits of the firmware (include/ui_state.h)
MAX_FAVORITES = 9
MAX_ENTITIES = 300


class Bridge:
    def __init__(self, hass: HomeAssistant, entry: ConfigEntry) -> None:
        self.hass = hass
        self.entry = entry
        self.online = False  # a compatible device has said hello and no message to it has failed since
        self.language = "en"
        self.player = ""  # shown in the music or control view
        self.entity = ""  # opened in the control view
        self._sent: dict[str, Any] = {}  # last content per action, to send only changes
        self._command_lock = asyncio.Lock()  # one after the other: steps start from the current state
        self._unwatch: CALLBACK_TYPE | None = None
        # merge changes that arrive in quick succession
        self._favorites_changed = Debouncer(
            hass, _LOGGER, cooldown=0.2, immediate=False, function=self._send_favorites
        )
        self._lists_changed = Debouncer(hass, _LOGGER, cooldown=1, immediate=False, function=self._send_lists)

    @callback
    def async_start(self) -> None:
        on_unload = self.entry.async_on_unload
        for name, handler in {
            "hello": self._on_hello,
            "active": self._on_active,
            "command": self._on_command,
            "question": self._on_question,
            "text": self._on_text,
        }.items():
            on_unload(
                self.hass.bus.async_listen(f"esphome.cardputer_{name}", handler, event_filter=self._from_device)
            )
        on_unload(self.hass.bus.async_listen(er.EVENT_ENTITY_REGISTRY_UPDATED, self._on_registry_updated))
        # The device says hello when it connects; ask again once all entities are loaded, and after a reload
        on_unload(async_at_started(self.hass, self._request_hello))
        on_unload(self._stop)

    @callback
    def _stop(self) -> None:
        self.online = False
        self._favorites_changed.async_shutdown()
        self._lists_changed.async_shutdown()
        if self._unwatch:
            self._unwatch()
        for issue in ("firmware", "old_package"):
            ir.async_delete_issue(self.hass, DOMAIN, f"{issue}_{self.entry.entry_id}")

    # ---------- From the device ----------

    @callback
    def _from_device(self, data: dict[str, Any]) -> bool:
        return data.get("device_id") == self.entry.data[CONF_DEVICE_ID]

    async def _on_hello(self, event: Event) -> None:
        protocol = int(event.data.get("protocol", 1))  # 1.x firmware sends none
        self._set_issue(
            "firmware", protocol != PROTOCOL, "firmware_too_old" if protocol < PROTOCOL else "firmware_too_new"
        )
        self.online = protocol == PROTOCOL
        if not self.online:
            return
        # The 1.x package would answer the same hello and overwrite the lists
        self._set_issue("old_package", self.hass.services.has_service("script", "cardputer_command"), "old_package")
        self.language = event.data.get("language", "en")
        self._sent.clear()
        self._set_active(event)
        await self._send_lists()
        await self._send_now_playing()
        await self._send_detail()

    async def _on_active(self, event: Event) -> None:
        self._set_active(event)
        await self._send_now_playing()
        await self._send_detail()

    async def _on_command(self, event: Event) -> None:
        async with self._command_lock:
            entity_id, command = event.data["entity"], event.data["command"]
            state = self.hass.states.get(entity_id)
            if state is None or entity_id not in self._allowed():
                _LOGGER.warning("Ignored %s for %s: it has none of the labels for the remote", command, entity_id)
                return
            action = command_action(command, float(event.data["value"]), state)
            if action is None:
                return
            domain, name, data = action
            try:
                await self.hass.services.async_call(
                    domain, name, {"entity_id": entity_id, **data}, blocking=True, context=event.context
                )
            except (HomeAssistantError, vol.Invalid) as err:
                _LOGGER.warning("%s for %s failed: %s", command, entity_id, err)

    async def _on_question(self, event: Event) -> None:
        error = False
        try:
            result = await self.hass.services.async_call(
                "conversation",
                "process",
                {"text": event.data["text"]},
                blocking=True,
                return_response=True,
                context=event.context,
            )
            answer = result["response"].get("speech", {}).get("plain", {}).get("speech") or ""
        except (HomeAssistantError, vol.Invalid) as err:
            answer, error = str(err), True
        await self._send("set_answer", {"answer": answer, "error": error})

    async def _on_text(self, event: Event) -> None:
        """Text for the open text field, possibly a password.

        Home Assistant stores events and the data of action calls in its database. So the event only announces the
        text, the device returns it as the response to take_text, and the Apple TV action runs without its event.
        """
        error = ""
        try:
            if (config_entry_id := self._keyboards().get(event.data["entity"])) is None:
                raise HomeAssistantError(f"{event.data['entity']} has none of the labels for the remote")
            if not (action := self._esphome_action("take_text")):
                return
            response = await self.hass.services.async_call(
                "esphome", action, {}, blocking=True, return_response=True, context=event.context
            )
            name = "set_keyboard_text"
            if not (service := self.hass.services.async_services_for_domain("apple_tv").get(name)):
                raise HomeAssistantError(f"apple_tv.{name} not found")
            data = {"config_entry_id": config_entry_id, "text": response["text"]}
            await service.job.target(ServiceCall(self.hass, "apple_tv", name, data, event.context))
        except HomeAssistantError as err:
            error = str(err)
            _LOGGER.warning("Text for %s not delivered: %s", event.data["entity"], err)
        await self._send("set_text_result", {"error": error})

    # ---------- Changes in Home Assistant ----------

    @callback
    def _on_registry_updated(self, event: Event[er.EventEntityRegistryUpdatedData]) -> None:
        data = event.data
        if data["action"] != "update" or data["changes"].keys() & {"labels", "name", "entity_id"}:
            self._lists_changed.async_schedule_call()

    async def _on_state_changed(self, event: Event[EventStateChangedData]) -> None:
        entity_id = event.data["entity_id"]
        if entity_id in self._labelled(CONF_FAVORITES_LABEL):
            self._favorites_changed.async_schedule_call()
        if entity_id == self.player:
            await self._send_now_playing()
        if entity_id == self.entity:
            await self._send_detail()
        if entity_id in self._keyboards():
            await self._send_text_field()

    # ---------- To the device ----------

    async def _request_hello(self, _hass: HomeAssistant) -> None:
        await self._send("hello", {})

    async def _send_lists(self) -> None:
        self._watch()
        await self._send_favorites()
        players = [join(s.entity_id, s.name) for s in self._states(self._players())]
        await self._send_changed("set_players", {"items": players})
        searchable = self._states(self._labelled(CONF_SEARCH_LABEL) | self._labelled(CONF_FAVORITES_LABEL))
        entities = [join(s.entity_id, s.name, s.domain) for s in searchable[:MAX_ENTITIES]]
        await self._send_changed("set_entities", {"items": entities})
        tvs = [join(s.entity_id, s.name, player) for player, s in self._tvs()]
        await self._send_changed("set_tvs", {"items": tvs}, optional=True)
        await self._send_text_field()

    async def _send_favorites(self) -> None:
        favorites = self._states(self._labelled(CONF_FAVORITES_LABEL))[:MAX_FAVORITES]
        await self._send_changed("set_favorites", {"items": [format_entry(s, self.language) for s in favorites]})

    async def _send_detail(self) -> None:
        if state := self.hass.states.get(self.entity):
            await self._send_changed("set_detail", {"item": detail(state, self.language)})

    async def _send_text_field(self) -> None:
        """The text field that is open on a TV; the one opened last if there are several, empty if there is none."""
        keyboards = self._keyboards()
        focused = [state for state in self._states(keyboards) if state.state == "on"]
        data = {"entity": "", "name": ""}
        if focused:
            entity_id = max(focused, key=lambda state: state.last_changed).entity_id
            config_entry = self.hass.config_entries.async_get_entry(keyboards[entity_id])
            data = {"entity": entity_id, "name": config_entry.title if config_entry else entity_id}
        await self._send_changed("set_text_field", data, optional=True)

    async def _send_now_playing(self) -> None:
        if not (state := self.hass.states.get(self.player)):
            return
        attr = state.attributes
        updated_at = attr.get("media_position_updated_at")
        data = {
            "player": state.entity_id,
            "play_state": state.state,
            "title": attr.get("media_title") or "",
            "artist": attr.get("media_artist") or "",
            "album": attr.get("media_album_name") or "",
            "position": attr.get("media_position") or 0,
            "duration": attr.get("media_duration") or 0,
            "volume": attr.get("volume_level") or 0,
        }
        key = (*data.values(), updated_at)
        if state.state == "playing" and updated_at:  # Home Assistant only updates the position on changes
            data["position"] += (dt_util.utcnow() - updated_at).total_seconds()
        await self._send_changed("set_now_playing", data, key)

    async def _send_changed(self, action: str, data: dict[str, Any], key: Any = None, optional: bool = False) -> None:
        """optional: older firmware does not have this action and works without."""
        if optional and not self.hass.services.has_service("esphome", self._esphome_action(action) or ""):
            return
        key = key or data
        if self.online and self._sent.get(action) != key:
            self._sent[action] = key
            await self._send(action, data)

    async def _send(self, action: str, data: dict[str, Any]) -> None:
        if (name := self._esphome_action(action)) is None:
            return
        try:
            await self.hass.services.async_call("esphome", name, data, blocking=True)
        except HomeAssistantError as err:
            self.online = False  # probably asleep; it says hello when it is back
            _LOGGER.debug("%s not delivered: %s", action, err)

    # ---------- Helpers ----------

    def _esphome_action(self, action: str) -> str | None:
        """Name of a device action; the device is looked up every time because it can be renamed."""
        if device := dr.async_get(self.hass).async_get(self.entry.data[CONF_DEVICE_ID]):
            if entry := self.hass.config_entries.async_get_entry(device.config_entry_id):
                if name := entry.data.get("device_name"):
                    return f"{name.replace('-', '_')}_{action}"
        return None

    def _labelled(self, conf_label: str) -> set[str]:
        entries = er.async_entries_for_label(er.async_get(self.hass), self.entry.data[conf_label])
        return {entry.entity_id for entry in entries}

    def _players(self) -> set[str]:
        return {
            entry.entity_id
            for entry in er.async_get(self.hass).entities.values()
            if entry.platform == "music_assistant" and entry.domain == "media_player"
        }

    def _keyboards(self) -> dict[str, str]:
        """Sensors for an open text field and their config entry, of every Apple TV with a labelled entity."""
        return {
            e.entity_id: e.config_entry_id
            for e in self._apple_tv_entries()
            if e.translation_key == "keyboard_focused" and e.config_entry_id
        }

    def _apple_tv_entries(self) -> list[er.RegistryEntry]:
        """All entities of every Apple TV with a labelled entity."""
        labelled = self._labelled(CONF_FAVORITES_LABEL) | self._labelled(CONF_SEARCH_LABEL)
        entries = [e for e in er.async_get(self.hass).entities.values() if e.platform == "apple_tv"]
        allowed = {e.config_entry_id for e in entries if e.entity_id in labelled}
        return [e for e in entries if e.config_entry_id in allowed]

    def _tvs(self) -> list[tuple[str, State]]:
        """Media player and state of the remote of these Apple TVs."""
        entries = self._apple_tv_entries()
        players = {e.config_entry_id: e.entity_id for e in entries if e.domain == "media_player"}
        remotes = {e.entity_id: e.config_entry_id for e in entries if e.domain == "remote"}
        return [(players.get(remotes[s.entity_id], ""), s) for s in self._states(remotes)]

    def _allowed(self) -> set[str]:
        """The device may only see and control these."""
        remotes = {state.entity_id for _, state in self._tvs()}
        return self._labelled(CONF_FAVORITES_LABEL) | self._labelled(CONF_SEARCH_LABEL) | self._players() | remotes

    def _states(self, entity_ids: Iterable[str]) -> list[State]:
        states = [state for entity_id in entity_ids if (state := self.hass.states.get(entity_id))]
        return sorted(states, key=lambda state: (state.name.lower(), state.entity_id))

    @callback
    def _set_active(self, event: Event) -> None:
        allowed = self._allowed()
        player, entity = event.data.get("player", ""), event.data.get("entity", "")
        self.player = player if player in allowed else ""
        self.entity = entity if entity in allowed else ""
        # the device starts with an empty view after every change
        self._sent.pop("set_now_playing", None)
        self._sent.pop("set_detail", None)
        self._watch()

    @callback
    def _watch(self) -> None:
        if self._unwatch:
            self._unwatch()
        watched = self._labelled(CONF_FAVORITES_LABEL) | {self.player, self.entity} - {""} | set(self._keyboards())
        self._unwatch = async_track_state_change_event(self.hass, watched, self._on_state_changed)

    @callback
    def _set_issue(self, name: str, active: bool, translation_key: str) -> None:
        issue_id = f"{name}_{self.entry.entry_id}"
        if not active:
            ir.async_delete_issue(self.hass, DOMAIN, issue_id)
            return
        ir.async_create_issue(
            self.hass,
            DOMAIN,
            issue_id,
            is_fixable=False,
            severity=ir.IssueSeverity.WARNING,
            learn_more_url="https://github.com/stefans22/cardputer-adv-esphome/blob/main/docs/setup.md#5-updating",
            translation_key=translation_key,
            translation_placeholders={"name": self.entry.title},
        )
