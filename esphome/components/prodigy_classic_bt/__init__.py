"""ESPHome custom component: prodigy_classic_bt

Leggett & Platt Prodigy 2.0 bed controller via Bluetooth Classic SPP.
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID

CODEOWNERS = ["@claywd"]
DEPENDENCIES = []

prodigy_classic_bt_ns = cg.esphome_ns.namespace("prodigy_classic_bt")
ProdigyClassicBT = prodigy_classic_bt_ns.class_(
    "ProdigyClassicBT", cg.Component
)

CONF_MAC_ADDRESS = "mac_address"
CONF_PIN_CODE = "pin_code"
CONF_AUTO_RECONNECT = "auto_reconnect"

CONFIG_SCHEMA = cv.Schema(
    {
        cv.GenerateID(): cv.declare_id(ProdigyClassicBT),
        cv.Required(CONF_MAC_ADDRESS): cv.string,
        cv.Optional(CONF_PIN_CODE, default="4321"): cv.string,
            cv.Optional(CONF_AUTO_RECONNECT, default=False): cv.boolean,
    }
).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)

    cg.add(var.set_mac_address(config[CONF_MAC_ADDRESS]))
    cg.add(var.set_pin_code(config[CONF_PIN_CODE]))
    cg.add(var.set_auto_reconnect(config[CONF_AUTO_RECONNECT]))
