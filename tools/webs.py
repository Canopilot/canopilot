"""Arma la web de cada nodo: artifacts/<nodo>/fuente.html -> Nodos/<Nodo>/web.html.

La web final vive en la carpeta del nodo y se abre sola: CSS, motor e imágenes van adentro (los esquemas de
Nodos/<Nodo>/diagramas/ o de guias/img/ como data: URI, PNG o SVG, con su .en.svg si lo hay) y no carga nada de afuera.
La carpeta del nodo se comparte tal cual.
Cada fuente lleva /*BASE_CSS*/ dentro de <style> (va web/sistema.css, el sistema visual que comparte con la web del
master, y después artifacts/_base/base.css) y /*MOTOR*/ al final de su <script>, después de sus datos.
Si la web sale con un dato de una instalación concreta o con una referencia a otro archivo, falla.

    python tools/webs.py            # arma todas
    python tools/webs.py co2 riego  # sólo esas
    python tools/webs.py --check    # no escribe; sale 1 si alguna web.html no coincide con su fuente o si a algún
                                    # texto le falta el inglés (tools/idioma.py)
"""
import base64
import re
import sys
from pathlib import Path

import idioma

REPO = Path(__file__).resolve().parent.parent
RAIZ = REPO / "artifacts"
BASE = RAIZ / "_base"
NODOS = {p.name.lower(): p for p in (REPO / "Nodos").iterdir() if p.is_dir()}
# Lo que no puede aparecer en una web compartida (IPs de la LAN, puertos fijos, rutas de una PC).
PROHIBIDO = [r"192\.168\.", r"\bCOM\d\b", r"[A-Za-z]:\\\\?Users", r"/c/Users"]
# Abierta suelta (doble clic) no hay quien le ponga la cabecera: sin charset, los acentos pueden salir mal. El idioma
# se elige antes de dibujar, así no se ve un idioma y después el otro: lo guardado o, la primera vez, el del navegador.
CABECERA = ('<!doctype html>\n<html lang="es">\n<meta charset="utf-8">\n'
            '<meta name="viewport" content="width=device-width, initial-scale=1">\n'
            "<script>(function(){var i;try{i=JSON.parse(localStorage.getItem('cp-web:idioma'))}catch(e){}"
            "document.documentElement.lang=i==='es'||i==='en'?i:/^es\\b/i.test(navigator.language||'')?'es':'en'})()</script>\n")
# Referencias a otro archivo o a la red: la web tiene que abrirse sola. url(#id) apunta adentro del mismo SVG.
EXTERNO = [r"<link\b", r"""\bsrc=["'](?!data:)""", r"""\bhref=["'](?!#|https?://)""",
           r"url\((?!['\"]?(?:data:|#))", r"@import"]
MIME = {".png": "image/png", ".svg": "image/svg+xml"}


def paleta_igual() -> None:
    # Las figuras de las webs y las de tools/diagramas usan la misma paleta: cada --c-* de base.css es un valor de C en
    # estilo.mjs. Si uno cambia sin el otro, falla.
    estilo = (REPO / "tools" / "diagramas" / "estilo.mjs").read_text(encoding="utf-8")
    c = dict(re.findall(r"(\w+): '(#[0-9A-Fa-f]{6})'", re.search(r"export const C = \{(.*?)\n\};", estilo, re.S).group(1)))
    css = re.findall(r"--c-(\w+):(#[0-9A-Fa-f]{6})", (BASE / "base.css").read_text(encoding="utf-8"))
    malos = [f"--c-{k}" for k, v in css if c.get(k, "").lower() != v.lower()]
    if not css or malos:
        sys.exit(f"base.css: {malos or 'sin --c-*'} no coincide con C de tools/diagramas/estilo.mjs")


def embeber(html: str, carpeta: Path) -> str:
    # Un nombre suelto sale de Nodos/<Nodo>/diagramas/; una ruta (guias/img/x.svg), del repo. Si al lado hay un .en.svg,
    # va también en data-src-en y el motor lo pone en src cuando la web está en inglés.
    def uri(archivo: Path) -> str:
        return f"data:{MIME[archivo.suffix]};base64,{base64.b64encode(archivo.read_bytes()).decode()}"

    def imagen(m: re.Match) -> str:
        ruta = m.group(1)
        archivo = REPO / ruta if "/" in ruta else carpeta / "diagramas" / ruta
        if not archivo.is_file():
            sys.exit(f"{carpeta.name}: falta {archivo.relative_to(REPO).as_posix()}")
        en = archivo.with_suffix(".en" + archivo.suffix)
        return f'src="{uri(archivo)}"' + (f' data-src-en="{uri(en)}"' if en.is_file() else "")
    return re.sub(r'src="((?:[\w-]+/)*[\w.-]+\.(?:png|svg))"', imagen, html)


def armar(nodo: str) -> str:
    fuente = (RAIZ / nodo / "fuente.html").read_text(encoding="utf-8")
    for marca in ("/*BASE_CSS*/", "/*MOTOR*/"):
        if fuente.count(marca) != 1:
            sys.exit(f"{nodo}: {marca} tiene que estar una vez")
    carpeta = NODOS[nodo]
    css = (REPO / "web" / "sistema.css").read_text(encoding="utf-8").rstrip("\n") + "\n" + \
        (BASE / "base.css").read_text(encoding="utf-8").rstrip("\n")
    html = (fuente.replace("/*BASE_CSS*/", css)
                  .replace("/*MOTOR*/", (BASE / "motor.js").read_text(encoding="utf-8").rstrip("\n")))
    # Cada «Ver» de una prueba apunta a un problema o a una sección: si no existe, el motor dibuja un enlace muerto.
    destinos = set(re.findall(r"\{id: '([\w-]+)', e: '", html)) | set(re.findall(r'<section id="([\w-]+)"', html))
    muertos = sorted(set(re.findall(r"\bver: '([\w-]+)'", fuente)) - destinos)
    if muertos:
        sys.exit(f"{nodo}: «Ver» sin problema ni sección: {muertos}")
    # El banco se arma en el orden en que se hace: si sus números no crecen, el que lo sigue va saltando de prueba en
    # prueba. Sólo cuando todos los ids son números (1, 1.0b, 1.7c); los de nombre (Clima) no tienen orden que cuidar.
    banco = re.search(r"\n  banco: \[\n(.*?)\n  \],", fuente, re.S)
    ids = re.findall(r"\{id: '([^']+)', t: \{", banco.group(1)) if banco else []
    numeros = [re.fullmatch(r"(\d+(?:\.\d+)*)([a-z]?)", i) for i in ids]
    if ids and all(numeros):
        claves = [(tuple(int(x) for x in m.group(1).split(".")), m.group(2)) for m in numeros]
        saltos = [f"{a} → {b}" for a, b, ka, kb in zip(ids, ids[1:], claves, claves[1:]) if kb <= ka]
        if saltos:
            sys.exit(f"{nodo}: el banco no va en orden creciente: {saltos}")
    malos = [p for p in PROHIBIDO if re.search(p, html)]
    if malos:
        sys.exit(f"{nodo}: dato de instalación en la web: {malos}")
    html = embeber(html, carpeta)
    afuera = [p for p in EXTERNO if re.search(p, html)]
    if afuera:
        sys.exit(f"{nodo}: la web depende de otro archivo: {afuera}")
    if not html.lstrip().lower().startswith("<!doctype"):
        html = CABECERA + html
    return html


args = [a for a in sys.argv[1:] if a != "--check"]
check = "--check" in sys.argv[1:]
nodos = args or sorted(p.parent.name for p in RAIZ.glob("*/fuente.html"))
distintas = 0
paleta_igual()
for n in nodos:
    html = armar(n)
    salida = NODOS[n] / "web.html"
    if check:
        if not salida.is_file() or salida.read_text(encoding="utf-8") != html:
            print(f"distinta {salida.relative_to(REPO).as_posix()}")
            distintas += 1
        continue
    salida.write_text(html, encoding="utf-8", newline="\n")
    print(f"ok {salida.relative_to(REPO).as_posix()} ({len(html.encode('utf-8')) // 1024} KB)")
if check:
    sin_ingles = idioma.faltan()
    for f, tipo, i, j, es, _ in sin_ingles:
        print(f"sin inglés: {f.relative_to(REPO).as_posix()}: {es[:80]}")
    print(f"webs: {distintas} distintas, {len(sin_ingles)} textos sin inglés (python tools/idioma.py faltan)")
    sys.exit(1 if distintas or sin_ingles else 0)
