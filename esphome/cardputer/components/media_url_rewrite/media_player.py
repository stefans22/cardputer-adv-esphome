from esphome import preferences
import esphome.codegen as cg
from esphome.components import media_player, speaker
import esphome.config_validation as cv
from esphome.const import CONF_PORT

DEPENDENCIES = ["api"]
CONF_TARGET = "target"
CONF_ENABLED = "enabled"
CONF_VOLUME_SPEAKERS = "volume_speakers"
CONF_VOLUME_INITIAL = "volume_initial"
CONF_VOLUME_STEP = "volume_step"

ns = cg.esphome_ns.namespace("media_url_rewrite")
RewritingMediaPlayer = ns.class_("RewritingMediaPlayer", media_player.MediaPlayer, cg.Component)

CONFIG_SCHEMA = media_player.media_player_schema(RewritingMediaPlayer).extend(
    {
        cv.Required(CONF_TARGET): cv.use_id(media_player.MediaPlayer),
        # false: forward URLs unchanged, the player is then a plain pass-through
        cv.Optional(CONF_ENABLED, default=True): cv.boolean,
        cv.Optional(CONF_PORT, default=8123): cv.port,
        # The front player owns the volume and keeps it in RTC memory only (no flash writes on every change);
        # after a power loss it starts at volume_initial. Applied to these speakers (the target's pipelines).
        cv.Required(CONF_VOLUME_SPEAKERS): cv.ensure_list(cv.use_id(speaker.Speaker)),
        cv.Optional(CONF_VOLUME_INITIAL, default=0.5): cv.percentage,
        cv.Optional(CONF_VOLUME_STEP, default=0.05): cv.percentage,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    target = await cg.get_variable(config[CONF_TARGET])
    var = await media_player.new_media_player(config, target)
    await cg.register_component(var, config)
    cg.add(var.set_rewrite(config[CONF_ENABLED], config[CONF_PORT]))
    for spk in config[CONF_VOLUME_SPEAKERS]:
        cg.add(var.add_volume_speaker(await cg.get_variable(spk)))
    cg.add(var.set_volume_defaults(config[CONF_VOLUME_INITIAL], config[CONF_VOLUME_STEP]))
    preferences.request_rtc_storage()
