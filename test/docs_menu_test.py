"""Los caminos de menú que citan los docs («**Más → Equipos → …**») existen en la web del master.

El primer paso tiene que ser una pantalla del menú, tal cual está en web/src; los siguientes, un texto de la web armada.
Y los mensajes que encabezan una falla («- **«Falta confirmar…»**») tienen que ser los que la app o el master dicen hoy.
"""
import html
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.stdout.reconfigure(encoding='utf-8')


def limpio(s):
    return re.sub(r'\s+', ' ', html.unescape(s)).strip(' «».,:;')


def menu():
    claves = re.search(r'const MENU = \[([^\]]+)\]', (ROOT / 'web/src/comun-app.js').read_text(encoding='utf-8'))[1]
    textos = (ROOT / 'web/src/textos.js').read_text(encoding='utf-8')
    nombres = {'Más': set(), 'More': set()}
    for clave in re.findall(r'"([^"]+)"', claves):
        es, en = re.search(r'\b' + clave + r': L\("([^"]+)", "([^"]+)"\)', textos).groups()
        nombres['Más'].add(es)
        nombres['More'].add(en)
    return nombres


def rotos(texto, nombres, web):
    """Cada camino que no existe, como (línea, camino, paso)."""
    for m in re.finditer(r'\*\*((Más|More) → [^*]+)\*\*', texto):
        pasos = [limpio(p) for p in m[1].split('→')][1:]
        malo = pasos[0] if pasos[0] not in nombres[m[2]] else next((p for p in pasos[1:] if p.lower() not in web), None)
        if malo:
            yield texto.count('\n', 0, m.start()) + 1, limpio(m[1]), malo


def mensajes(texto, dicho):
    """Cada mensaje citado al empezar un ítem que ya nadie dice, como (línea, mensaje). Lo variable va con «…» o números."""
    for m in re.finditer(r'^- \*\*«([^»]+)»', texto, re.M):
        partes = [limpio(p) for p in re.split(r'…|\d+', m[1])]
        if any(len(p) > 3 and p.lower() not in dicho for p in partes):
            yield texto.count('\n', 0, m.start()) + 1, limpio(m[1])


def main():
    nombres = menu()
    web = limpio((ROOT / 'web/index.html').read_text(encoding='utf-8')).lower()
    # El chequeo mismo: un grupo que ya no está falla y un camino bueno no.
    assert list(rotos('**Más → Sistema → Ajustes**', nombres, web)) and not list(rotos('**Más → Ajustes**', nombres, web))
    fuentes = [*(ROOT / 'web/src').glob('*.*js'), *(ROOT / 'components/cp_core').glob('*.cpp'), *(ROOT / 'components/cp_core').glob('*.h')]
    dicho = web + limpio(' '.join(f.read_text(encoding='utf-8') for f in fuentes)).lower()
    archivos = subprocess.run(['git', 'ls-files', '*.md'], cwd=ROOT, capture_output=True, text=True, encoding='utf-8', check=True).stdout.split('\n')
    archivos = [a for a in archivos if a and '/comun/' not in a and 'third_party' not in a and not a.startswith(('CHANGELOG', 'artifacts/'))]
    fallas, total, total_mensajes = [], 0, 0
    for a in archivos:
        texto = (ROOT / a).read_text(encoding='utf-8')
        total += len(re.findall(r'\*\*(?:Más|More) → ', texto))
        fallas += [f'{a}:{n}: «{camino}»: «{paso}» no está en la web' for n, camino, paso in rotos(texto, nombres, web)]
        if a.startswith('guias/'):
            citados = list(re.finditer(r'^- \*\*«', texto, re.M))
            total_mensajes += len(citados)
            fallas += [f'{a}:{n}: «{x}»: la app no lo dice' for n, x in mensajes(texto, dicho)]
    assert total > 20, f'sólo {total} caminos de menú: el formato de los docs cambió y esto ya no mira nada'
    if fallas:
        sys.exit('\n'.join(fallas))
    print(f'docs y menú: {total} caminos y {total_mensajes} mensajes citados, todos existen')


if __name__ == '__main__':
    main()
