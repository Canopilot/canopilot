"""Compila los binarios de fábrica, los que graba el botón «Grabar» del sitio: cada Nodos/<Nodo>/<receta>-fabrica.yaml,
sin WiFi compilada y con Improv por USB (recipes/packages/cp-fabrica.yaml). Deja .build/fabrica/<receta>.bin, el
firmware.factory.bin de ESPHome (bootloader, particiones y programa: se graba entero en 0x0), de donde lo toma
tools/sitio.mjs.

Compila en una copia de Nodos/<Nodo> con recipes/secrets.example.yaml como secrets.yaml: el binario se publica, y así
no lleva nada de una instalación (el secrets.yaml real ni se lee). Falla si el SSID de ejemplo quedó en el binario,
señal de que la receta trajo WiFi.

Uso: python tools/fabrica.py [Nodos/Clima/clima-fabrica.yaml ...]   (sin argumentos: todas)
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


def main(args):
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
        (SALIDA / f'{nombre}.bin').write_bytes(datos)
        publicados.append(f'{nombre}.bin')
        print(f'ok     {nombre}.bin  {len(datos) // 1024} KB  ({segs} s)')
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
