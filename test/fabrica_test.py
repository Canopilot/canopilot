"""tools/fabrica.py sin compilar: el paquete que suma a cada binario de fábrica (actualizar desde el sitio y la firma)."""
import os
import re
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(RAIZ / 'tools'))
import fabrica  # noqa: E402

fallas = []


def cierto(c, m):
    if not c:
        fallas.append(m)


# El master busca la entidad por su nombre (kFirmwareUpdateName, gateway.h): tiene que ser el que compila fabrica.py.
nombre_master = re.search(r'kFirmwareUpdateName = "([^"]+)"', (RAIZ / 'components/cp_core/gateway.h').read_text(encoding='utf-8'))
cierto(nombre_master and f'    name: {nombre_master.group(1)}\n' in fabrica.paquete_sitio('clima', 'https://x/', None),
       'la entidad update de fabrica.py no se llama como la busca el master (kFirmwareUpdateName)')
recetas = sorted(RAIZ.glob('Nodos/*/*-fabrica.yaml'))
cierto(recetas, 'no hay recetas de fábrica')
os.environ.pop('SITIO_URL', None)
base = fabrica.sitio()
cierto(base == (RAIZ / 'sitio' / 'URL').read_text(encoding='utf-8').strip().rstrip('/') + '/', f'sitio(): {base}')
for receta in recetas:
    nombre = receta.stem.removesuffix('-fabrica')
    texto = receta.read_text(encoding='utf-8')
    # fabrica.py suma sitio.yaml en el único «packages:» de la receta.
    cierto(len(re.findall(r'^packages:\n', texto, re.M)) == 1, f'{receta.name}: no tiene un solo «packages:»')
    # El chip de la receta decide el esquema: la C3 y la S3 verifican RSA-3072; el ESP32, ECDSA V1.
    chip = re.findall(r'^\s*(?:variant:\s*(esp32\w*)|board:\s*(\S+))', (receta.parent / f'{nombre}.yaml').read_text(encoding='utf-8'), re.M)
    texto_chip = ' '.join(a + b for a, b in chip)
    esperado = 'rsa3072' if re.search(r'c3|s3', texto_chip) else 'ecdsa_v1'
    cierto(fabrica.esquema(nombre) == esperado, f'{nombre}: esquema {fabrica.esquema(nombre)}, el chip ({texto_chip}) pide {esperado}')
    con = fabrica.paquete_sitio(nombre, base, '/claves')
    cierto(f'source: {base}firmware/{nombre}.ota.json' in con, f'{nombre}: el paquete no apunta a su manifiesto')
    cierto(f'signing_scheme: {esperado}' in con and f'/claves/{esperado}.pem' in con, f'{nombre}: el paquete no firma con {esperado}')
    sin = fabrica.paquete_sitio(nombre, base, None)
    cierto('signed_ota_verification' not in sin and 'update:' in sin, f'{nombre}: sin firma, el paquete igual debe actualizar')

# Grabar desde el sitio cierra lo mismo que el OTA nativo: los dos llaman cerrar_para_grabar, y ninguna receta cuelga
# un cierre sólo del nativo (el OTA desde el sitio no dispara los on_begin de otro componente OTA).
paquete = fabrica.paquete_sitio('clima', base, None)
ota_sitio = paquete.split('    id: ota_sitio\n', 1)[-1].split('\nupdate:', 1)[0]
cierto('    on_begin:\n      then:\n        - script.execute: cerrar_para_grabar\n' in ota_sitio + '\n',
       'ota_sitio no llama cerrar_para_grabar al empezar')
cierto('    on_error:\n      then:\n        - update.check: actualizacion\n' in ota_sitio + '\n',
       'ota_sitio no vuelve a leer el manifiesto cuando falla')
texto_base = (RAIZ / 'recipes/packages/cp-node-base.yaml').read_text(encoding='utf-8')
cierto(re.search(r'id: ota_esphome\n(?:    .*\n)*?    on_begin:\n      then:\n        - script\.execute: cerrar_para_grabar\n', texto_base),
       'el OTA nativo de cp-node-base no llama cerrar_para_grabar')
for archivo in sorted(list(RAIZ.glob('recipes/**/*.yaml')) + list(RAIZ.glob('Nodos/**/*.yaml'))):
    if '/comun/' in archivo.as_posix():
        continue
    cierto(not re.search(r'!extend ota_esphome\n(?:    .*\n)*?    on_(begin|end|error|abort|progress|state_change):',
                         archivo.read_text(encoding='utf-8')),
           f'{archivo.relative_to(RAIZ).as_posix()}: cuelga un cierre del OTA nativo; va en cerrar_para_grabar')

if fallas:
    for f in fallas:
        print('FALLA  ' + f)
    sys.exit(1)
print(f'fabrica_test: ok ({len(recetas)} recetas)')
