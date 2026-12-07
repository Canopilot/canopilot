"""Copia a cada Nodos/<Nodo>/comun/ lo que sus recetas y docs usan de la raíz del repo, para que la carpeta
compile y se lea sola (se comprime y se publica tal cual).

Uso: python tools/sincronizar_nodos.py [--check]
  sin args: escribe las copias y borra las que sobran en comun/;
  --check:  no escribe; sale 1 si alguna copia no coincide.

Qué copia, según lo que la carpeta nombra:
- `comun/packages/<x>.yaml` en un yaml       -> recipes/packages/<x>.yaml
- componentes de components/ que la receta configura (clave de primer nivel, `components: [...]` o una ruta
  `comun/components/<dir>`), más lo que esos cargan por AUTO_LOAD -> comun/components/<dir>/
- `comun/docs/<x>.md` en un md               -> docs/<x>.md y su par docs/<x>.en.md, con los links que salen de
  la copia vueltos texto
- siempre: recipes/secrets.example.yaml      -> Nodos/<Nodo>/secrets.example.yaml
- siempre: la versión del archivo VERSION    -> `version:` del bloque `project:` de cada receta del nodo
Lo común se edita en la raíz; comun/ se regenera (compile_all.ps1, flash.ps1 y validar_recetas.sh lo corren solos).
Los nodos se registran por carpeta: Nodos/Aire se descubre automáticamente, igual que los demás; no hay lista fija.

Además, sin --check, crea el Nodos/<Nodo>/secrets.yaml que falte (git lo ignora): una sola línea que apunta a
recipes/secrets.yaml, así las claves viven en un lugar y un clone nuevo compila y graba sin copiarlas a mano.
"""
import re
import sys
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]
NODOS = RAIZ / 'Nodos'
COMPONENTES = RAIZ / 'components'
IGNORAR = {'__pycache__'}
SECRETS_ENLACE = b'!include ../../recipes/secrets.yaml\n'
VERSION = (RAIZ / 'VERSION').read_text(encoding='utf-8').strip()
PROJECT_VERSION = re.compile(r'^(  project:\r?\n(?:    .*\r?\n)*?    version: ")([^"]*)(")', re.M)
LEEME = ("# comun/\n\nCopia de las partes de Canopilot que comparten todos los nodos: componentes de ESPHome, paquetes "
         "de receta y documentación general. Está acá para que esta carpeta compile sola. Se regenera desde el "
         "repositorio de Canopilot: los cambios se hacen allá, no en esta copia.\n\n"
         "A copy of the Canopilot parts every node shares: ESPHome components, recipe packages and general "
         "documentation. It is here so this folder builds on its own. It is regenerated from the Canopilot "
         "repository: make changes there, not in this copy.\n")


def archivos(base):
    return sorted(p for p in base.rglob('*') if p.is_file() and not IGNORAR & set(p.relative_to(base).parts))


def propios(nodo, patron):
    return [p for p in nodo.rglob(patron) if 'comun' not in p.relative_to(nodo).parts
            and '.esphome' not in p.relative_to(nodo).parts]


def auto_load(nombre):
    init = COMPONENTES / nombre / '__init__.py'
    m = re.search(r'^AUTO_LOAD\s*=\s*\[([^\]]*)\]', init.read_text(encoding='utf-8'), re.M) if init.is_file() else None
    return re.findall(r'"(\w+)"|\'(\w+)\'', m.group(1)) if m else []


def componentes(textos):
    hay = {p.name for p in COMPONENTES.iterdir() if p.is_dir()}
    usados = set()
    for t in textos:
        usados |= {k for k in re.findall(r'^(\w+):', t, re.M) if k in hay}
        for lista in re.findall(r'components:\s*\[([^\]]*)\]', t):
            usados |= {k.strip() for k in lista.split(',') if k.strip() in hay}
        usados |= {k for k in re.findall(r'comun/components/(\w+)', t) if k in hay}
    pendientes = list(usados)
    while pendientes:
        for par in auto_load(pendientes.pop()):
            k = par[0] or par[1]
            if k in hay and k not in usados:
                usados.add(k)
                pendientes.append(k)
    return sorted(usados)


def doc_suelto(texto, vendorizados):
    # Un link que sale de la copia (a otro nodo, a otro doc no copiado) queda como texto.
    def cambiar(m):
        destino = m.group(2).split('#')[0]
        queda = destino == '' or destino.startswith(('http://', 'https://')) or destino in vendorizados
        return m.group(0) if queda else m.group(1)
    return re.sub(r'\[([^\]]+)\]\(([^)\s]+)\)', cambiar, texto)


def esperado(nodo):
    """{ruta relativa al nodo: bytes} de todo lo que se genera."""
    yamls = [p.read_text(encoding='utf-8') for p in propios(nodo, '*.yaml') if not p.name.startswith('secrets')]
    mds = [p.read_text(encoding='utf-8') for p in propios(nodo, '*.md')]
    salida = {'secrets.example.yaml': (RAIZ / 'recipes/secrets.example.yaml').read_bytes()}
    paquetes = sorted({x for t in yamls for x in re.findall(r'comun/packages/([\w.-]+\.yaml)', t)})
    for x in paquetes:
        salida[f'comun/packages/{x}'] = (RAIZ / 'recipes/packages' / x).read_bytes()
    if any('comun/components' in t for t in yamls):
        for c in componentes(yamls):
            for f in archivos(COMPONENTES / c):
                salida[f'comun/components/{c}/{f.relative_to(COMPONENTES / c).as_posix()}'] = f.read_bytes()
    docs = {x for t in mds for x in re.findall(r'comun/docs/([\w.-]+\.md)', t)}
    # Cada doc va con su par en el otro idioma (X.md y X.en.md), si existe.
    docs = sorted(docs | {y for x in docs for y in [x[:-6] + '.md' if x.endswith('.en.md') else x[:-3] + '.en.md']
                          if (RAIZ / 'docs' / y).is_file()})
    for x in docs:
        texto = (RAIZ / 'docs' / x).read_text(encoding='utf-8')
        salida[f'comun/docs/{x}'] = doc_suelto(texto, set(docs)).encode('utf-8')
    if len(salida) > 1:
        salida['comun/LEEME.md'] = LEEME.encode('utf-8')
    return salida


def versiones(nodo):
    """{receta: texto corregido} de las recetas del nodo cuyo `project:` no dice la versión de VERSION."""
    salida = {}
    for p in propios(nodo, '*.yaml'):
        with open(p, encoding='utf-8', newline='') as f:
            texto = f.read()
        nuevo = PROJECT_VERSION.sub(lambda m: m.group(1) + VERSION + m.group(3), texto)
        if nuevo != texto:
            salida[p] = nuevo
    return salida


def main():
    check = '--check' in sys.argv[1:]
    distintos = 0
    for nodo in sorted(p for p in NODOS.iterdir() if p.is_dir()):
        quiero = esperado(nodo)
        comun = nodo / 'comun'
        sobran = [f for f in archivos(comun) if f.relative_to(nodo).as_posix() not in quiero] if comun.is_dir() else []
        cambian = [r for r, b in quiero.items() if not (nodo / r).is_file() or (nodo / r).read_bytes() != b]
        recetas = versiones(nodo)
        distintos += len(sobran) + len(cambian) + len(recetas)
        if check:
            for r in cambian:
                print(f'distinto  {nodo.name}/{r}')
            for f in sobran:
                print(f'sobra     {nodo.name}/{f.relative_to(nodo).as_posix()}')
            for p in recetas:
                print(f'versión   {nodo.name}/{p.relative_to(nodo).as_posix()}: project.version no es {VERSION}')
            continue
        for r in cambian:
            (nodo / r).parent.mkdir(parents=True, exist_ok=True)
            (nodo / r).write_bytes(quiero[r])
        for p, texto in recetas.items():
            with open(p, 'w', encoding='utf-8', newline='') as f:
                f.write(texto)
            print(f'versión {nodo.name}/{p.relative_to(nodo).as_posix()} -> {VERSION}')
        for f in sobran:
            f.unlink()
        secrets = nodo / 'secrets.yaml'
        if any(nodo.glob('*.yaml')) and not secrets.exists():
            secrets.write_bytes(SECRETS_ENLACE)
        if comun.is_dir():
            for d in sorted((d for d in comun.rglob('*') if d.is_dir()), key=lambda d: len(d.parts), reverse=True):
                if not any(d.iterdir()):
                    d.rmdir()
        print(f'ok {nodo.name}: {len(quiero)} archivos, {len(cambian)} escritos, {len(sobran)} borrados')
    if check:
        print(f'nodos: {distintos} diferencias')
        sys.exit(1 if distintos else 0)


if __name__ == '__main__':
    main()
