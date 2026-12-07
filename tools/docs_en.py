"""Docs en dos idiomas: X.md en castellano y X.en.md en inglés, con la misma estructura.

    python tools/docs_en.py check [X.md ...]   # pares: estructura, números, enlaces y anclas; sin args, todos
    python tools/docs_en.py selector           # la línea de idioma arriba de cada par (idempotente)
    python tools/docs_en.py enlazar            # en los .en.md: enlaces a los .en.md y anclas traducidas

El inglés copia la estructura del castellano: mismos títulos (en el mismo orden y nivel), mismas filas de tabla,
mismos ítems de lista y mismos bloques de código (sólo cambian los comentarios; los bloques text son prosa traducible).
Eso deja traducir las anclas por posición: el título n del castellano es el título n del inglés. Nombres de entidades del firmware («Puerta corta CO2») van literales: el master los busca por nombre. Glosario: tools/glosario.tsv.
"""
import re
import subprocess
import sys
import unicodedata
from collections import Counter
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
FUERA = ('/comun/', 'third_party/', 'node_modules/', '.github/')
# Plantillas que tools/sitio.mjs vuelve llms.txt: sin línea de idioma (el formato empieza con el título) y con
# destinos {{marcador}} que se completan al armar el sitio.
SIN_SELECTOR = ('sitio/llms.md',)
SELECTOR_ES = '**Español** · [English]({en})'
SELECTOR_EN = '[Español]({es}) · **English**'
SELECTOR_RE = re.compile(r'^(\*\*Español\*\* · \[English\]\([^)]*\)|\[Español\]\([^)]*\) · \*\*English\*\*)\n\n?')
ENLACE_RE = re.compile(r'(\]\()([^)\s]+)(\))')
FENCE_RE = re.compile(r'^(```|~~~)')


def castellanos():
    salida = subprocess.run(['git', 'ls-files', '--cached', '--others', '--exclude-standard', '*.md'], cwd=REPO, capture_output=True, text=True, check=True).stdout
    return [REPO / p for p in sorted(set(salida.splitlines())) if (REPO / p).is_file() and not p.endswith('.en.md') and not any(f in '/' + p for f in FUERA)]


def en_de(es):
    return es.with_name(es.name[:-3] + '.en.md')


def leer(p):
    with open(p, encoding='utf-8', newline='') as f:
        return f.read()


def escribir(p, texto):
    with open(p, 'w', encoding='utf-8', newline='') as f:
        f.write(texto)


def sin_selector(texto):
    return SELECTOR_RE.sub('', texto, count=1)


def slug(titulo):
    """Ancla de un título como la arma GitHub."""
    t = re.sub(r'`([^`]*)`', r'\1', titulo)
    t = re.sub(r'!?\[([^\]]*)\]\([^)]*\)', r'\1', t)
    t = re.sub(r'<[^>]+>', '', t).strip().lower()
    t = ''.join(c for c in t if c in ' -_' or unicodedata.category(c)[0] in 'LN')
    return t.replace(' ', '-')


def partes(texto):
    """Títulos, bloques de código, filas de tabla, ítems de lista y enlaces, fuera de los bloques de código."""
    titulos, codigos, filas, items, enlaces = [], [], 0, 0, []
    codigo = None
    for linea in sin_selector(texto).split('\n'):
        if FENCE_RE.match(linea.strip()):
            if codigo is None:
                codigo = []
                es_texto = linea.strip() in ('```text', '~~~text')
            else:
                codigos.append([] if es_texto else codigo)
                codigo = None
            continue
        if codigo is not None:
            codigo.append(linea)
            continue
        m = re.match(r'^(#{1,6})\s+(.*?)\s*#*\s*$', linea)
        if m:
            titulos.append((len(m.group(1)), m.group(2)))
        if re.match(r'^\s*\|', linea) and not re.match(r'^\s*\|[\s:|-]+\|\s*$', linea):
            filas += 1
        if re.match(r'^\s*([-*+]|\d+\.)\s+', linea):
            items += 1
        enlaces += [m.group(2) for m in ENLACE_RE.finditer(linea)]
    return titulos, codigos, filas, items, enlaces


def anclas(texto):
    vistas, salida = {}, []
    for _, t in partes(texto)[0]:
        s = slug(t)
        n = vistas.get(s, 0)
        vistas[s] = n + 1
        salida.append(s if n == 0 else f'{s}-{n}')
    # Anclas a mano (<a id="...">) también valen.
    return salida + re.findall(r'<a (?:id|name)="([^"]+)"', texto)


def sin_comentarios(codigo):
    # Fuera las líneas de comentario y los comentarios al final de línea (` # ...`, ` // ...`): se traducen.
    return [re.sub(r'\s+(#|//)\s.*$', '', l) for l in codigo if not re.match(r'^\s*(#|//|;|REM\b)', l)]


def numeros(texto):
    t = re.sub(r'(?<=\d),(?=\d)', '.', sin_selector(texto))
    t = re.sub(r'\]\([^)]*\)', ']', t)  # rutas de enlaces: no son datos
    return Counter(re.findall(r'\d+(?:\.\d+)*', t))


def destino_ok(origen, destino):
    """None si el enlace resuelve; si no, el motivo."""
    if re.match(r'^[a-z]+:', destino) or destino.startswith(('/', '{{')):
        return None
    ruta, _, ancla = destino.partition('#')
    archivo = (origen.parent / ruta).resolve() if ruta else origen
    if not archivo.exists():
        return 'no existe ' + ruta
    if ancla and archivo.suffix == '.md' and ancla not in anclas(leer(archivo)):
        return f'no hay ancla #{ancla} en {archivo.relative_to(REPO).as_posix()}'
    return None


def check(lista):
    problemas = 0

    def mal(p, texto):
        nonlocal problemas
        problemas += 1
        print(f'{p.relative_to(REPO).as_posix()}: {texto}')

    for es in lista:
        en = en_de(es)
        if not en.exists():
            mal(es, 'falta el inglés')
            continue
        tes, ten = leer(es), leer(en)
        a, b = partes(tes), partes(ten)
        if [n for n, _ in a[0]] != [n for n, _ in b[0]]:
            mal(en, f'títulos distintos: {len(a[0])} en castellano, {len(b[0])} en inglés (o de otro nivel)')
        if len(a[1]) != len(b[1]):
            mal(en, f'bloques de código: {len(a[1])} en castellano, {len(b[1])} en inglés')
        else:
            for i, (x, y) in enumerate(zip(a[1], b[1])):
                if sin_comentarios(x) != sin_comentarios(y):
                    mal(en, f'el bloque de código {i + 1} cambió (fuera de los comentarios)')
        if a[2] != b[2]:
            mal(en, f'filas de tabla: {a[2]} en castellano, {b[2]} en inglés')
        if a[3] != b[3]:
            mal(en, f'ítems de lista: {a[3]} en castellano, {b[3]} en inglés')
        if len(a[4]) != len(b[4]):
            mal(en, f'enlaces: {len(a[4])} en castellano, {len(b[4])} en inglés')
        # Cuántas veces aparece cada número: el inglés no pierde ninguno ni trae uno nuevo (un 2026.8.2 vuelto 2026.8.3
        # no se esconde atrás del 2 de CO2). Puede repetir uno que ya está: la glosa «Salida 6 (output 6)».
        ne, ni = numeros(tes), numeros(ten)
        distintos = sorted({x for x in ne | ni if ne[x] > ni[x] or not ne[x]}, key=lambda x: [int(p) for p in x.split('.')])
        if distintos:
            mal(en, 'números distintos (veces en castellano → en inglés): '
                + ' '.join(f'{x} ({ne[x]} → {ni[x]})' for x in distintos[:20]))
        for p, texto in ((es, tes), (en, ten)):
            for d in partes(texto)[4]:
                motivo = destino_ok(p, d)
                if motivo:
                    mal(p, f'enlace roto ({d}): {motivo}')
            if not SELECTOR_RE.match(texto) and es.relative_to(REPO).as_posix() not in SIN_SELECTOR:
                mal(p, 'falta la línea de idioma (python tools/docs_en.py selector)')
    print(f'docs_en: {len(lista)} pares, {problemas} problemas')
    return problemas == 0


def selector():
    for es in castellanos():
        en = en_de(es)
        if not en.exists() or es.relative_to(REPO).as_posix() in SIN_SELECTOR:
            continue
        escribir(es, SELECTOR_ES.format(en=en.name) + '\n\n' + sin_selector(leer(es)))
        escribir(en, SELECTOR_EN.format(es=es.name) + '\n\n' + sin_selector(leer(en)))


def enlazar():
    for es in castellanos():
        en = en_de(es)
        if not en.exists():
            continue
        texto = leer(en)

        def cambiar(m):
            destino = m.group(2)
            if re.match(r'^[a-z]+:', destino) or destino.startswith('/'):
                return m.group(0)
            ruta, _, ancla = destino.partition('#')
            if ruta == es.name:  # el selector y cualquier enlace al propio castellano quedan
                return m.group(0)
            archivo_es = (es.parent / ruta).resolve() if ruta else es
            archivo_en = en_de(archivo_es) if archivo_es.suffix == '.md' and not ruta.endswith('.en.md') else None
            if ruta and (archivo_en is None or not archivo_en.exists()):
                return m.group(0)
            nueva = (ruta[:-3] + '.en.md') if ruta else ''
            if ancla:
                viejas, nuevas = anclas(leer(archivo_es)), anclas(leer(archivo_en if ruta else en))
                if ancla in viejas and len(viejas) == len(nuevas):
                    ancla = nuevas[viejas.index(ancla)]
            return m.group(1) + nueva + ('#' + ancla if ancla else '') + m.group(3)

        escribir(en, ENLACE_RE.sub(cambiar, texto))


if __name__ == '__main__':
    sys.stdout.reconfigure(encoding='utf-8')
    orden =sys.argv[1] if len(sys.argv) > 1 else 'check'
    if orden == 'check':
        args = [Path(a).resolve() for a in sys.argv[2:]]
        sys.exit(0 if check(args or castellanos()) else 1)
    elif orden == 'selector':
        selector()
    elif orden == 'enlazar':
        enlazar()
    else:
        sys.exit(__doc__)
