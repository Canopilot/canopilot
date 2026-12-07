"""Checks the 5 V rail sensor of Clima: config in clima.yaml, pin not shared, documented in PINOUT/README.
Reads text only; never prints config/secrets."""
import re
from pathlib import Path

root = Path(__file__).resolve().parents[1]   # Nodos/Clima
clima = (root / 'clima.yaml').read_text(encoding='utf-8')
# Los pines viven en substitutions (clima-c3.yaml los cambia): se resuelven antes de chequear.
subs = dict(re.findall(r'^  (\w+): "([^"]*)"', clima.split('\npackages:')[0], re.M))
clima = re.sub(r'\$\{(\w+)\}', lambda m: subs.get(m.group(1), m.group(0)), clima)
base = (root / 'comun/packages/cp-node-base.yaml').read_text(encoding='utf-8')
conex = (root / 'PINOUT.md').read_text(encoding='utf-8')
readme = (root / 'README.md').read_text(encoding='utf-8')

# Bloque del sensor adc: desde "  - platform: adc" hasta la siguiente clave del mismo nivel o menos.
lines = clima.splitlines()
start = next((i for i, l in enumerate(lines) if l == '  - platform: adc'), None)
block = ''
if start is not None:
    body = []
    for l in lines[start + 1:]:
        if l.strip() and not l.startswith('    '):
            break
        body.append(l)
    block = '\n'.join(body)

m = re.search(r'^    pin: GPIO(\d+)$', block, re.M)
pin = int(m.group(1)) if m else None

checks = {
    'clima.yaml declares one adc sensor': start is not None,
    'sensor named "Riel 5V" in V with 2 decimals': bool(re.search(r'^    name: Riel 5V$', block, re.M))
        and bool(re.search(r'^    unit_of_measurement: V$', block, re.M))
        and bool(re.search(r'^    accuracy_decimals: 2$', block, re.M)),
    'sensor read every 60 s': bool(re.search(r'^    update_interval: 60s$', block, re.M)),
    'pin is ADC1 (GPIO32-39)': pin is not None and 32 <= pin <= 39,
    'attenuation 12 dB': bool(re.search(r'^    attenuation: 12db$', block, re.M)),
    'median filter': bool(re.search(r'^      - median:$', block, re.M)),
    'multiply by 2 after the 10k/10k divider': bool(re.search(r'^      - multiply: 2\.0$', block, re.M)),
    'pin used once (the rail sensor), not by any other Clima/base pin': pin is not None and sum(
        len(re.findall(rf'GPIO_?(?:NUM_)?{pin}\b', line.split('#')[0]))  # comments do not count as usage
        for t in [clima, base] + [p.read_text(encoding='utf-8') for p in (root / 'components/cp_clima').glob('*.py')]
        + [p.read_text(encoding='utf-8') for p in (root / 'components/cp_clima').glob('*.cpp')]
        for line in t.splitlines()
    ) == 1,
    'PINOUT documents pin and divider': pin is not None and f'GPIO{pin}' in conex and '10 kΩ' in conex and 'Riel 5V' in conex,
    'README documents the rail sensor': 'Riel 5V' in readme and '10 kΩ' in readme,
}
for name, ok in checks.items():
    if not ok:
        print('FAIL ' + name)
print(f'RIEL_5V passed={sum(checks.values())} failed={len(checks) - sum(checks.values())}')
raise SystemExit(0 if all(checks.values()) else 1)
