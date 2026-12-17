"""Compila los binarios de fábrica, los que graba el botón «Grabar» del sitio: cada Nodos/<Nodo>/<receta>-fabrica.yaml,
sin red WiFi compilada y con Improv por USB (recipes/packages/cp-fabrica.yaml). Deja .build/fabrica/<receta>.bin, el
firmware.factory.bin de ESPHome (bootloader, particiones y programa: se graba entero en 0x0), de donde lo toma
tools/sitio.mjs.

Compila en una copia de Nodos/<Nodo> con recipes/secrets.example.yaml como secrets.yaml: el binario se publica, y así
no lleva nada de una instalación (el secrets.yaml real ni se lee). Falla si el SSID de ejemplo quedó en el binario,
señal de que la receta trajo WiFi.

Cada binario se actualiza desde el sitio, a pedido: la copia suma un paquete (sitio.yaml) con la entidad update que lee
<sitio>/firmware/<receta>.ota.json y el OTA por http_request, y lo firma con la clave del proyecto. Con la firma, el nodo
rechaza todo programa que no venga firmado con esa clave, llegue por donde llegue. Las claves están en la carpeta de
CP_FIRMA: rsa3072.pem para la C3 y la S3, ecdsa_v1.pem para el ESP32 (el ESP32 anterior a la revisión 3 no verifica
RSA). Deja también .build/fabrica/<receta>.ota.bin, el programa solo, que es lo que baja el nodo.

Uso: python tools/fabrica.py [--sin-firma] [Nodos/Clima/clima-fabrica.yaml ...]   (sin recetas: todas)
--sin-firma, sólo para probar: un binario sin firma acepta cualquier programa. El CI lo rechaza.
ESPHome: el del .venv o el del PATH (CI). En Windows fija ESPHOME_ESP_IDF_PREFIX y borra MSYSTEM, como compile_all.ps1;
igual conviene correrlo desde PowerShell: ESP-IDF no compila bajo Git Bash. Una corrida por vez.
"""
import os
import re
import shutil
import subprocess
import sys
import time
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]
SALIDA = RAIZ / '.build' / 'fabrica'
EJEMPLO = RAIZ / 'recipes' / 'secrets.example.yaml'
CREADO = re.compile(r'^INFO Created: (.+firmware\.factory\.bin)\s*$', re.M)
# Cada cuánto mira el nodo si el sitio tiene otra versión. Mirar no instala: instala el master cuando el usuario lo pide.
INTERVALO = '12h'


def sitio():
    return (os.environ.get('SITIO_URL') or (RAIZ / 'sitio' / 'URL').read_text(encoding='utf-8').strip()).rstrip('/') + '/'


def esquema(nombre):
    """El chip sale del nombre del binario, como en tools/sitio.mjs (PLACA): -c3 y -s3 son C3 y S3, que verifican
    RSA-3072; sin sufijo, el ESP32, que antes de la revisión 3 sólo verifica ECDSA de Secure Boot V1. Si no coincide,
    ESPHome no compila: no hay un binario con la firma equivocada."""
    return 'rsa3072' if re.search(r'-(c3|s3)(-|$)', nombre) else 'ecdsa_v1'


def paquete_sitio(nombre, base, firma):
    """El paquete que suma la copia: actualizar desde el sitio y, con firma, la verificación."""
    lineas = [
        '# Lo arma tools/fabrica.py: actualizar desde el sitio, a pedido.',
        'http_request:',
        'ota:',
        '  - platform: http_request',
        '    id: ota_sitio',
        # Los mismos cierres que el OTA nativo (cp-node-base): mientras baja y graba no corre nada más del nodo.
        '    on_begin:',
        '      then:',
        '        - script.execute: cerrar_para_grabar',
        # Si falla (por ejemplo, se republicó el sitio y el md5 ya no es el que leyó), vuelve a leer el manifiesto:
        # el próximo «Actualizar» baja lo que está publicado.
        '    on_error:',
        '      then:',
        '        - update.check: actualizacion',
        'update:',
        '  - platform: http_request',
        '    id: actualizacion',
        '    name: Firmware',
        f'    source: {base}firmware/{nombre}.ota.json',
        f'    update_interval: {INTERVALO}',
    ]
    if firma:
        e = esquema(nombre)
        lineas += [
            'esp32:',
            '  framework:',
            '    advanced:',
            '      signed_ota_verification:',
            f'        signing_scheme: {e}',
            f'        signing_key: "{(Path(firma) / (e + ".pem")).resolve().as_posix()}"',
        ]
    return '\n'.join(lineas) + '\n'


def esphome():
    for c in ('.venv/Scripts/esphome.exe', '.venv/bin/esphome'):
        if (RAIZ / c).is_file():
            return str(RAIZ / c)
    return shutil.which('esphome') or sys.exit('falta el ESPHome: .venv o esphome en el PATH')


def entorno():
    env = dict(os.environ, PYTHONIOENCODING='utf-8')
    if os.name == 'nt':
        env.setdefault('ESPHOME_ESP_IDF_PREFIX', r'C:\ESPHome\idf')
        env.pop('MSYSTEM', None)
    return env


def firmado(exe, binario, nombre, firma):
    """Que el programa salga firmado con la clave que corresponde (espsecure, el del mismo Python que ESPHome)."""
    py = Path(exe).parent / ('python.exe' if os.name == 'nt' else 'python')
    e = esquema(nombre)
    r = subprocess.run([str(py) if py.is_file() else sys.executable, '-m', 'espsecure', 'verify-signature',
                        '--version', '2' if e == 'rsa3072' else '1', '--keyfile', str(Path(firma) / (e + '.pem')),
                        str(binario)], capture_output=True, text=True)
    return r.returncode == 0, (r.stdout + r.stderr).strip().splitlines()[-1:] or ['']


def main(args):
    sin_firma = '--sin-firma' in args
    args = [a for a in args if a != '--sin-firma']
    firma = os.environ.get('CP_FIRMA')
    if sin_firma and os.environ.get('GITHUB_ACTIONS'):
        sys.exit('el CI no publica binarios sin firma: sacá --sin-firma y cargá las claves en CP_FIRMA')
    if not sin_firma:
        if not firma:
            sys.exit('falta CP_FIRMA (carpeta con rsa3072.pem y ecdsa_v1.pem); para probar sin firma, --sin-firma')
        faltan = [k for k in ('rsa3072.pem', 'ecdsa_v1.pem')
                  if not (Path(firma) / k).is_file() or 'PRIVATE KEY' not in (Path(firma) / k).read_text(errors='replace')]
        if faltan:
            sys.exit(f'CP_FIRMA={firma}: falta o no es una clave privada en PEM: {" ".join(faltan)}')
    else:
        firma = None
        print('AVISO  binarios sin firma: aceptan cualquier programa. Sólo para probar.')
    base = sitio()
    candidato = os.environ.get('CANDIDATE_COMMIT')
    if candidato:
        subprocess.run(['node', 'tools/candidato.mjs', 'verify'], cwd=RAIZ, check=True)
        # Un fallo no debe dejar un manifiesto viejo que parezca de esta corrida.
        (SALIDA / 'candidate.json').unlink(missing_ok=True)
    recetas = [Path(a).resolve() for a in args] or sorted(RAIZ.glob('Nodos/*/*-fabrica.yaml'))
    if not recetas:
        sys.exit('no hay recetas Nodos/*/*-fabrica.yaml')
    # comun/ al día antes de copiar, como compile_all.ps1 y validar_recetas.sh.
    if subprocess.run([sys.executable, str(RAIZ / 'tools' / 'sincronizar_nodos.py')], stdout=subprocess.DEVNULL).returncode:
        sys.exit('falló tools/sincronizar_nodos.py')
    ssid = re.search(r'^wifi_ssid:\s*"([^"]+)"', EJEMPLO.read_text(encoding='utf-8'), re.M).group(1).encode()
    exe, env = esphome(), entorno()
    SALIDA.mkdir(parents=True, exist_ok=True)
    fallas = 0
    publicados = []
    for receta in recetas:
        nombre = receta.stem.removesuffix('-fabrica')
        copia = SALIDA / 'src' / receta.parent.name
        shutil.rmtree(copia, ignore_errors=True)
        shutil.copytree(receta.parent, copia, ignore=shutil.ignore_patterns('secrets*.yaml', '.esphome', '__pycache__'))
        shutil.copyfile(EJEMPLO, copia / 'secrets.yaml')
        (copia / 'sitio.yaml').write_text(paquete_sitio(nombre, base, firma), encoding='utf-8')
        principal = copia / receta.name
        texto_receta = principal.read_text(encoding='utf-8')
        if len(re.findall(r'^packages:\n', texto_receta, re.M)) != 1:
            print(f'FALLA  {receta.relative_to(RAIZ).as_posix()}: no tiene un solo «packages:» donde sumar sitio.yaml')
            fallas += 1
            continue
        principal.write_text(re.sub(r'^packages:\n', 'packages:\n  sitio: !include sitio.yaml\n', texto_receta, flags=re.M),
                             encoding='utf-8')
        log = SALIDA / f'{nombre}.log'
        env['ESPHOME_DATA_DIR'] = str(RAIZ / '.build' / 'esphome' / receta.stem)
        inicio = time.time()
        with open(log, 'wb') as f:
            rc = subprocess.run([exe, 'compile', str(copia / receta.name)], stdout=f, stderr=subprocess.STDOUT, env=env).returncode
        segs = round(time.time() - inicio)
        texto = log.read_text(encoding='utf-8', errors='replace')
        # Con un build viejo en disco, un compile que no hizo nada igual nombra el .bin: vale si es de esta corrida.
        creado = CREADO.search(texto)
        binario = Path(creado.group(1)) if creado else None
        fresco = binario and binario.is_file() and binario.stat().st_mtime >= inicio - 1
        if rc or 'Successfully compiled program.' not in texto or not fresco:
            print(f'FALLA  {receta.relative_to(RAIZ).as_posix()}  (rc={rc}, binario fresco={bool(fresco)}, log: {log})')
            for linea in [l for l in texto.splitlines() if re.search(r'error|FAILED', l, re.I)][:12]:
                print('         ' + linea)
            fallas += 1
            continue
        datos = binario.read_bytes()
        if ssid in datos:
            print(f'FALLA  {receta.relative_to(RAIZ).as_posix()}: el binario lleva el SSID de ejemplo, la receta trae WiFi')
            fallas += 1
            continue
        programa = binario.with_name('firmware.ota.bin')
        if not programa.is_file() or programa.stat().st_mtime < inicio - 1:
            print(f'FALLA  {receta.relative_to(RAIZ).as_posix()}: no hay un firmware.ota.bin de esta corrida')
            fallas += 1
            continue
        if firma:
            ok, detalle = firmado(exe, programa, nombre, firma)
            if not ok:
                print(f'FALLA  {receta.relative_to(RAIZ).as_posix()}: el programa no sale firmado ({detalle[0]})')
                fallas += 1
                continue
        (SALIDA / f'{nombre}.bin').write_bytes(datos)
        shutil.copyfile(programa, SALIDA / f'{nombre}.ota.bin')
        publicados += [f'{nombre}.bin', f'{nombre}.ota.bin']
        print(f'ok     {nombre}.bin  {len(datos) // 1024} KB  ({segs} s){"" if firma else "  SIN FIRMA"}')
    if candidato and not fallas:
        subprocess.run(['node', 'tools/candidato.mjs', 'manifest', str(SALIDA), 'firmware', 'candidate.json', *publicados],
                       cwd=RAIZ, check=True)
    print(f'fabrica: {len(recetas) - fallas} ok, {fallas} con fallas -> {SALIDA}')
    return 1 if fallas else 0


if __name__ == '__main__':
    # Prioridad Idle, que heredan esphome y el compilador: con todos los núcleos, el master de la
    # misma PC dejaba de contestar 1 min y su vigía lo mataba (2026-12-04).
    if os.name == 'nt':
        import ctypes
        k = ctypes.windll.kernel32
        k.GetCurrentProcess.restype = ctypes.c_void_p  # el seudohandle -1 en 64 bits: como int no sirve
        k.SetPriorityClass(ctypes.c_void_p(k.GetCurrentProcess()), 0x40)
    sys.exit(main(sys.argv[1:]))
