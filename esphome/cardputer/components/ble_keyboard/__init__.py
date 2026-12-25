"""Bluetooth LE keyboard (HID over GATT) that is loaded only while in use, see ADR 0015."""
from esphome import automation
import esphome.codegen as cg
from esphome.components import tca8418
from esphome.components.esp32 import add_idf_sdkconfig_option, request_bluetooth, request_software_coexistence
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_ON_KEY, CONF_ON_STATE

DEPENDENCIES = ["esp32", "wifi", "tca8418"]
# NimBLE and ESPHome's Bluedroid (esp32_ble, bluetooth_proxy) cannot be in one firmware
CONFLICTS_WITH = ["esp32_ble"]

ble_keyboard_ns = cg.esphome_ns.namespace("ble_keyboard")
BleKeyboard = ble_keyboard_ns.class_("BleKeyboard", cg.Component)

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(BleKeyboard),
        cv.GenerateID(tca8418.CONF_KEYPAD_ID): cv.use_id(tca8418.TCA8418Component),
        cv.Optional(CONF_ON_STATE): automation.validate_automation(single=True),
        cv.Optional(CONF_ON_KEY): automation.validate_automation(single=True),
    }
).extend(cv.COMPONENT_SCHEMA)

SDKCONFIG = {
    "CONFIG_BT_BLUEDROID_ENABLED": False,
    "CONFIG_BT_NIMBLE_ENABLED": True,
    # one peripheral connection, nothing else
    "CONFIG_BT_NIMBLE_ROLE_CENTRAL": False,
    "CONFIG_BT_NIMBLE_ROLE_OBSERVER": False,
    "CONFIG_BT_NIMBLE_MAX_CONNECTIONS": 1,
    "CONFIG_BT_NIMBLE_50_FEATURE_SUPPORT": False,
    "CONFIG_BT_CTRL_BLE_MAX_ACT": 2,
    # pairing with LE Secure Connections only: older pairing can be cracked by listening in
    "CONFIG_BT_NIMBLE_SM_LEGACY": False,
    "CONFIG_BT_NIMBLE_SM_SC": True,
    "CONFIG_BT_NIMBLE_MAX_BONDS": 3,
    "CONFIG_BT_NIMBLE_MAX_CCCDS": 9,
    # never let the stack write to flash; ble_keyboard.cpp stores pairings, only when they change
    "CONFIG_BT_NIMBLE_NVS_PERSIST": False,
    # RAM: controller code in flash instead of IRAM, all host state on the heap and only while running
    "CONFIG_BT_CTRL_RUN_IN_FLASH_ONLY": True,
    "CONFIG_BT_NIMBLE_STATIC_TO_DYNAMIC": True,
    "CONFIG_BT_NIMBLE_MSYS_2_BLOCK_COUNT": 12,
    "CONFIG_BT_NIMBLE_TRANSPORT_ACL_FROM_LL_COUNT": 10,
    "CONFIG_BT_NIMBLE_TRANSPORT_EVT_COUNT": 15,
    "CONFIG_BT_NIMBLE_LOG_LEVEL_WARNING": True,
}


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    keypad = await cg.get_variable(config[tca8418.CONF_KEYPAD_ID])
    if hasattr(tca8418, "KEY_PUBLISHER"):  # ESPHome 2026.12 replaced the listeners
        tca8418.KEY_PUBLISHER.add(keypad, automation.parent_ref(var).on_key(tca8418.KEY, tca8418.PRESSED))
    else:
        cg.add_define("USE_BLE_KEYBOARD_LISTENER")
        await tca8418.register_listener(keypad, var)
    if CONF_ON_STATE in config:
        await automation.build_automation(var.get_state_trigger(), [], config[CONF_ON_STATE])
    if CONF_ON_KEY in config:
        await automation.build_automation(
            var.get_key_trigger(), [(cg.uint8, "x"), (cg.bool_, "pressed")], config[CONF_ON_KEY]
        )
    request_bluetooth()
    request_software_coexistence()
    for name, value in SDKCONFIG.items():
        add_idf_sdkconfig_option(name, value)
