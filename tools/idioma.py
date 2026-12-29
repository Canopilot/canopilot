"""El inglés de las webs de los nodos: qué texto en castellano no lo tiene todavía, y cómo agregárselo.

En artifacts/<nodo>/fuente.html cada texto va en los dos idiomas:
- en NODO (y en los problemas comunes de artifacts/_base/motor.js), como {es: '…', en: '…'};
- en la prosa de <main id="guia">, el contenido de cada bloque va dos veces, en <span lang="es"> y <span lang="en">
  (<tspan> adentro de un SVG); alt, title y aria-label en inglés van en data-alt-en, data-title-en y data-aria-label-en.
Los textos del motor y de los widgets van con L('…', '…') y no pasan por acá.

    python tools/idioma.py faltan                 # lista lo que no tiene inglés (tools/webs.py --check falla si hay)
    python tools/idioma.py faltan pendientes.tsv  # además lo escribe como «id<TAB>texto», uno por texto distinto
    python tools/idioma.py aplicar pendientes.tsv traducido.tsv   # traducido.tsv: «id<TAB>inglés», con esos id

Un texto suelto (fuera de un bloque, o junto a bloques adentro de otro) no se puede duplicar solo: se lista como
«suelto» y hay que meterlo a mano en un bloque.
"""
import re
import sys
from html.parser import HTMLParser
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
FUENTES = REPO / "artifacts"
MOTOR = FUENTES / "_base" / "motor.js"

# Dónde hay texto en NODO: '*' es cualquier clave, '#' cualquier índice y una tupla, cualquiera de esas.
TEXTO_NODO = [
    ("nombre",), ("tokens", "*"), ("noEntra", "*"), ("redes", "*", "n"),
    ("pines", "*", ("corto", "t", "va", "nota", "falla")),
    ("conex", "#", ("t", "intro", "pie", "masT", "mas")), ("conex", "#", "cols", "#"),
    ("conex", "#", "filas", "#", (1, 2, 3)),
    ("conex", "#", "figOpc", ("titulo", "pie", "ve")), ("conex", "#", "figOpc", "nombres", "#"),
    ("conex", "#", "figOpc", "#", ("titulo", "pie", "ve")), ("conex", "#", "figOpc", "#", "nombres", "#"),
    ("materiales", "#", "g"), ("materiales", "#", "items", "#", (1, 2, 3)),
    ("grabar", "#", ("t", "p", "bien", "masT", "mas")), ("ajustes", "#", (1, 2)),
    ("banco", "#", ("t", "hacer", "bien")),
    ("tarjetas", "#", ("ch", "g", "que", "suelto", "sueltoT")), ("tarjetas", "#", "meta", "#"),
    ("fallas", "#", (0, 1, 2)), ("problemas", "#", ("s", "p", "mas")), ("problemas", "#", "c", "#", (0, 1)),
    ("pendiente", "#", (0, 1)),
]
TEXTO_PROB = [("#", ("s", "p", "mas")), ("#", "c", "#", (0, 1))]
BLOQUES = {"h1", "h2", "h3", "h4", "h5", "p", "li", "dt", "dd", "th", "td", "summary", "figcaption", "caption", "label",
           "text"}
SPAN_BLOQUE = {"chip", "ceja"}
VACIOS = {"img", "input", "br", "hr", "meta", "link", "wbr", "source", "col", "area"}
ATRIBUTOS = ("alt", "title", "aria-label")


UNIDAD = re.compile(r"\d+(?:[.,]\d+)?\s*(?:[kMmµun]?(?:Ω|V|A|W|F|Hz)|ms|s|h|min|mm|cm|m|dBm|ppm|°C|%)(?!\w)")


def necesita(texto: str) -> bool:
    """Lleva palabras: sin {{claves}}, <code>, etiquetas, números hexa ni medidas (10 kΩ, 5 V), queda alguna minúscula."""
    t = re.sub(r"\{\{[^}]*\}\}", " ", texto)
    t = re.sub(r"<code\b.*?</code>", " ", t, flags=re.S)
    t = re.sub(r"<[^>]*>|&[#\w]+;", " ", t)
    t = UNIDAD.sub(" ", re.sub(r"\b0x[0-9A-Fa-f]+\b", " ", t))
    return bool(re.search(r"[a-záéíóúñü]", t))


# ------------------------------------------------------------------------------------------- literales de JS
class Nodo:
    def __init__(self, tipo, valor, ini, fin):
        self.tipo, self.valor, self.ini, self.fin = tipo, valor, ini, fin


def _tokens(s: str, i: int):
    escapes = {"n": "\n", "t": "\t", "\\": "\\", "'": "'", '"': '"', "/": "/"}
    while i < len(s):
        c = s[i]
        if c in " \t\r\n":
            i += 1
        elif s.startswith("//", i):
            i = s.index("\n", i)
        elif s.startswith("/*", i):
            i = s.index("*/", i) + 2
        elif c in "{}[]:,":
            yield c, c, i, i + 1
            i += 1
        elif c in "'\"":
            j, buf = i + 1, []
            while s[j] != c:
                if s[j] == "\\":
                    buf.append(escapes.get(s[j + 1], s[j + 1]))
                    j += 2
                else:
                    buf.append(s[j])
                    j += 1
            yield "str", "".join(buf), i, j + 1
            i = j + 1
        else:
            m = re.compile(r"-?(?:0x[0-9a-fA-F]+|\d+(?:\.\d+)?)|[A-Za-z_$][\w$]*").match(s, i)
            if not m:
                raise ValueError(f"no es un literal: {s[i:i + 40]!r}")
            v = m.group()
            yield ("num" if v[0] in "-0123456789" else "id"), v, i, m.end()
            i = m.end()


def literal(s: str, ini: int) -> Nodo:
    """El objeto o arreglo literal de JS que empieza en s[ini]: claves sin comillas, strings, números, true/false."""
    toks = _tokens(s, ini)

    def valor(t):
        tipo, v, a, b = t
        if tipo == "{":
            pares = []
            while True:
                k = next(toks)
                if k[0] == "}":
                    return Nodo("obj", pares, a, k[3])
                clave = int(k[1], 0) if k[0] == "num" else k[1]
                if next(toks)[0] != ":":
                    raise ValueError(f"falta ':' después de {clave!r}")
                pares.append((clave, valor(next(toks))))
                sep = next(toks)
                if sep[0] == "}":
                    return Nodo("obj", pares, a, sep[3])
                if sep[0] != ",":
                    raise ValueError(f"se esperaba ',' o '}}' en {s[sep[2]:sep[2] + 40]!r}")
        if tipo == "[":
            items = []
            while True:
                t2 = next(toks)
                if t2[0] == "]":
                    return Nodo("arr", items, a, t2[3])
                items.append(valor(t2))
                sep = next(toks)
                if sep[0] == "]":
                    return Nodo("arr", items, a, sep[3])
                if sep[0] != ",":
                    raise ValueError(f"se esperaba ',' o ']' en {s[sep[2]:sep[2] + 40]!r}")
        if tipo in ("str", "num", "id"):
            return Nodo(tipo, v, a, b)
        raise ValueError(f"token inesperado {v!r}")
    return valor(next(toks))


def _coincide(regla, ruta) -> bool:
    if len(regla) != len(ruta):
        return False
    for r, p in zip(regla, ruta):
        if r == "*" and isinstance(p, str) or r == "#" and isinstance(p, int):
            continue
        if isinstance(r, tuple) and p in r or r == p:
            continue
        return False
    return True


def es_par(n: Nodo) -> bool:
    return n.tipo == "obj" and {k for k, _ in n.valor} >= {"es"}


def textos(n: Nodo, reglas, ruta=()):
    """Los strings de texto (Nodo) de un literal, según las reglas. Un par {es, en} completo no cuenta."""
    if any(_coincide(r, ruta) for r in reglas):
        yield from _hojas(n)
        return
    if n.tipo == "obj":
        for k, v in n.valor:
            yield from textos(v, reglas, ruta + (k,))
    elif n.tipo == "arr":
        for i, v in enumerate(n.valor):
            yield from textos(v, reglas, ruta + (i,))


def _hojas(n: Nodo):   # un texto, o un objeto por placa con textos adentro
    if n.tipo == "str":
        if necesita(n.valor):
            yield n
    elif n.tipo == "obj" and es_par(n):
        if not any(k == "en" for k, _ in n.valor):
            yield from _hojas(dict(n.valor)["es"])
    elif n.tipo == "obj":
        for _, v in n.valor:
            yield from _hojas(v)


def bloque_js(texto: str, nombre: str) -> Nodo:
    m = re.search(rf"\bconst {nombre} = ", texto)
    if not m:
        raise ValueError(f"no está const {nombre}")
    return literal(texto, m.end())


# ---------------------------------------------------------------------------------------------- prosa
class _Hojas(HTMLParser):
    def __init__(self, texto: str):
        super().__init__(convert_charrefs=False)
        self.texto = texto
        self.lineas = [0] + [m.end() for m in re.finditer("\n", texto)]
        self.pila, self.hojas, self.atributos, self.datos = [], [], [], []

    def handle_startendtag(self, tag, attrs):   # <x/>: sin apilar ni desapilar
        self.handle_starttag(tag, attrs)

    def handle_data(self, data):
        if data.strip() and not any(e["lang"] for e in self.pila) and not (self.pila and self.pila[-1]["tag"] in (
                "code", "kbd", "pre")):
            bloque = next((e for e in reversed(self.pila) if e["bloque"]), None)
            self.datos.append((self._pos(), data, bloque))

    def sueltos(self):
        """Texto que no queda adentro de un bloque hoja: no se puede duplicar solo."""
        return [(i, d) for i, d, b in self.datos if (b is None or b["hijos"]) and necesita(d)]

    def _pos(self) -> int:
        linea, col = self.getpos()
        return self.lineas[linea - 1] + col

    def handle_starttag(self, tag, attrs):
        ini = self._pos()
        crudo = self.get_starttag_text()
        a = dict(attrs)
        en_otro = any(e["lang"] for e in self.pila) or "lang" in a
        for nombre in ATRIBUTOS:
            v = a.get(nombre)
            if v and necesita(v) and f"data-{nombre}-en" not in a and not en_otro:
                self.atributos.append((nombre, v, ini, ini + len(crudo)))
        if tag in VACIOS or crudo.endswith("/>"):
            return
        bloque = tag in BLOQUES or tag == "span" and set((a.get("class") or "").split()) & SPAN_BLOQUE
        if bloque:
            for e in self.pila:
                e["hijos"] = True
        self.pila.append({"tag": tag, "ini": ini + len(crudo), "bloque": bloque, "hijos": False,
                          "lang": en_otro, "svg": tag == "text"})

    def handle_endtag(self, tag):
        fin = self._pos()
        while self.pila:
            e = self.pila.pop()
            if e["tag"] == tag:
                break
        else:
            return
        if e["bloque"] and not e["hijos"] and not e["lang"]:
            contenido = self.texto[e["ini"]:fin]
            if necesita(contenido) and 'lang="' not in contenido:
                self.hojas.append((e["ini"], fin, e["svg"]))


def prosa(texto: str):
    """Lo que no tiene inglés en <main id="guia">: bloques [(ini, fin, svg)], atributos [(atributo, valor, ini,
    fin_tag)] y texto suelto [(ini, texto)]."""
    a = texto.find('<main id="guia">')
    b = texto.find("</main>", a)
    if a < 0 or b < 0:
        return [], [], []
    p = _Hojas(texto[:b])
    p.feed(texto[:b])
    return ([h for h in p.hojas if h[0] > a], [x for x in p.atributos if x[2] > a],
            [x for x in p.sueltos() if x[0] > a])


# --------------------------------------------------------------------------------------------- la web del master
# web/src/*.js: cada texto que se ve va como L("castellano", "inglés"). Lo que no es texto (claves, comparaciones,
# rutas de la API, selectores, clases, el primer argumento de h) lo saltea el contexto; lo poco que el contexto no ve
# (nombres de entidades de los nodos, cabeceras HTTP) va en NO_UI.
MASTER = REPO / "web" / "src"
NO_UI = {
    " max prendido", " min apagado", " min prendido", "\"] .tramo[data-desde=\"", "#app [data-equipos-vacio]",
    "#nav a", "#nav a.on", "(prefers-color-scheme: dark)", "/cp/api/cameras/${id}/photos/${date}/${file}", "1 h",
    "24 h", "7 d", "8 h", "AUTO", "AUTO-", "Band", "Banda", "CO2", "CO₂", "Calibrar CO2", "Chat", "Color",
    "Content-Type", "Control", "ESPHome", "ESPHome ", "English", "Escalonar lámparas", "Español",
    "Firmware ", "Flotantes instalados", "GET", "Host", "IP", "Luces dim", "Lámparas",
    "M-2 2 L2 -2 M0 9 L9 0 M7 11 L11 7", "Manual", "Manual ", "Manual · ", "No", "OFF", "OK", "ON", "POST",
    "Puerta corta CO2", "Reiniciar", "Selector", "Sensor", "Sensor ", "Shelly", "Stop ", "Stop \\u23f9 ", "T00:00:00Z",
    "Tasmota", "Telegram", "Telegram: ", "Temp", "UTC", "VPD", "VPD (kPa)", "Valvula CO2", "Zigbee2MQTT",
    "connection bad", "max prendido", "min apagado", "min prendido", "piso apagado", "notice error", "pill bad", "pill off",
    "pill ok", "pill warn", "rotate(-90 12 ", "use strict", "var(--accent, #5b8)", "zona min abierta",
    "zona:${n}:bloque:${id}:",
    # Claves comparadas en código (como Banda/Band) y símbolos iguales en los dos idiomas.
    "Diferencia", "Difference", "ON = ", " · CH", " L/min", "Plan",
    # Identidades ESPHome y cabecera técnica iguales en ambos idiomas.
    "ID: ", "switch/Valvula CO2",
    "Temperatura clima_", "Humedad clima_", "Presion clima_", "Luz clima_", "CO2 clima_",
    # Clases de la línea y el estado de la consigna del aire.
    "notice warning", "aire-linea notice", "aire-linea notice error", "aire-linea notice warning",
    # Literales del protocolo REST del nodo Aire.
    "Sin elegir", "button/¡Ese!",
    # Clases CSS y estilos de tarjeta: no son texto visible.
    "nota warn", "grid2 regla-accion-par", "danger peligro", "ghost chico",
    # Selectores y etiquetas DOM del sondeo de foco y del editor.
    "details[open]:is(.editor, .alta-editor, .editar-equipo, [data-shortcut-editor])",
    "input, select, textarea, button, summary, a[href], [tabindex], [contenteditable=true]", "DETAILS",
    # Ids de entidad ESPHome: se comparan con el nodo, no se muestran tal cual.
    "switch/Lámparas", "switch/Salida ${canalDe(e)} en Lámparas", "switch/Salida ${ch} en Lámparas",
    "switch/Salida ${canalDe(f.e)} NC", "switch/Invertir puerta", "switch/Puerta corta CO2",
    "sensor/Temperatura chip", "sensor/CO2 valvula ultima hora",
    # Claves de Map y de ajuste que el backend manda o que se usan para buscar.
    "ventilación", "ventilación omitida: salida CO2 o riego", "fin de ventilación",
    "CO2 tope por hora", "CO2 pulso máximo", "Invertir puerta",
    "fase-riego:${encodeURIComponent(fase)}:zona:${n}:", "zona:${n}:", "bloque:${id}:",
    # Nombres de plataforma iguales en ambos idiomas.
    "ESP32-S3", "Linux",
    # Abreviaturas, símbolos y formatos iguales en ambos idiomas.
    "CH", "CO₂: ", "NC", "Auto · ", "DD/MM", " / span ",
    "CH${canalDe(f.e)}: ${textoNC(c.antes)} → ${textoNC(c.value)}",
    "${rotulo} ${fmt(antes, 0)} → ${fmt(value, 0)} s",
    # Valores de velocidad que el protocolo del nodo Aire espera.
    "HIGH", "MID", "LOW",
    # Mitades de traducciones armadas por tabla o concatenación (ya pareadas por estructura).
    "Light leak", "Lamps before day", "Dimmable lights", "Lamps", "air conditioner",
    "el tanque lleno, ", "a full tank, ", "el tanque vacío, ", "an empty tank, ",
    "Yesterday ", " was on ", " % of the time: check the device (it may be undersized, have ",
    "a fault or be switched off)",
    # Fragmento de regex que reconoce el aviso castellano del tanque (no se muestra).
    "una falla o estar apagado\\\\)$",
}
# Antes del literal: el primer argumento de estas funciones no es texto que se vea.
_FUNC_NO_UI = re.compile(
    r"(?:(?<![\w$])(?:api|save|get|post|fetch|\$\$?|querySelector(?:All)?|closest|matches|getElementById|"
    r"(?:set|get|remove|has|toggle)Attribute|(?:add|remove)EventListener|createElement(?:NS)?|(?:set|get|remove)Item|"
    r"kept|startsWith|endsWith|includes|indexOf|lastIndexOf|split|join|replace(?:All)?|padStart|padEnd|toLocale\w*|"
    r"icono|h|RegExp|test|match|Event|CustomEvent|console\.\w+|orderButton|riegoOrder|cerrarOrden|abrirOrden|"
    r"localeCompare|normalize|DateTimeFormat|NumberFormat|getComputedStyle|scrollIntoView|focus)\s*\(\s*)$")
# Antes del literal: el valor de un atributo o campo de datos.
_CLAVE_NO_UI = re.compile(
    r"(?:[{,(]\s*)(?:class|style|id|type|role|href|src|for|inputmode|autocomplete|method|lang|rel|target|accept|pattern|"
    r"dir|key|kind|op|variable|direction|mode|entity|unit|scope|step|min|max|value|name|download|es|en|"
    r"\"(?:data|aria-(?!label|description|roledescription|valuetext))[\w-]*\")\s*:\s*$")
_COMPARA = re.compile(r"(?:===|!==|==|!=|\bcase)\s*$")
_LETRA = re.compile(r"[A-Za-zÁÉÍÓÚÑáéíóúñü]")


def _cadenas_js(s: str):
    """Los strings y plantillas de un .js, salteando comentarios y regex: [(ini, fin)] con s[ini] la comilla."""
    out = []
    plantillas = []  # las abiertas en un ${: (dónde empieza, cuántas llaves de código había al abrir el ${)
    llaves = 0
    previo = ""  # el último token significativo, para saber si "/" abre una regex
    i, n = 0, len(s)

    def texto(j):
        """Desde adentro del texto de una plantilla: (dónde sigue, si cerró la plantilla o abrió un ${)."""
        while j < n:
            if s[j] == "\\":
                j += 2
            elif s[j] == "`":
                return j + 1, True
            elif s.startswith("${", j):
                return j + 2, False
            else:
                j += 1
        raise ValueError("plantilla sin cerrar")

    def plantilla(ini, j):
        nonlocal previo
        j, cerro = texto(j)
        if cerro:
            out.append((ini, j))
            previo = "str"
        else:
            plantillas.append((ini, llaves))
            previo = "{"
        return j

    while i < n:
        c = s[i]
        if c in " \t\r\n":
            i += 1
        elif s.startswith("//", i):
            i = s.find("\n", i)
            i = n if i < 0 else i
        elif s.startswith("/*", i):
            i = s.index("*/", i) + 2
        elif c in "'\"":
            j = i + 1
            while s[j] != c:
                j += 2 if s[j] == "\\" else 1
            out.append((i, j + 1))
            i, previo = j + 1, "str"
        elif c == "`":
            i = plantilla(i, i + 1)
        elif c == "}" and plantillas and plantillas[-1][1] == llaves:   # cierra un ${…}: sigue el texto
            ini, _ = plantillas.pop()
            i = plantilla(ini, i + 1)
        elif c == "/" and (previo == "" or previo in "(,=:[!&|?{};+-*%<>~^" or previo in (
                "return", "typeof", "case", "in", "of", "new", "delete", "void", "throw", "else", "do", "=>")):
            j, clase = i + 1, False
            while s[j] != "/" or clase:
                if s[j] == "\\":
                    j += 1
                elif s[j] == "[":
                    clase = True
                elif s[j] == "]":
                    clase = False
                j += 1
            j += 1
            while j < n and s[j].isalpha():
                j += 1
            i, previo = j, "regex"
        elif c == "{":
            llaves += 1
            i, previo = i + 1, "{"
        elif c == "}":
            llaves -= 1
            i, previo = i + 1, "}"
        else:
            m = re.compile(r"=>|[A-Za-z_$][\w$]*|\d[\w.]*|.").match(s, i)
            previo = m.group()
            i = m.end()
    return out


def _necesita_master(crudo: str) -> bool:
    t = re.sub(r"\$\{[^}]*\}", " ", crudo).strip()
    if len(t) < 2 or t.startswith("<") or not _LETRA.search(t):   # una letra, SVG o HTML: no es texto
        return False
    return " " in t or t[0].isupper() or bool(re.search(r"[áéíóúñü¿¡]", t)) or t[0] in "¿¡«"


def master_faltan():
    """[(archivo, ini, fin, crudo)]: los literales de web/src/*.js con texto que se ve y sin L(…, …)."""
    out = []
    for f in sorted(MASTER.glob("*.js")):
        s = f.read_text(encoding="utf-8")
        cadenas = _cadenas_js(s)
        ingles = set()   # el segundo argumento de un L(…, …)
        for ini, fin in cadenas:
            antes = s[max(0, ini - 120):ini]
            if re.search(r"\bL\(\s*$", antes):
                m = re.match(r"\s*,\s*", s[fin:])
                if m:
                    ingles.add(fin + m.end())
        for ini, fin in cadenas:
            crudo = s[ini + 1:fin - 1]
            antes = s[max(0, ini - 120):ini]
            despues = s[fin:fin + 6]
            if ini in ingles or re.search(r"\bL\(\s*$", antes) or crudo in NO_UI or not _necesita_master(crudo):
                continue
            if (_FUNC_NO_UI.search(antes) or _CLAVE_NO_UI.search(antes) or _COMPARA.search(antes)
                    or re.match(r"\s*(?:===|!==|==|!=)", despues) or re.match(r"\s*:", despues) and re.search(r"[{,]\s*$", antes)):
                continue
            out.append((f, ini, fin, crudo))
    return out


# ------------------------------------------------------------------------------------------- lo que falta
def plano(s: str) -> str:
    return re.sub(r"\s+", " ", s).strip()


def faltan():
    """[(archivo, tipo, ini, fin, texto, extra)] de todo lo que no tiene inglés; tipo: js, html, atributo o suelto."""
    out = []
    for f in sorted(FUENTES.glob("*/fuente.html")):
        t = f.read_text(encoding="utf-8")
        out += [(f, "js", n.ini, n.fin, n.valor, None) for n in textos(bloque_js(t, "NODO"), TEXTO_NODO)]
        hojas, atributos, sueltos = prosa(t)
        out += [(f, "html", i, j, plano(t[i:j]), svg) for i, j, svg in hojas]
        out += [(f, "atributo", i, j, v, nombre) for nombre, v, i, j in atributos]
        out += [(f, "suelto", i, i, plano(d), None) for i, d in sueltos]
    t = MOTOR.read_text(encoding="utf-8")
    out += [(MOTOR, "js", n.ini, n.fin, n.valor, None) for n in textos(bloque_js(t, "PROB"), TEXTO_PROB)]
    # La web del master: cada texto que se ve, en L("castellano", "inglés").
    out += [(f, "master", ini, fin, crudo, None) for f, ini, fin, crudo in master_faltan()]
    return out


def _js(s: str) -> str:
    return "'" + s.replace("\\", "\\\\").replace("'", "\\'") + "'"


def aplicar(traducciones: dict) -> int:
    """Agrega el inglés de cada texto que está en traducciones ({texto en castellano: inglés}). Devuelve cuántos."""
    por_archivo = {}
    for f, tipo, i, j, es, extra in faltan():
        if tipo not in ("suelto", "master") and es in traducciones:  # el master se traduce a mano, con L()
            por_archivo.setdefault(f, []).append((i, j, tipo, es, extra))
    hechos = 0
    for f, cambios in por_archivo.items():
        t = f.read_text(encoding="utf-8")
        for i, j, tipo, es, extra in sorted(cambios, reverse=True):
            en = traducciones[es]
            if sorted(re.findall(r"\{\{[^}]*\}\}", es)) != sorted(re.findall(r"\{\{[^}]*\}\}", en)):
                print(f"aviso: {f.parent.name}: las {{{{claves}}}} no coinciden en {es[:60]!r}")
            if tipo == "js":
                t = t[:i] + "{es: " + t[i:j] + ", en: " + _js(en) + "}" + t[j:]
            elif tipo == "atributo":
                cierre = j - (2 if t[j - 2:j] == "/>" else 1)
                t = t[:cierre] + f' data-{extra}-en="{en.replace(chr(34), "&quot;")}"' + t[cierre:]
            else:
                trozo = t[i:j]
                cuerpo = trozo.strip()
                antes, despues = trozo[:len(trozo) - len(trozo.lstrip())], trozo[len(trozo.rstrip()):]
                e = "tspan" if extra else "span"
                t = t[:i] + f'{antes}<{e} lang="es">{cuerpo}</{e}><{e} lang="en">{en}</{e}>{despues}' + t[j:]
            hechos += 1
        f.write_text(t, encoding="utf-8", newline="\n")
    return hechos


def main(args):
    if args[:1] == ["faltan"]:
        todos = faltan()
        unicos = list(dict.fromkeys(x[4] for x in todos if x[1] != "suelto"))
        if len(args) > 1:
            Path(args[1]).write_text("".join(f"{n}\t{s}\n" for n, s in enumerate(unicos, 1)), encoding="utf-8")
        for f, tipo, i, j, es, extra in todos:
            linea = f.read_text(encoding="utf-8").count("\n", 0, i) + 1
            print(f"{f.relative_to(REPO).as_posix()}:{linea}: {tipo}: {es[:90]}")
        print(f"sin inglés: {len(todos)} ({len(unicos)} textos distintos)")
        return 1 if todos else 0
    if len(args) == 3 and args[0] == "aplicar":
        ids = dict(l.split("\t", 1) for l in Path(args[1]).read_text(encoding="utf-8").splitlines() if l.strip())
        en = dict(l.split("\t", 1) for l in Path(args[2]).read_text(encoding="utf-8").splitlines() if l.strip())
        traducciones = {ids[k]: v.strip() for k, v in en.items() if k in ids}
        print(f"aplicados: {aplicar(traducciones)}")
        return 0
    print(__doc__)
    return 2


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
