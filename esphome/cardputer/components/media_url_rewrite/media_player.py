import esphome.codegen as cg
from esphome.components import media_player
import esphome.config_validation as cv
from esphome.const import CONF_PORT

DEPENDENCIES = ["api"]
CONF_TARGET = "target"
CONF_ENABLED = "enabled"

ns = cg.esphome_ns.namespace("media_url_rewrite")
RewritingMediaPlayer = ns.class_("RewritingMediaPlayer", media_player.MediaPlayer, cg.Component)

CONFIG_SCHEMA = media_player.media_player_schema(RewritingMediaPlayer).extend(
    {
        cv.Required(CONF_TARGET): cv.use_id(media_player.MediaPlayer),
        # false: forward URLs unchanged, the player is then a plain pass-through
        cv.Optional(CONF_ENABLED, default=True): cv.boolean,
        cv.Optional(CONF_PORT, default=8123): cv.port,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    target = await cg.get_variable(config[CONF_TARGET])
    var = await media_player.new_media_player(config, target)
    await cg.register_component(var, config)
    cg.add(var.set_rewrite(config[CONF_ENABLED], config[CONF_PORT]))
