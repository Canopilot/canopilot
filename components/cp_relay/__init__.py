"""Relays whose contact polarity is restored before configuring the GPIO."""
from esphome import pins
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_PIN

MULTI_CONF = True
cp_relay_ns = cg.esphome_ns.namespace("cp_relay")
Relay = cp_relay_ns.class_("Relay", cg.Component)
CONFIG_SCHEMA = cv.Schema({
    cv.Required(CONF_ID): cv.declare_id(Relay),
    cv.Required("channel"): cv.int_range(min=1, max=12),
    cv.Required(CONF_PIN): pins.gpio_output_pin_schema,
    cv.Optional("default_nc", default=False): cv.boolean,
    cv.Optional("lamp", default=False): cv.boolean,
    cv.Optional("lamp_default", default=True): cv.boolean,
    cv.Optional("valve_default", default=False): cv.boolean,
    cv.Optional("write"): cv.returning_lambda,
}).extend(cv.COMPONENT_SCHEMA)


async def to_code(config):
    var = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(var, config)
    cg.add(var.set_channel(config["channel"]))
    cg.add(var.set_pin(await cg.gpio_pin_expression(config[CONF_PIN])))
    cg.add(var.set_default_nc(config["default_nc"]))
    if config["valve_default"]:
        cg.add(var.set_valve_default())
    cg.add(var.set_lamp_capable(config["lamp"]))
    if not config["lamp_default"]:
        cg.add(var.set_lamp_default(False))
    if "write" in config:
        writer = await cg.process_lambda(config["write"], [(cg.bool_, "energized")], return_type=cg.bool_)
        cg.add(var.set_writer(writer))
