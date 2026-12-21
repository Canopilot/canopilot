"""Prueba el componente real sin placa, bash, red ni dependencias de ESP-IDF."""
from pathlib import Path
import re
import shutil
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[3]
BUILD = ROOT / '.build' / 'potencia-perfiles'
CORE = BUILD / 'esphome' / 'core'
CORE.mkdir(parents=True, exist_ok=True)
(CORE / 'component.h').write_text('''#pragma once
#include <cstdint>
namespace esphome {
namespace setup_priority { constexpr float HARDWARE = 800; }
class Component { public: virtual ~Component() = default;
virtual void setup() {} virtual void loop() {}
virtual float get_setup_priority() const { return 0; } };
}
''')
(CORE / 'gpio.h').write_text('''#pragma once
namespace esphome { class GPIOPin { public: virtual ~GPIOPin() = default;
virtual void setup() = 0; virtual void digital_write(bool) = 0; }; }
''')
(CORE / 'hal.h').write_text('''#pragma once
#include <cstdint>
namespace esphome { inline uint32_t fake_ms = 0; inline uint32_t millis() { return fake_ms; } }
''')
(CORE / 'preferences.h').write_text('''#pragma once
#include <cstdint>
#include <cstring>
#include <map>
#include <vector>
namespace esphome {
inline std::map<uint32_t, std::vector<uint8_t>> flash;
struct ESPPreferenceObject {
uint32_t key = 0;
template<class T> bool load(T *value) {
auto it = flash.find(key); if (it == flash.end()) return false;
std::memcpy(value, it->second.data(), sizeof(T)); return true; }
template<class T> bool save(const T *value) {
const auto *p = reinterpret_cast<const uint8_t *>(value);
flash[key] = std::vector<uint8_t>(p, p + sizeof(T)); return true; }
};
struct Preferences {
template<class T> ESPPreferenceObject make_preference(uint32_t key) { return {key}; }
bool sync() { return true; }
};
inline Preferences preferences;
inline Preferences *global_preferences = &preferences;
}
''')
source = BUILD / 'perfiles.cpp'
source.write_text(r'''
#include <cassert>
#include <iostream>
#include <vector>
#include "components/cp_relay/cp_relay.h"
using namespace esphome;
using namespace esphome::cp_relay;
struct Pin : GPIOPin {
  bool coil = false;
  std::vector<int> events;
  void setup() override { events.push_back(2); }
  void digital_write(bool value) override { coil = value; events.push_back(value); }
};
int main() {
  std::array<Relay, 12> bank;
  std::array<Pin, 12> pins;
  for (int i = 0; i < 12; ++i) {
    bank[i].set_channel(i + 1); bank[i].set_pin(&pins[i]);
    bank[i].set_default_nc(i == 7); bank[i].setup();
    assert(!bank[i].is_on());
    assert(pins[i].events == std::vector<int>({i == 7, 2, i == 7}));
  }
  assert(valve_port() == 7);
  // La valvula va en NA: no pasa a NC ni se muda a un borne en NC. CH8 entra recien en NA.
  assert(!bank[6].set_nc(true) && !bank[6].is_nc());
  assert(!select_valve(8) && valve_port() == 7 && bank[7].is_nc());
  assert(bank[7].set_nc(false));
  // Cada canal admite CO2 y bloquea ON/OFF comunes sin tocar la valvula.
  for (int i = 0; i < 12; ++i) {
    assert(select_valve(i + 1)); assert(valve_write(true));
    bank[i].request(true); assert(!bank[i].requested());
    assert(!bank[i].common_write(true));
    assert(bank[i].common_write(false)); assert(bank[i].is_on());
    assert(valve_write(false));
  }
  assert(select_valve(7));
  // Lamparas reserva el canal: ni Salida N ni su tick pueden conmutarlo.
  bank[0].set_lamp_capable(true);
  assert(bank[0].is_reserved() && bank[0].lamp_write(true));
  bank[0].request(true); assert(!bank[0].requested());
  assert(!bank[0].common_write(true));
  assert(bank[0].common_write(false) && bank[0].is_on());
  assert(bank[0].set_lamp_member(false) && !bank[0].is_on());
  assert(bank[0].common_write(true));
  assert(bank[0].lamp_write(false) && bank[0].is_on());
  assert(bank[0].set_lamp_member(true) && !bank[0].is_on());
  assert(bank[0].lamp_write(true));
  assert(select_valve(1) && !bank[0].is_lamp_member());
  assert(valve_write(true));
  assert(bank[0].lamp_write(false) && bank[0].lamp_write(true));
  assert(bank[0].is_on() && bank[0].lamp_ready());
  assert(!bank[0].set_lamp_member(true));
  assert(select_valve(7) && !bank[0].is_lamp_member());
  Relay lamp_reboot; Pin lamp_pin;
  lamp_reboot.set_channel(1); lamp_reboot.set_pin(&lamp_pin);
  lamp_reboot.set_lamp_capable(true); lamp_reboot.setup();
  assert(!lamp_reboot.is_lamp_member() && !lamp_reboot.is_on());
  bank[0].set_channel(1);
  // Un fallo I2C detiene la escalera; OFF tambien se reintenta en el loop.
  bank[3].set_lamp_capable(true);
  bool lamp_fail = true;
  bank[3].set_writer([&](bool) { return !lamp_fail; });
  assert(!bank[3].lamp_write(true) && !bank[3].lamp_ready());
  fake_ms += 1000; bank[3].loop(); assert(!bank[3].is_on());
  lamp_fail = false; fake_ms += 1000; bank[3].loop(); assert(bank[3].lamp_ready());
  lamp_fail = true; assert(!bank[3].lamp_write(false));
  assert(bank[3].is_on());
  lamp_fail = false; fake_ms += 1000; bank[3].loop(); assert(!bank[3].is_on());
  assert(bank[3].set_lamp_member(false));
  assert(bank[0].common_write(true));
  bank[0].request(true);
  pins[0].events.clear();
  assert(bank[0].set_nc(true));
  assert(pins[0].events == std::vector<int>({0, 1}));
  assert(!bank[0].is_on() && !bank[0].requested());
  assert(bank[0].set_lamp_member(true));
  assert(bank[0].lamp_write(true) && !pins[0].coil);  // NC: ON suelta bobina.
  assert(bank[0].lamp_write(false) && pins[0].coil);
  assert(bank[0].set_lamp_member(false));
  // Reinicio: restaura NA/NC y el puerto sin restaurar ningun ON.
  assert(select_valve(12));
  port_loaded = false; selected_port = 7;
  Relay reboot; Pin reboot_pin;
  reboot.set_channel(1); reboot.set_pin(&reboot_pin); reboot.setup();
  assert(reboot.is_nc() && !reboot.is_on()); assert(valve_port() == 12);
  assert(reboot_pin.events == std::vector<int>({1, 2, 1}));
  // Si el nuevo puerto no confirma OFF, no cambia la seleccion ni su flash.
  bool fail = true;
  bank[1].set_writer([&](bool) { return !fail; });
  assert(!select_valve(2)); assert(valve_port() == 12);
  port_loaded = false; assert(valve_port() == 12);
  fail = false; assert(select_valve(2)); assert(valve_write(true));
  fail = true; assert(!valve_write(false)); assert(bank[1].is_on());
  assert(!select_valve(3)); assert(valve_port() == 2);
  fail = false; assert(valve_write(false)); assert(!bank[1].is_on());
  assert(select_valve(12));
  // Fallo durante cambio NC: no anuncia ni persiste la nueva polaridad.
  int writes = 0;
  bank[1].set_writer([&](bool) { return ++writes != 2; });
  assert(!bank[1].set_nc(true)); assert(!bank[1].is_nc());
  assert(!select_valve(0) && !select_valve(13));
  // Fallo de arranque: ON bloqueado hasta lograr OFF y habilitar el pin.
  Relay recovery; Pin recovery_pin;
  recovery.set_channel(3); recovery.set_pin(&recovery_pin);
  fail = true;
  recovery.set_writer([&](bool on) {
    if (fail) return false;
    recovery_pin.digital_write(on);
    return true;
  });
  recovery.setup(); assert(recovery_pin.events.empty());
  assert(!recovery.common_write(true));
  fail = false; recovery.loop(); assert(recovery.common_write(true));
  // La valvula que ya estaba guardada en NC conserva contacto y puerto; de NC solo sale hacia NA.
  port_loaded = false; selected_port = 7; flash.clear();
  Relay saved_nc; Pin saved_nc_pin;
  saved_nc.set_channel(7); saved_nc.set_pin(&saved_nc_pin);
  saved_nc.set_default_nc(true); saved_nc.setup();
  assert(saved_nc.is_valve() && saved_nc.is_nc() && saved_nc_pin.coil);
  assert(select_valve(7) && saved_nc.is_nc());
  assert(saved_nc.set_nc(false) && !saved_nc.is_nc() && !saved_nc_pin.coil);
  assert(!saved_nc.set_nc(true) && !saved_nc.is_nc());
  std::cout << "Perfiles: 12 canales, NC persistente, boot OFF, reserva Lamparas/CO2 y fallos I2C OK\n";
}
''', encoding='utf-8')
cxx = shutil.which('g++') or 'C:/tools/mingw64/bin/g++.exe'
exe = BUILD / 'perfiles.exe'
subprocess.run([cxx, '-std=c++17', '-Wall', '-Wextra', '-Werror', '-I', str(BUILD),
                '-I', str(ROOT), str(source), '-o', str(exe)], check=True)
subprocess.run([str(exe)], check=True)


def extract(recipe, marker, substitutions=None):
    """Extrae la lambda real desde un marcador, con el mismo límite de sangría que run.sh."""
    lines = recipe.read_text(encoding='utf-8').splitlines()
    start = next(i for i, line in enumerate(lines) if marker in line)
    indent = len(lines[start]) - len(lines[start].lstrip())
    block = []
    for line in lines[start:]:
        if line.strip() and len(line) - len(line.lstrip()) < indent:
            break
        block.append(line[indent:])
    pulse = re.search(r'^  co2_pulso_max_ms: "(\d+)"', '\n'.join(lines), re.M)
    values = ({'co2_pulso_max_ms': pulse[1]} if pulse else {}) | (substitutions or {})
    return re.sub(r'\$\{(\w+)\}', lambda m: str(values[m[1]]), '\n'.join(block)) + '\n'


def state_lambda(recipe, ident):
    """La lambda de estado, de una línea, del switch `ident`."""
    block = recipe.read_text(encoding='utf-8').split(f'    id: {ident}\n', 1)[1]
    return re.search(r'^    lambda: (.*)$', block, re.M)[1] + '\n'


def whole_lambda(recipe, marker):
    """La lambda entera que contiene `marker`, aunque no sea su primera línea."""
    lines = recipe.read_text(encoding='utf-8').splitlines()
    start = next(i for i, line in enumerate(lines) if marker in line)
    while not lines[start - 1].strip().endswith('lambda: |-'):
        start -= 1
    indent = len(lines[start]) - len(lines[start].lstrip())
    end = start
    while not lines[end].strip() or len(lines[end]) - len(lines[end].lstrip()) >= indent:
        end += 1
    return '\n'.join(line[indent:] for line in lines[start:end]) + '\n'


def compile_sim(name, src, directory, extra=()):
    binary = directory / (name + '.exe')
    subprocess.run([cxx, '-std=c++17', '-Wall', '-Wextra', '-Werror', '-O2',
                    '-I', str(directory), '-I', str(ROOT / 'sim/recipes'),
                    *extra, str(ROOT / src), '-o', str(binary)], check=True)
    return binary


def run_sim(binary, *args):
    result = subprocess.run([str(binary), *args], capture_output=True, text=True)
    if result.returncode:
        print(result.stdout, result.stderr)
        result.check_returncode()


def lamp_steps(block, channels):
    """Traduce las acciones reales; falla si aparece una accion sin soporte."""
    lines = block.splitlines()
    steps = []
    i = 0
    while i < len(lines):
        line = lines[i]
        i += 1
        match = re.match(r'^(\s*)- ([\w.]+):\s*(.*)$', line)
        if not match:
            continue
        indent, kind, value = match.groups()
        if kind == 'lambda':
            if value == '|-':
                body = []
                while i < len(lines) and (not lines[i].strip() or
                        len(lines[i]) - len(lines[i].lstrip()) > len(indent)):
                    body.append(lines[i].strip())
                    i += 1
                value = '\n'.join(body)
            for lamp, channel in enumerate(channels, 1):
                value = value.replace(f'id(salida{channel}_rele)', f'id(lampara{lamp}.relay)')
            steps.append('{+[]() { ' + value + '\n}, nullptr},')
        elif kind.startswith(('output.', 'script.')):
            operation = {'turn_on': 'turn_on', 'turn_off': 'turn_off',
                         'execute': 'execute', 'stop': 'stop'}[kind.split('.')[1]]
            steps.append('{+[]() { id(' + value + ').' + operation + '(); }, nullptr},')
        elif kind == 'delay':
            assert value.startswith('!lambda ')
            steps.append('{nullptr, +[]() -> uint32_t { ' + value[8:] + ' }},')
        elif kind == 'wait_until':
            condition = lines[i].strip().removeprefix('lambda: ')
            i += 1
            for lamp, channel in enumerate(channels, 1):
                condition = condition.replace(f'id(salida{channel}_rele)', f'id(lampara{lamp})')
            steps.append('{nullptr, nullptr, +[]() -> bool { ' + condition + ' }},')
        else:
            raise AssertionError(f'Accion de Lamparas sin soporte: {kind}')
    assert steps
    return '\n'.join(steps) + '\n'


# Relés sin confirmar: estado que ve el master, protecciones, apertura y cierre de las recetas con cp_relay real.
directory = BUILD / 'rele-sin-confirmar'
directory.mkdir(exist_ok=True)
packages = ROOT / 'recipes/packages'
for target, body in {
    'estado_salida': state_lambda(packages / 'cp-salida.yaml', 'salida${n}').replace('${n}', '5'),
    'salida_protecciones': extract(packages / 'cp-salida.yaml', '// Tiempo real, no ticks', dict(
        n=5, piso=0, min_prendido=0, min_apagado=0, max_prendido=0, descanso=0,
        apagar='return id(salida5_rele).common_write(false);',
        prender='return id(salida5_rele).common_write(true);')),
    'estado_lamparas': state_lambda(packages / 'cp-lamparas.yaml', 'lamparas'),
    'estado_valvula': state_lambda(packages / 'cp-potencia-co2.yaml', 'valvula_co2'),
    'co2_abre': whole_lambda(packages / 'cp-potencia-co2.yaml', 'cp_relay::valve_write(true)'),
    'co2_cierra': whole_lambda(packages / 'cp-potencia-co2.yaml', 'cp_relay::valve_write(false)'),
}.items():
    (directory / (target + '.inc')).write_text(body, encoding='utf-8')
run_sim(compile_sim('rele_sin_confirmar', 'sim/recipes/rele_sin_confirmar_sim.cpp', directory,
                    ['-I', str(BUILD), '-I', str(ROOT)]))
print('Relés sin confirmar: un apagado no figura hecho y se reescribe hasta confirmar OK')

# Identidad REST, wiring, restore y acciones se toman de los YAML que se distribuyen.
lamp_package = ROOT / 'recipes/packages/cp-lamparas.yaml'
lamp_text = lamp_package.read_text(encoding='utf-8')
assert lamp_package.read_bytes() == (ROOT / 'Nodos/Potencia/comun/packages/cp-lamparas.yaml').read_bytes()
for relative in ('components/cp_relay/cp_relay.h', 'components/cp_relay/__init__.py'):
    assert (ROOT / relative).read_bytes() == (ROOT / 'Nodos/Potencia/comun' / relative).read_bytes()
assert (ROOT / 'recipes/packages/cp-salida.yaml').read_bytes() == (ROOT / 'Nodos/Potencia/comun/packages/cp-salida.yaml').read_bytes()
assert '    id: lamparas\n    name: L\u00e1mparas\n    restore_mode: DISABLED' in lamp_text
assert re.search(r'id: lamparas_guardada[^\n]*\n    type: bool\n    restore_value: true\n    initial_value: "true"', lamp_text)
for variant, channels in [('potencia', [1, 2, 3, 4]), ('potencia-s3', [1, 2, 3, 4]), ('potencia-s3-6ch', [1, 2, 3, 4])]:
    recipe = (ROOT / 'Nodos/Potencia' / (variant + '.yaml')).read_text(encoding='utf-8')
    args = re.search(r'cp-lamparas.yaml, vars: \{([^}]+)', recipe)[1]
    values = dict(re.findall(r'(\w+): (\d+)', args))
    assert [int(values[f'l{i}']) for i in range(1, 5)] == channels
    assert '{id: lamparas,' not in recipe  # Mantenimiento no va en el respaldo.
    for channel in channels:
        assert re.search(r'vars: \{n: ' + str(channel) + r', lampara: true,', recipe)
    text = re.sub(r'\$\{(\w+)\}', lambda m: values[m[1]], lamp_text)
    directory = BUILD / (variant + '-lamparas')
    directory.mkdir(exist_ok=True)
    switch = text.split('    id: lamparas\n', 1)[1].split('  - platform:', 1)[0]
    on, off = switch.split('    turn_on_action:', 1)[1].split('    turn_off_action:', 1)
    number = text.split('    id: espera_entre_lamparas\n', 1)[1].split('\nscript:', 1)[0]
    flags = 'constexpr bool prender_single = true;\n'
    flags += 'constexpr unsigned lamp_channels[] = {' + ','.join(map(str, channels)) + '};\n'
    assert '    mode: single' in text.split('\nscript:', 1)[1]
    for field, target in [('min_value', 'min'), ('max_value', 'max'), ('initial_value', 'factory')]:
        value = re.search(r'    ' + field + r': ([\d.]+)', number)[1]
        flags += f'constexpr double gap_{target}_s = {value};\n'
    (directory / 'lambda_flags.inc').write_text(flags)
    for name, actions in [('prender', text.split('\nscript:', 1)[1].split('    then:', 1)[1]), ('on', on), ('off', off),
                          ('boot', text.split('    then:', 1)[1].split('\nglobals:', 1)[0])]:
        (directory / f'steps_{name}.inc').write_text(lamp_steps(actions, channels), encoding='utf-8')
    run_sim(compile_sim('lamparas', 'sim/recipes/potencia_escalonado_sim.cpp', directory,
                        ['-I', str(BUILD), '-I', str(ROOT), str(ROOT / 'components/cp_core/node_light.cpp')]))
    print(f'{variant}: escalonado real, cancelacion OFF, ON repetido, espera invalida y reboot apagado OK')


# Conserva los escenarios de dosis/reinicio/puerta de la suite anterior, sin bash.
# La lógica de CO2 y puerta vive en un paquete común; cada placa le pone su pulso máximo.
co2_package = ROOT / 'recipes/packages/cp-potencia-co2.yaml'
for name in ('cp-potencia-co2.yaml', 'cp-potencia-dim.yaml', 'cp-potencia-puerta.yaml'):
    assert (ROOT / 'recipes/packages' / name).read_bytes() == (ROOT / 'Nodos/Potencia/comun/packages' / name).read_bytes()
for variant in ('potencia', 'potencia-s3', 'potencia-s3-6ch'):
    recipe_text = (ROOT / 'Nodos/Potencia' / (variant + '.yaml')).read_text(encoding='utf-8')
    assert 'comun/packages/cp-potencia-co2.yaml' in recipe_text and 'comun/packages/cp-potencia-puerta.yaml' in recipe_text
    pulse = {'co2_pulso_max_ms': re.search(r'^  co2_pulso_max_ms: "(\d+)"', recipe_text, re.M)[1]}
    recipe = co2_package
    directory = BUILD / variant
    directory.mkdir(exist_ok=True)
    for name, marker in {
        'g2': '// suma el tiempo real de válvula abierta en 61 baldes',
        'g2_apertura': '// Apertura de la válvula:',
        'g2_reserva': '// Reserva de la apertura:',
        'g2_abre': 'id(valvula_abierta) = true;',
        'g2_cierre': '// Cierre de la válvula:',
        'g2_duracion': '// Duración del pulso:',
    }.items():
        (directory / (name + '.inc')).write_text(extract(recipe, marker, pulse), encoding='utf-8')
    binary = compile_sim('g2', 'sim/recipes/g2_sim.cpp', directory, ['-DCO2_CALENTAMIENTO_MS=0u'])
    scenarios = 'A C D E F G R H1 H2 H3 H4 H5 H6 H7 H8 H9 P Q'.split()
    for scenario in scenarios:
        run_sim(binary, scenario)
    print(f'{variant}: {len(scenarios)} escenarios CO2 de dosis, pulso y reinicio OK')

package = ROOT / 'recipes/packages/cp-salida.yaml'
values = dict(n='', piso='Piso', min_prendido='Min', min_apagado='Min',
              max_prendido=0, descanso='Descanso',
              apagar='return id(salida_rele).common_write(false);',
              prender='return id(salida_rele).common_write(true);')
(BUILD / 'salida_rol_profile.inc').write_text(extract(package, '// Un solo pedido aplica', values))
(BUILD / 'salida_rol_interval.inc').write_text(extract(package, '// Tiempo real, no ticks', values))
run_sim(compile_sim('salida_rol', 'sim/recipes/salida_rol_sim.cpp', BUILD))
for n, target, piso, minimum, rest in [(1, 'deshumidificador', 180, 300, 900), (2, 'salida_libre', 0, 0, 0)]:
    values = dict(n=n, piso=piso, min_prendido=minimum, min_apagado=minimum,
                  max_prendido=0, descanso=rest,
                  apagar=f'return id(salida{n}_rele).common_write(false);',
                  prender=f'return id(salida{n}_rele).common_write(true);')
    (BUILD / (target + '_interval.inc')).write_text(extract(package, '// Tiempo real, no ticks', values))
saved = package.read_text(encoding='utf-8').split('  - id: salida${n}_descansando', 1)[1].split('\ncp_relay:', 1)[0]
assert 'restore_value: true' in saved
(BUILD / 'deshumidificador_restore.inc').write_text('constexpr bool restore_salida1_descansando = true;\n')
run_sim(compile_sim('salida', 'sim/recipes/deshumidificador_sim.cpp', BUILD))
print('Perfiles de compresor: mínimos, tope, descanso, restauración y vuelta de millis OK')

directory = BUILD / 'pca9554'
directory.mkdir(exist_ok=True)
binary = compile_sim('pca9554_boot', 'sim/recipes/pca9554_boot_sim.cpp', directory, [
    '-Wno-unused-parameter', '-I', str(ROOT / 'sim/recipes/stubs'),
    '-I', str(ROOT / 'components/pca9554_caliente/pca9554'),
    str(ROOT / 'components/pca9554_caliente/pca9554/pca9554.cpp'),
    *(['-Wno-format-truncation', '-Wno-maybe-uninitialized'] if sys.platform != 'win32' else []),
])
run_sim(binary)
print('PCA9554 real con bus I2C simulado: arranque frío/caliente y fallos de bus OK')

# Opcional: esquema ESPHome local sobre copias con secretos ficticios, sin bash ni red.
if '--esphome-config' in sys.argv:
    esphome = ROOT / ('.venv/Scripts/esphome.exe' if sys.platform == 'win32' else '.venv/bin/esphome')
    assert esphome.is_file(), f'Falta ESPHome local: {esphome}'
    snapshot = BUILD / 'config' / 'Potencia'
    shutil.copytree(ROOT / 'Nodos/Potencia', snapshot, dirs_exist_ok=True,
                    ignore=shutil.ignore_patterns('.esphome', '__pycache__', 'secrets*.yaml', 'tests'))
    (snapshot / 'secrets.yaml').write_text(
        'wifi_ssid: test-network\nwifi_password: test-password\n'
        'fallback_password: test-password\nota_password: test-password\n'
        'master_ip: 192.0.2.1\n', encoding='utf-8')
    for variant in ('potencia', 'potencia-s3', 'potencia-s3-6ch'):
        result = subprocess.run([str(esphome), 'config', str(snapshot / (variant + '.yaml'))],
                                capture_output=True, text=True, encoding='utf-8', errors='replace')
        log = snapshot / (variant + '.log')
        log.write_text(result.stdout + result.stderr, encoding='utf-8')
        assert result.returncode == 0, f'{variant}: esphome config fallo; ver {log}'
        print(f'{variant}: esphome config OK (secretos ficticios)')
