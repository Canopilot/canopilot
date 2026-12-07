"""Checks the actual generated target, never prints config/secrets."""
import os
import re
from pathlib import Path
root=Path(__file__).resolve().parents[1]
# El build va donde diga ESPHOME_DATA_DIR; en el repo, .build/esphome/clima; si no, el .esphome de esta carpeta.
repo_build=root.parents[1]/'.build/esphome/clima'
data=Path(os.environ['ESPHOME_DATA_DIR']) if os.environ.get('ESPHOME_DATA_DIR') else repo_build if repo_build.is_dir() else root/'.esphome'
src=data/'build/cp-clima/src'
main=(src/'main.cpp').read_text(encoding='utf-8')
defines=(src/'esphome/core/defines.h').read_text(encoding='utf-8')
checks={
    'only WiFi and the 5 V rail are registered before the first sensor reading':len(re.findall(r'App\.register_sensor\(',main))==2 and 'App.register_sensor(wifi_signal_' in main and 'App.register_sensor(adc_' in main,
    'capacity reserved for all 36 optional channels plus WiFi and the 5 V rail':'#define ESPHOME_ENTITY_SENSOR_COUNT 38' in defines,
    'every optional channel has a presence filter':len(re.findall(r'new\b[^\n;]*\bcp_clima::PresentFilter\(',main))==36,
    'SDA is GPIO21':'set_sda_pin(21)' in main,
    'SCL is GPIO22':'set_scl_pin(22)' in main,
    'local I2C bus is 50 kHz':'set_frequency(50000)' in main,
    'three DHT connectors':len(re.findall(r'new\b[^\n;]*\bcp_clima::AdaptiveDht\(',main))==3 and all(f'GPIO_NUM_{pin}' in main for pin in (4,16,17)),
    'setup priority override is compiled':'#define USE_SETUP_PRIORITY_OVERRIDE' in defines,
    'same binary computes node identity from MAC':'#define ESPHOME_NAME_ADD_MAC_SUFFIX' in defines and '"cp-clima-XXXXXX"' in main,
    'both light addresses are always included':'Luz clima_bh1750_23' in main and 'Luz clima_bh1750_5c' in main,
    'CO2 alarm, calibrate button and calibration text are reserved but registered only at runtime':
        '#define ESPHOME_ENTITY_BINARY_SENSOR_COUNT 1' in defines and '#define ESPHOME_ENTITY_TEXT_SENSOR_COUNT 1' in defines
        and 'App.register_binary_sensor(' not in main and 'App.register_text_sensor(' not in main
        and 'set_co2_alarm(' in main and 'set_calib_button(' in main and 'set_calib_text(' in main,
    'CO2 buzzer is a GPIO18 output driven by the manager':'GPIO_NUM_18' in main and 'set_buzzer(buzzer_co2)' in main
        and 'switch_::' not in main,
    'one calibration slot per CO2 sensor':all(f'"{slot}"' in main for slot in ('scd4x_62','scd30_61','mhz19_uart','s8_uart'))
        and len(re.findall(r'add_calib_slot\(',main))==4,
}
for name,ok in checks.items():
    if not ok:print('FAIL '+name)
print(f'CLIMA_CODEGEN passed={sum(checks.values())} failed={len(checks)-sum(checks.values())}')
raise SystemExit(0 if all(checks.values()) else 1)
