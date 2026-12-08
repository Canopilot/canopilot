"""Análisis del clima de la sala, sacado de los CSV del master: cuándo se fue de banda, qué pasaba y qué lo anunciaba.

Uso: python tools/analisis_sala.py <carpeta de datos> [--desde AAAA-MM-DDTHH:MM] [--hasta ...] [--horas 24]
       [--estado <carpeta estado>] [--temp-aire CLAVE] [--salto-aire 1.0] [--min-fuera 3]
  En la PC: %USERPROFILE%\\canopilot-master\\datos (estado/ al lado se toma solo).

Por cada ambiente (controlador) con objetivo:
- tiempo en banda, y cada salida de banda de --min-fuera minutos o más: cuándo, cuánto, para qué lado;
- qué pasaba en los 15 min antes (lo último de cada tipo): cambio de luz, compresor del aire que paró o arrancó,
  la salida del ambiente que se apagó, pedida y frenada por el mínimo de apagado del nodo o prendida sin alcanzar,
  reinicio del master;
- cuánto anduvo cada salida del ambiente, cuánta agua había (humedad absoluta, punto de rocío) y cómo cambiaba
  con la salida prendida y apagada; la puerta abierta (sensor */puerta) se lista y entra como causa;
- precursores: antes de cuántas salidas pasó cada cosa y, al revés, de todas las veces que pasó, cuántas siguió
  una salida (el acierto: lo que lo vuelve un aviso).

El compresor del aire no está en el log: se lee de su firma en la temperatura (--temp-aire, un sensor en el chorro
del aire), con extremos que se separan por --salto-aire °C. Caída = compresor prendido; subida = parado.
Lo que el CSV no trae (objetivos y banda si el analysis_context no tiene controladores) sale del estado actual: se avisa.
"""
import argparse
import csv
import json
import math
import statistics as st
import sys
from datetime import datetime, timedelta
from pathlib import Path

VENTANA_MIN = 15  # minutos antes de cada salida de banda que se miran (y plazo del acierto de un precursor)


def ts(s):
    return datetime.fromisoformat(s)


def leer(carpeta, desde, hasta):
    filas = []
    dia = desde.date() - timedelta(days=1)
    while dia <= hasta.date():
        p = Path(carpeta) / f"{dia:%Y-%m-%d}.csv"
        if p.exists():
            with open(p, newline="", encoding="utf-8") as fh:
                for r in csv.DictReader(fh):
                    try:
                        r["t"] = ts(r["ts"])
                    except (ValueError, TypeError, KeyError):
                        continue
                    filas.append(r)
        dia += timedelta(days=1)
    filas.sort(key=lambda r: r["t"])
    return filas


def valor_en(serie, t):
    """Último valor de una serie [(t, v)] en o antes de t (búsqueda binaria)."""
    lo, hi = 0, len(serie)
    while lo < hi:
        m = (lo + hi) // 2
        if serie[m][0] <= t:
            lo = m + 1
        else:
            hi = m
    return serie[lo - 1][1] if lo else None


def luz_prendida(ctx, t):
    """Por el horario del analysis_context vigente (lights_on + light_minutes)."""
    fase = ctx["phase"]
    hh, mm = map(int, fase["lights_on"].split(":"))
    return (t.hour * 60 + t.minute - (hh * 60 + mm)) % 1440 < fase["light_minutes"]


def objetivo(ctrl, fase, dia):
    """Como Controller::target_for_: casilla propia; vacía, la de la fase (sólo la humedad que la fase fija)."""
    franja = "day" if dia else "night"
    for pt in ctrl.get("targets", []):
        if pt.get("phase") == fase["name"] and pt.get(franja) is not None:
            return pt[franja]
    return (fase.get(franja) or {}).get(ctrl["variable"])


def ciclos_aire(serie, salto):
    """Extremos de la temperatura del aire: [(t, 'arranca'|'para')]. Pico = arranca el compresor; valle = para."""
    if not serie:
        return []
    out, modo, ref = [], None, serie[0]
    for t, v in serie:
        if modo in (None, "sube"):
            if v > ref[1]:
                ref = (t, v)
            elif ref[1] - v >= salto:
                out.append((ref[0], "arranca"))
                modo, ref = "baja", (t, v)
                continue
        if modo == "baja":
            if v < ref[1]:
                ref = (t, v)
            elif v - ref[1] >= salto:
                out.append((ref[0], "para"))
                modo, ref = "sube", (t, v)
    return out


def humedad_absoluta(t, rh):
    """g/m³ de agua en el aire (Magnus): lo que saca un deshumidificador, sin el vaivén de la temperatura."""
    return 216.7 * 6.112 * math.exp(17.67 * t / (t + 243.5)) * rh / 100 / (273.15 + t)


def punto_rocio(t, rh):
    g = math.log(max(rh, 0.1) / 100) + 17.62 * t / (243.12 + t)
    return 243.12 * g / (17.62 - g)


def tramos(serie, desde, hasta):
    """Tramos [(inicio, fin, valor)] de una serie de estados recortada a la ventana."""
    out, v0 = [], valor_en(serie, desde)
    t0 = desde
    for t, v in serie:
        if desde < t <= hasta and v != v0:
            if v0 is not None:
                out.append((t0, t, v0))
            t0, v0 = t, v
    if v0 is not None:
        out.append((t0, hasta, v0))
    return out


def trabajo_y_agua(nombre_salida, serie, sensores, puntos, desde, hasta):
    """Cuánto anduvo la salida y cuánta agua había: pendiente de la humedad absoluta prendida contra apagada."""
    tr = tramos(serie, desde, hasta)
    on = [(b - a).total_seconds() / 60 for a, b, v in tr if v == "on"]
    off = [(b - a).total_seconds() / 60 for a, b, v in tr if v == "off"]
    if not on and not off:
        return
    linea = (f"- {nombre_salida}: prendida {sum(on) / (sum(on) + sum(off)):.0%} del tiempo, "
             f"{sum(1 for _, _, v in tr[1:] if v == 'on')} arranques")
    if on and off:
        linea += f", tandas de {st.median(on):.0f} min prendida y {st.median(off):.0f} apagada (medianas)"
    print(linea)
    for p in puntos:
        tt, hh = sensores.get(f"{p}/temp", []), sensores.get(f"{p}/rh", [])
        if not tt or not hh:
            continue
        pend, ah, dp = {"on": [], "off": []}, [], []
        t, prev = desde.replace(second=0, microsecond=0), None
        while t <= hasta:
            a, b = valor_en(tt, t), valor_en(hh, t)
            if a is not None and b is not None:
                x = humedad_absoluta(a, b)
                ah.append(x)
                dp.append(punto_rocio(a, b))
                est = valor_en(serie, t - timedelta(minutes=1))
                if prev is not None and est in pend:
                    pend[est].append((x - prev) * 60)
                prev = x
            t += timedelta(minutes=1)
        if ah:
            texto = (f"  agua en `{p}`: {min(ah):.1f}-{max(ah):.1f} g/m³ (media {st.mean(ah):.1f}), "
                     f"punto de rocío medio {st.mean(dp):.1f} °C")
            if pend["on"] and pend["off"]:
                texto += (f" · con la salida prendida {st.mean(pend['on']):+.1f} g/m³/h, apagada "
                          f"{st.mean(pend['off']):+.1f} (mezclado con el aire: orden de magnitud)")
            print(texto)


def nombre_aire(e):
    return "compresor arrancó" if e == "arranca" else "compresor paró"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("datos")
    ap.add_argument("--desde")
    ap.add_argument("--hasta")
    ap.add_argument("--horas", type=float, default=24)
    ap.add_argument("--estado")
    ap.add_argument("--temp-aire", default="clima/temp")
    ap.add_argument("--salto-aire", type=float, default=1.0)
    ap.add_argument("--min-fuera", type=int, default=3)
    a = ap.parse_args()
    sys.stdout.reconfigure(encoding="utf-8")

    ahora = datetime.now().astimezone()
    if a.hasta:
        hasta = ts(a.hasta)
    else:
        recientes = leer(a.datos, ahora - timedelta(days=1), ahora)
        hasta = recientes[-1]["t"] if recientes else ahora
    if hasta.tzinfo is None:
        hasta = hasta.replace(tzinfo=ahora.tzinfo)
    desde = ts(a.desde) if a.desde else hasta - timedelta(hours=a.horas)
    if desde.tzinfo is None:
        desde = desde.replace(tzinfo=hasta.tzinfo)
    filas = leer(a.datos, desde, hasta)

    estado = Path(a.estado) if a.estado else Path(a.datos).parent / "estado"
    ctrl_estado = []
    if (estado / "controllers.json").exists():
        ctrl_estado = json.loads((estado / "controllers.json").read_text(encoding="utf-8")).get("controllers", [])

    sensores, estados, acciones, ctxs, luz, reinicios, puerta = {}, {}, [], [], [], [], []
    for r in filas:
        k, i, t = r["kind"], r["id"], r["t"]
        if k == "sensor" and i.endswith("/puerta"):
            # El sensor se registra sólo cuando cambia: 1 = abierta todo el minuto y sigue abierta
            # hasta la próxima fila; entre 0 y 1 = abrió y cerró dentro del minuto.
            try:
                v = float(r["value"])
            except (ValueError, TypeError):
                v = 0.0
            if puerta and isinstance(puerta[-1], tuple):
                t0 = puerta.pop()[0]
                m = t0
                while m < t:
                    puerta.append(m)
                    m += timedelta(minutes=1)
            if v >= 1:
                puerta.append((t,))  # abierta: se rellena al ver la próxima fila
            elif v > 0 or r.get("max") == "1":
                puerta.append(t)
        if k == "sensor":
            try:
                sensores.setdefault(i, []).append((t, float(r["value"])))
            except ValueError:
                pass
        elif k == "state":
            estados.setdefault(i, []).append((t, r["value"]))
        elif k == "action":
            acciones.append((t, i, r["value"], r.get("cause") or ""))
        elif k == "event" and i == "analysis_context":
            try:
                ctxs.append((t, json.loads(r["value"])))
            except ValueError:
                pass
        elif k == "event" and i == "luz":
            luz.append((t, r["value"]))
        elif k == "event" and i == "master" and r["value"] == "arranque":
            reinicios.append(t)

    aire = ciclos_aire([x for x in sensores.get(a.temp_aire, []) if desde <= x[0] <= hasta], a.salto_aire)
    print(f"# Análisis de la sala, {desde:%d-%m %H:%M} a {hasta:%d-%m %H:%M}\n")
    on = [(b - x).total_seconds() / 60 for (x, e), (b, _) in zip(aire, aire[1:]) if e == "arranca"]
    off = [(b - x).total_seconds() / 60 for (x, e), (b, _) in zip(aire, aire[1:]) if e == "para"]
    if on and off:
        print(f"Compresor del aire (leído de `{a.temp_aire}`): {sum(e == 'arranca' for _, e in aire)} arranques, "
              f"prendido {st.median(on):.0f} min y parado {st.median(off):.0f} min (medianas), "
              f"{sum(on) / (sum(on) + sum(off)):.0%} del tiempo prendido.")
    else:
        print(f"Compresor del aire: sin ciclos visibles en `{a.temp_aire}`.")
    rein = [t for t in reinicios if desde <= t <= hasta]
    if rein:
        print("Reinicios del master: " + ", ".join(f"{t:%d-%m %H:%M}" for t in rein))
    if puerta and isinstance(puerta[-1], tuple):  # sigue abierta al final de los datos
        m = puerta.pop()[0]
        fin = filas[-1]["t"] if filas else m
        while m <= fin:
            puerta.append(m)
            m += timedelta(minutes=1)
    puerta = [t for t in puerta if desde <= t <= hasta]
    if puerta:
        veces, prev = [], None
        for t in puerta:
            if prev is None or (t - prev).total_seconds() > 120:
                veces.append([t, t])
            else:
                veces[-1][1] = t
            prev = t
        print(f"Puerta: abierta en {len(puerta)} min, {len(veces)} veces: "
              + ", ".join(f"{a:%d-%m %H:%M}" + (f"–{b:%H:%M}" if b != a else "") for a, b in veces))
    print()

    ctx_ultimo = ctxs[-1][1] if ctxs else {}
    controles = (ctx_ultimo.get("controllers") or {}).get("controllers") or ctrl_estado
    if not (ctx_ultimo.get("controllers") or {}).get("controllers"):
        print("_Objetivos y banda tomados de `estado/controllers.json` (el log no los trae): valen los de hoy._\n")
    catalogo, inicios = {}, []
    for c in controles:
        if not c.get("enabled", True):
            continue
        puntos = c.get("source", {}).get("points", [])
        claves = [f"{p}/{c['variable']}" for p in puntos if f"{p}/{c['variable']}" in sensores]
        nombre = c.get("name") or c["id"]
        if not claves:
            print(f"## {nombre}: sin datos de {', '.join(puntos)}/{c['variable']}\n")
            continue
        salidas = sorted({i for t, i, v, cause in acciones if f"controlador:{c['id']} " in cause + " "})
        medio = c["band"] / 2
        minutos, fuera = [], []
        metas = {}  # (franja, objetivo) -> propio o de la fase: lo que rigió en la ventana, para no leerlo del JSON
        t = desde.replace(second=0, microsecond=0)
        while t <= hasta:
            vals = [v for v in (valor_en(sensores[k], t) for k in claves) if v is not None]
            ctx = valor_en(ctxs, t)
            dia = luz_prendida(ctx, t) if ctx else None
            obj = objetivo(c, ctx["phase"], dia) if ctx else None
            if obj is not None:
                propio = any(pt.get("phase") == ctx["phase"]["name"] and pt.get("day" if dia else "night") is not None
                             for pt in c.get("targets", []))
                metas[("día" if dia else "noche", obj)] = "propio" if propio else "de la fase"
            x = None
            if vals and obj is not None:
                d = sum(vals) / len(vals) - obj
                minutos.append(abs(d) <= medio)
                x = (t, d) if abs(d) > medio else None
            fuera.append(x)
            t += timedelta(minutes=1)
        if not minutos:
            continue
        # Episodios: corridas de minutos fuera de banda, del mismo lado, de --min-fuera o más.
        episodios, cur = [], []
        for x in fuera + [None]:
            if x and cur and (x[1] > 0) == (cur[-1][1] > 0):
                cur.append(x)
            else:
                if len(cur) >= a.min_fuera:
                    episodios.append(cur)
                cur = [x] if x else []
        abajo = sum(1 for ep in episodios if ep[0][1] < 0)
        print(f"## {nombre} ({c['variable']}, banda ±{medio:g})\n")
        print("Objetivo que rigió: " + " · ".join(f"{f} {o:g} ({org})" for (f, o), org in sorted(metas.items())) + "\n")
        print(f"En banda {sum(minutos) / len(minutos):.0%} de {len(minutos)} min · {len(episodios)} salidas de "
              f"{a.min_fuera}+ min ({abajo} abajo, {len(episodios) - abajo} arriba) · maneja: {', '.join(salidas) or 'nada'}\n")
        for s_ in salidas:
            trabajo_y_agua(s_, estados.get(s_, []), sensores, puntos, desde, hasta)
        if salidas:
            print()
        for ep in episodios:
            t0, t1 = ep[0][0], ep[-1][0]
            inicios.append(t0)
            lado = "arriba" if ep[0][1] > 0 else "abajo"
            pico = max(ep, key=lambda x: abs(x[1]))[1]
            ini = t0 - timedelta(minutes=VENTANA_MIN)
            causas = {}  # tipo -> último momento antes de salir: lo más cercano es lo que sirve

            def anotar(n, tc):
                if ini <= tc <= t0 and (n not in causas or tc > causas[n]):
                    causas[n] = tc
            for tl, e in luz:
                anotar(f"luz {e}", tl)
            for ta, e in aire:
                anotar(nombre_aire(e), ta)
            for tr in reinicios:
                anotar("reinicio del master", tr)
            for tp in puerta:
                anotar("puerta abierta", tp)
            for s in salidas:
                serie = estados.get(s, [])
                for tt, v in serie:
                    if v == "off":
                        anotar(f"{s} se apagó", tt)
                espera = [ta for ta, i, v, cause in acciones if i == s and v == "on" and "demand" in cause
                          and ini <= ta <= t1 and valor_en(serie, ta) == "off"]
                # Frenada de verdad: el nodo sigue apagado más de 10 s después del pedido. Si prende al toque,
                # el pedido llegó tarde (el promedio del controlador), no lo frenó el mínimo de apagado.
                frenada = [ta for ta in espera if valor_en(serie, ta + timedelta(seconds=10)) == "off"]
                if frenada and valor_en(serie, t0) == "off":
                    causas[f"{s} pedida y frenada por el mínimo de apagado"] = min(frenada[0], t0)
                elif espera and valor_en(serie, t0) == "off":
                    causas[f"{s} pedida tarde"] = t0
                elif valor_en(serie, t0) == "on" and all(v == "on" for tt, v in serie if t0 <= tt <= t1):
                    causas[f"{s} prendida y no alcanzó"] = t0
            orden = sorted(causas.items(), key=lambda x: x[1])
            dur = (t1 - t0).total_seconds() / 60 + 1
            texto = "; ".join(n if tc == t0 else f"{n} ({(t0 - tc).total_seconds() / 60:.0f} min antes)" for n, tc in orden)
            print(f"- {t0:%d-%m %H:%M}, {dur:.0f} min {lado}, pico {pico:+.2f}: {texto or 'nada registrado'}")
            for n, tc in orden:
                catalogo.setdefault(n, []).append((t0 - tc).total_seconds() / 60)
        print()
    if not catalogo:
        return
    eventos = {}
    for ta, e in aire:
        eventos.setdefault(nombre_aire(e), []).append(ta)
    for tl, e in luz:
        eventos.setdefault(f"luz {e}", []).append(tl)
    for s, serie in estados.items():
        eventos.setdefault(f"{s} se apagó", []).extend(tt for tt, v in serie if v == "off")
    eventos["reinicio del master"] = reinicios
    eventos["puerta abierta"] = puerta
    print("## Precursores\n")
    print(f"Antes de cuántas salidas pasó cada cosa y con cuánta anticipación; «acierto»: de todas las veces que pasó, "
          f"cuántas siguió una salida de banda dentro de {VENTANA_MIN} min (lo que lo vuelve un aviso).\n")
    for n, leads in sorted(catalogo.items(), key=lambda x: -len(x[1])):
        linea = f"- {n}: antes de {len(leads)} salidas, mediana {st.median(leads):.0f} min antes"
        occ = [x for x in eventos.get(n, []) if desde <= x <= hasta]
        if occ:
            ok = sum(any(0 <= (t0 - x).total_seconds() / 60 <= VENTANA_MIN for t0 in inicios) for x in occ)
            linea += f" · acierto {ok}/{len(occ)} ({ok / len(occ):.0%})"
        print(linea)


if __name__ == "__main__":
    main()
