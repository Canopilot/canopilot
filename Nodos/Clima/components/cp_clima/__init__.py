"""Fixed Clima catalog. Drivers are selected at boot, entities at first valid sample.

ESPHome 2026.8.2: reserve entity capacity via CORE but defer App registration.
This is intentionally separate from sensor.register_sensor (which exposes absent
entities). Covered by the generated-code check and target compilation.
"""
import esphome.codegen as cg
import esphome.config_validation as cv
from esphome import pins
from esphome.core import CORE
from esphome.cpp_helpers import set_setup_priority
from esphome.components import binary_sensor, button, i2c, output, sensor, text_sensor, uart
from esphome.const import CONF_ID, CONF_ADDRESS, CONF_I2C_ID, CONF_NAME, CONF_PIN, CONF_UART_ID, DEVICE_CLASS_GAS, ENTITY_CATEGORY_CONFIG, ENTITY_CATEGORY_DIAGNOSTIC

DEPENDENCIES = ["i2c", "uart"]
AUTO_LOAD = ["sensor", "binary_sensor", "output", "sht3xd", "sht4x", "aht10", "htu21d", "bme280_i2c", "bme280_base", "bh1750", "sensirion_common",
             "bmp280_i2c", "bmp280_base", "scd4x", "scd30", "mhz19", "senseair", "button", "text_sensor"]
ns = cg.esphome_ns.namespace("cp_clima")
Clima = ns.class_("Clima", cg.Component)
PresentFilter = ns.class_("PresentFilter", sensor.Filter)
CalibButton = ns.class_("CalibButton", button.Button)
Family = cg.global_ns.namespace("clima").enum("Family", is_class=True)
CoFamily = cg.global_ns.namespace("co2").enum("Family", is_class=True)
MHZ19Range = cg.esphome_ns.namespace("mhz19").enum("MHZ19DetectionRange")

DRIVERS = {
    "sht3x": cg.esphome_ns.namespace("sht3xd").class_("SHT3XDComponent", cg.PollingComponent),
    "sht4x": cg.esphome_ns.namespace("sht4x").class_("SHT4XComponent", cg.PollingComponent),
    "ahtx": cg.esphome_ns.namespace("aht10").class_("AHT10Component", cg.PollingComponent),
    "ht21": cg.esphome_ns.namespace("htu21d").class_("HTU21DComponent", cg.PollingComponent),
    "bme280": cg.esphome_ns.namespace("bme280_i2c").class_("BME280I2CComponent", cg.PollingComponent),
    "bh1750": cg.esphome_ns.namespace("bh1750").class_("BH1750Sensor", cg.PollingComponent, sensor.Sensor),
    "dht": ns.class_("AdaptiveDht", cg.PollingComponent),
    "bmp280": cg.esphome_ns.namespace("bmp280_i2c").class_("BMP280I2CComponent", cg.PollingComponent),
    "scd4x": cg.esphome_ns.namespace("scd4x").class_("SCD4XComponent", cg.PollingComponent),
    "scd30": cg.esphome_ns.namespace("scd30").class_("SCD30Component", cg.Component),
    "mhz19": cg.esphome_ns.namespace("mhz19").class_("MHZ19Component", cg.PollingComponent),
    "s8": cg.esphome_ns.namespace("senseair").class_("SenseAirComponent", cg.PollingComponent),
}
FAMILIES = {"sht3x":"SHT3X", "sht4x":"SHT4X", "ahtx":"AHT10", "ht21":"HT21", "bme280":"BME280", "bh1750":"BH1750",
            "bmp280":"BMP280"}
CO2_FAMILIES = {"scd4x":"SCD4X", "scd30":"SCD30", "mhz19":"MHZ19", "s8":"S8"}
UART_KINDS = ("mhz19", "s8")
INTERVALS = {"dht":"5s", "bmp280":"10s", "scd4x":"5s", "mhz19":"5s", "s8":"5s"}
KIND_CHANNELS = {"bh1750":["illuminance"], "bmp280":["temperature","pressure"], "scd4x":["co2"], "scd30":["co2"],
                 "mhz19":["co2"], "s8":["co2"]}
CHANNELS = {
    "temperature": ("Temperatura", "°C", "temperature"),
    "humidity": ("Humedad", "%", "humidity"),
    "pressure": ("Presion", "hPa", "pressure"),
    "illuminance": ("Luz", "lx", "illuminance"),
    "co2": ("CO2", "ppm", "carbon_dioxide"),
}

DHT_PINS = [4, 16, 17]

def make_catalog(dht_pins=DHT_PINS):
    result = []
    for kind, addresses in [("sht3x",[0x44,0x45]), ("sht4x",[0x44,0x45,0x46]),
                            ("ahtx",[0x38]), ("ht21",[0x40]), ("bme280",[0x76,0x77]), ("bh1750",[0x23,0x5C]),
                            ("bmp280",[0x76,0x77]), ("scd4x",[0x62]), ("scd30",[0x61])]:
        for address in addresses:
            result.append({"kind":kind, "address":address, "slot":f"{kind}_{address:02x}"})
    for kind in UART_KINDS:
        result.append({"kind":kind, "slot":f"{kind}_uart"})
    for slot,pin in enumerate(dht_pins,1):
        result.append({"kind":"dht","pin":pin,"slot":f"dht_{slot}"})
    for item in result:
        channels = list(KIND_CHANNELS.get(item["kind"], ["temperature","humidity"]))
        if item["kind"] == "bme280": channels.append("pressure")
        for channel in channels:
            item[channel] = {"name": f"{CHANNELS[channel][0]} clima_{item['slot']}"}
    return result

def catalog_entry(value):
    kind = cv.one_of(*DRIVERS)(value["kind"])
    fields = {cv.Required("kind"): cv.one_of(*DRIVERS), cv.Required("slot"): cv.string,
              cv.GenerateID(): cv.declare_id(DRIVERS[kind])}
    if kind == "dht": fields[cv.Required(CONF_PIN)] = pins.internal_gpio_input_pullup_pin_schema
    elif kind not in UART_KINDS: fields[cv.Required(CONF_ADDRESS)] = cv.i2c_address
    for channel, (_,unit,device_class) in CHANNELS.items():
        if channel not in value: continue
        fields[cv.Required(channel)] = sensor.sensor_schema(unit_of_measurement=unit, device_class=device_class,
            accuracy_decimals=1, state_class="measurement").extend({cv.GenerateID("present_filter_id"):cv.declare_id(PresentFilter)})
    # SCD30 es Component, no PollingComponent: su intervalo se fija a mano en to_code, en segundos.
    base = cv.COMPONENT_SCHEMA if kind == "scd30" else cv.polling_component_schema(INTERVALS.get(kind, "2s"))
    return cv.Schema(fields).extend(base)(value)

def fill_catalog(config):
    # Sin catalog explícito, el fijo con los DHT en dht_pins (el C3 SuperMini usa otros pines).
    if "catalog" not in config:
        config["catalog"] = cv.ensure_list(catalog_entry)(make_catalog(config["dht_pins"]))
    return config

CONFIG_SCHEMA = cv.All(cv.Schema({cv.GenerateID():cv.declare_id(Clima),
    cv.GenerateID(CONF_I2C_ID):cv.use_id(i2c.I2CBus),
    cv.Required(CONF_UART_ID):cv.use_id(uart.UARTComponent),
    cv.Optional("dht_pins",default=DHT_PINS):cv.All(cv.ensure_list(cv.int_range(0,48)),cv.Length(min=1,max=3)),
    cv.Optional("catalog"):cv.ensure_list(catalog_entry),
    cv.Optional("buzzer"):cv.use_id(output.BinaryOutput),
    # Entidades del CO2: van en el schema para que la validación les genere el ID; se registran en runtime.
    cv.Optional("co2_alarm",default={CONF_NAME:"Alarma CO2"}):
        binary_sensor.binary_sensor_schema(binary_sensor.BinarySensor, device_class=DEVICE_CLASS_GAS),
    cv.Optional("co2_calibrate",default={CONF_NAME:"Calibrar CO2"}):
        button.button_schema(CalibButton, entity_category=ENTITY_CATEGORY_CONFIG),
    cv.Optional("co2_calibration",default={CONF_NAME:"Calibracion CO2"}):
        text_sensor.text_sensor_schema(text_sensor.TextSensor, entity_category=ENTITY_CATEGORY_DIAGNOSTIC),
    }).extend(cv.COMPONENT_SCHEMA), fill_catalog)

async def deferred_sensor(manager, config, ttl, var=None):
    if var is None: var = cg.new_Pvariable(config[CONF_ID])
    CORE.register_platform_component("sensor",var)
    await sensor.setup_sensor_core_(var,config)
    filt = cg.new_Pvariable(config["present_filter_id"],var,ttl)
    cg.add(var.add_filter(filt))
    cg.add(manager.add_filter(filt))
    return var,filt

async def deferred_co2_alarm(manager, config):
    # Igual que deferred_sensor: la entidad existe en codegen; el App la registra en runtime sólo si hay CO2 detectado.
    var = cg.new_Pvariable(config[CONF_ID])
    CORE.register_platform_component("binary_sensor",var)
    await binary_sensor.setup_binary_sensor_core_(var,config)
    cg.add(manager.set_co2_alarm(var))

async def deferred_co2_calib(manager, btn, txt):
    # Igual que la alarma: entidades en codegen; el App las registra en runtime sólo si hay CO2 detectado.
    var = cg.new_Pvariable(btn[CONF_ID])
    CORE.register_platform_component("button", var)
    await button.setup_button_core_(var, btn)
    cg.add(manager.set_calib_button(var))
    tvar = cg.new_Pvariable(txt[CONF_ID])
    CORE.register_platform_component("text_sensor", tvar)
    await text_sensor.setup_text_sensor_core_(tvar, txt)
    cg.add(manager.set_calib_text(tvar))

async def to_code(config):
    cg.add_define("USE_SENSOR_FILTER")
    manager = cg.new_Pvariable(config[CONF_ID])
    await cg.register_component(manager,config)
    bus = await cg.get_variable(config[CONF_I2C_ID])
    cg.add(manager.set_bus(bus))
    # La UART de esp_idf es BUS (1000), mayor que el manager (999): ya está lista cuando corre el sondeo.
    cg.add(manager.set_uart(await cg.get_variable(config[CONF_UART_ID])))
    if "buzzer" in config: cg.add(manager.set_buzzer(await cg.get_variable(config["buzzer"])))
    for item in config["catalog"]:
        kind = item["kind"]
        driver = cg.new_Pvariable(item[CONF_ID])
        await cg.register_component(driver,item)
        # The manager's probe must run before every candidate's setup.
        set_setup_priority(driver,600.0)
        if kind == "dht":
            pin = await cg.gpio_pin_expression(item[CONF_PIN])
            cg.add(driver.set_pin(pin))
        elif kind in UART_KINDS:
            await uart.register_uart_device(driver,{CONF_UART_ID:config[CONF_UART_ID]})
            cg.add(manager.add_uart_candidate(driver,getattr(CoFamily,CO2_FAMILIES[kind])))
            if kind == "mhz19":
                cg.add(driver.set_abc_enabled(False))
                cg.add(driver.set_warmup_seconds(180))
                cg.add(driver.set_detection_range(MHZ19Range.MHZ19_DETECTION_RANGE_0_10000PPM))
        else:
            await i2c.register_i2c_device(driver,{CONF_I2C_ID:config[CONF_I2C_ID],CONF_ADDRESS:item[CONF_ADDRESS]})
            if kind in CO2_FAMILIES:
                cg.add(manager.add_candidate(driver,item[CONF_ADDRESS],getattr(CoFamily,CO2_FAMILIES[kind])))
            else:
                cg.add(manager.add_candidate(driver,item[CONF_ADDRESS],getattr(Family,FAMILIES[kind])))
        if kind in CO2_FAMILIES: cg.add(getattr(manager, f"set_{kind}")(driver))
        if kind in ("scd4x","scd30"): cg.add(driver.set_automatic_self_calibration(False))
        if kind == "scd30": cg.add(driver.set_update_interval(5))
        if kind == "sht3x": cg.add(driver.set_heater_enabled(False))
        if kind == "sht4x":
            sht = cg.esphome_ns.namespace("sht4x")
            cg.add(driver.set_precision_value(sht.SHT4X_PRECISION_HIGH))
            cg.add(driver.set_heater_power_value(sht.SHT4X_HEATERPOWER_LOW))
            cg.add(driver.set_heater_time_value(sht.SHT4X_HEATERTIME_SHORT))
            cg.add(driver.set_heater_duty_value(0.0))
        if kind == "ahtx":
            cg.add(driver.set_variant(cg.RawExpression("aht10::AHT10Variant::AHT10")))
            cg.add(manager.set_aht(driver))
        if kind == "ht21": cg.add(driver.set_sensor_model(cg.esphome_ns.namespace("htu21d").HTU21D_SENSOR_MODEL_HTU21D))
        for channel in CHANNELS:
            if channel not in item: continue
            entity,filt = await deferred_sensor(manager,item[channel],30000 if kind in ("dht","bmp280") else 15000,
                                                driver if kind == "bh1750" else None)
            if kind == "bh1750": continue
            setter = f"set_{channel}_sensor"
            if kind == "sht4x" and channel == "temperature": setter = "set_temp_sensor"
            if kind == "ht21": setter = f"set_{channel}"
            cg.add(getattr(driver,setter)(entity))
            if channel == "co2":
                cg.add(manager.add_co2_sensor(entity))
                if kind in CO2_FAMILIES: cg.add(manager.add_calib_slot(driver,item["slot"],getattr(CoFamily,CO2_FAMILIES[kind]),entity))
    await deferred_co2_alarm(manager, config["co2_alarm"])
    await deferred_co2_calib(manager, config["co2_calibrate"], config["co2_calibration"])
