"""Informe de una prueba larga, sacado de los CSV del master (un archivo por día; docs/ARQUITECTURA.md §4.7).

Uso: python tools/informe_prueba.py <carpeta de datos> [--desde AAAA-MM-DD] [--hasta AAAA-MM-DD] [--silencio MIN]
  En la PC: %USERPROFILE%\\canopilot-master\\datos. Del ESP32: los CSV bajados desde la web (Datos).

Dice lo que pasó, no si la prueba pasó: eso lo decide quien la corre. Para revisar sale arriba:
- arranques del master (`master,arranque`) y cuánto estuvo caído antes de cada uno;
- silencios: más de --silencio minutos (5 de fábrica) sin ninguna fila mientras llegaban sensores; los CSV de antes
  de `master,arranque` sólo tienen esto para ver caídas;
- cada sensor: minutos con dato sobre los minutos desde que apareció, huecos marcados (`sensor:<clave>,gap`) y el
  tramo más largo sin dato; un binario (`cause` binary, publica sólo al cambiar) da sus cambios en vez de eso;
- órdenes on/off sin el estado pedido a los 60 s, y las órdenes manuales y cambios de config de la web, que son
  intervenciones;
- avisos y demás eventos, contados.
"""
import argparse
import csv
import io
import json
import sys
from collections import Counter, defaultdict
from datetime import date, datetime, timedelta
from pathlib import Path

CONFIRMA_S = 60
RUIDO = {'analysis_context', 'members', 'config', 'master', 'sensor'}  # tienen su sección o no dicen nada


def leer(carpeta, desde, hasta):
    """(filas ordenadas, descartadas). Descarta las filas sin hora y las que dejó cortadas un corte de luz."""
    filas, descartadas = [], 0
    for f in sorted(Path(carpeta).glob('*.csv')):
        try:
            dia = date.fromisoformat(f.stem)
        except ValueError:
            continue
        if (desde and dia < desde) or (hasta and dia > hasta):
            continue
        # Un corte de luz puede dejar la última línea a medias, con NUL o con bytes que no son UTF-8.
        texto = f.read_text(encoding='utf-8', errors='replace').replace('\0', '')
        for r in csv.DictReader(io.StringIO(texto, newline='')):
            if not r.get('ts') or any(r.get(k) is None for k in ('kind', 'id', 'value', 'cause')):
                descartadas += 1
                continue
            try:
                r['t'] = datetime.fromisoformat(r['ts'])
            except ValueError:
                descartadas += 1
                continue
            if r['t'].tzinfo is None:  # CSV de antes del offset: hora local de la PC que los escribió
                r['t'] = r['t'].astimezone()
            filas.append(r)
    filas.sort(key=lambda r: r['t'])
    return filas, descartadas


def dur(s):
    s = int(round(s))
    if s < 3600:
        return f'{s // 60} min' if s >= 60 else f'{s} s'
    h, m = divmod(s // 60, 60)
    return f'{h} h {m:02d} min' if h < 48 else f'{h // 24} d {h % 24} h'


def cuantos(n, uno, varios):
    return f'{n} {uno if n == 1 else varios}'


def pct(x):
    return f'{x:.1f}'.replace('.', ',') + ' %'


def hora(t):
    return t.strftime('%d-%m %H:%M')


def informe(filas, descartadas, silencio_min):
    out = []
    if not filas:
        return ['sin filas con hora en ese rango']
    ini, fin = filas[0]['t'], filas[-1]['t']
    out.append(f'Prueba del {ini:%Y-%m-%d %H:%M} al {fin:%Y-%m-%d %H:%M} ({dur((fin - ini).total_seconds())}), '
               f'{len(filas)} filas' + (f', {descartadas} descartadas (sin hora o cortadas)' if descartadas else ''))
    revisar = []

    # Master: arranques y silencios. Un silencio cuenta si al empezar llegaba algún sensor sin hueco marcado: si
    # todos quedaron marcados, el master seguía vivo para marcarlos y el que se calló fue el nodo.
    arranques, silencios = [], []
    ultimo, en_hueco = {}, set()  # sensor recibido -> última fila; los que tienen el hueco abierto
    for prev, r in zip([None] + filas[:-1], filas):
        if r['kind'] == 'event' and r['id'] == 'master' and r['value'] == 'arranque':
            arranques.append((r['t'], r['cause'], (r['t'] - prev['t']).total_seconds() if prev else None))
        hueco = (r['t'] - prev['t']).total_seconds() if prev else 0
        if hueco > silencio_min * 60:
            llegaban = [k for k, t in ultimo.items() if (prev['t'] - t).total_seconds() <= 180 and k not in en_hueco]
            if llegaban:
                silencios.append((prev['t'], hueco))
        if r['kind'] == 'sensor' and r.get('cause') != 'derived':
            ultimo[r['id']] = r['t']
        elif r['kind'] == 'event' and r['id'].startswith('sensor:'):
            (en_hueco.add if r['value'] == 'gap' else en_hueco.discard)(r['id'][len('sensor:'):])
    out.append('')
    out.append(f'Master: {cuantos(len(arranques), "arranque", "arranques")}; '
               f'{cuantos(len(silencios), "silencio", "silencios")} de más de {silencio_min} min'
               + (f', {dur(sum(s for _, s in silencios))} en total' if silencios else ''))
    for t, version, antes in arranques:
        out.append(f'  arranque {hora(t)} ({version or "sin versión"})'
                   + (f': sin filas los {dur(antes)} anteriores' if antes is not None and antes > 120 else ''))
    for t, s in sorted(silencios, key=lambda x: -x[1])[:10]:
        out.append(f'  silencio desde {hora(t)}: {dur(s)}')
    if len(arranques) > 1:
        revisar.append(cuantos(len(arranques) - 1, 'reinicio del master', 'reinicios del master'))
    if silencios:
        revisar.append(cuantos(len(silencios), 'silencio', 'silencios') +
                       f' (el más largo, {dur(max(s for _, s in silencios))})')

    # Sensores: cobertura por minuto, huecos marcados y el tramo más largo sin dato.
    minutos, derivados, binarios = defaultdict(set), set(), Counter()
    huecos = defaultdict(list)  # clave -> [(desde, hasta o None, causa)]
    for r in filas:
        if r['kind'] == 'sensor':
            minutos[r['id']].add(r['t'].replace(second=0, microsecond=0))
            if r.get('cause') == 'derived':
                derivados.add(r['id'])
            if r.get('cause') == 'binary':  # publica al cambiar: su n son cambios
                binarios[r['id']] += int(r['n']) if (r.get('n') or '').isdigit() else 0
        elif r['kind'] == 'event' and r['id'].startswith('sensor:'):
            clave = r['id'][len('sensor:'):]
            if r['value'] == 'gap':
                huecos[clave].append([r['t'], None, r['cause']])
            elif r['value'] == 'recovered' and huecos[clave] and huecos[clave][-1][1] is None:
                huecos[clave][-1][1] = r['t']
    out.append('')
    out.append('Sensores (minutos con dato desde que apareció; * = derivado):')
    fin_min = fin.replace(second=0, microsecond=0)
    for clave in sorted(minutos):
        marcados = huecos.get(clave, [])
        causas = Counter(h[2] or '?' for h in marcados)
        if clave in binarios:
            linea = f'  {clave}: binario: {cuantos(binarios[clave], "cambio", "cambios")}'
        else:
            ms = sorted(minutos[clave])
            esperados = int((fin_min - ms[0]).total_seconds() // 60) + 1
            cobertura = 100 * len(ms) / esperados
            largo = max([(b - a).total_seconds() - 60 for a, b in zip(ms, ms[1:])] + [(fin_min - ms[-1]).total_seconds()])
            linea = f'  {clave}{"*" if clave in derivados else ""}: {pct(cobertura)}'
            if largo >= 120:
                linea += f', el tramo más largo sin dato {dur(largo)}'
            if cobertura < 99 and clave not in derivados:
                revisar.append(f'{clave} con {pct(cobertura)} de los minutos')
        if marcados:
            linea += f'; {cuantos(len(marcados), "hueco", "huecos")} (' + ', '.join(f'{c} {n}' for c, n in causas.most_common()) + ')'
            abiertos = [h for h in marcados if h[1] is None]
            if abiertos:
                linea += f', sin volver desde {hora(abiertos[-1][0])}'
        out.append(linea)

    # Órdenes: on/off sin el estado pedido a los 60 s; manuales = intervenciones.
    estados = defaultdict(list)
    for r in filas:
        if r['kind'] == 'state':
            estados[r['id']].append((r['t'], r['value']))
    ordenes = [r for r in filas if r['kind'] == 'action']
    sin_confirmar, manuales = [], []
    for r in ordenes:
        if 'manual' in r.get('cause', ''):
            manuales.append(r)
        if r['value'] not in ('on', 'off') or ':' in r['id']:
            continue
        antes = [v for t, v in estados[r['id']] if t <= r['t']]
        if antes and antes[-1] == r['value']:
            continue
        limite = r['t'] + timedelta(seconds=CONFIRMA_S)
        if not any(r['t'] <= t <= limite and v == r['value'] for t, v in estados[r['id']]):
            sin_confirmar.append(r)
    out.append('')
    por_salida = Counter(r['id'] for r in ordenes)
    out.append(f'Órdenes: {len(ordenes)}' + (' (' + ', '.join(f'{k} {n}' for k, n in por_salida.most_common(8)) + ')'
                                            if ordenes else ''))
    for r in sin_confirmar[:10]:
        out.append(f'  sin confirmar a los {CONFIRMA_S} s: {r["id"]} {r["value"]} {hora(r["t"])} ({r["cause"]})')
    if sin_confirmar:
        revisar.append(cuantos(len(sin_confirmar), 'orden sin confirmar', 'órdenes sin confirmar'))

    # Intervenciones: órdenes manuales y cambios de config de la web.
    config_web = []
    for r in filas:
        if r['kind'] == 'event' and r['id'] == 'config':
            try:
                actor = json.loads(r['value']).get('actor')
            except ValueError:
                actor = None
            if actor == 'web':
                try:
                    r['que'] = 'config ' + ', '.join(c['key'] for c in json.loads(r['value'])['changes'][:2])
                except (ValueError, KeyError, TypeError):
                    r['que'] = 'config'
                config_web.append(r)
    out.append('')
    out.append(f'Intervenciones: {cuantos(len(manuales), "orden manual", "órdenes manuales")}, '
               f'{cuantos(len(config_web), "cambio de config", "cambios de config")} desde la web')
    for r in sorted(manuales + config_web, key=lambda r: r['t'])[:15]:
        que = r['id'] + ' ' + r['value'] if r['kind'] == 'action' else r['que']
        out.append(f'  {hora(r["t"])} {que[:90]}')
    if manuales or config_web:
        revisar.append(cuantos(len(manuales) + len(config_web), 'intervención', 'intervenciones'))

    # Eventos: avisos (id igual a la causa, como los deja Room) y el resto, por prefijo.
    avisos, otros = Counter(), Counter()
    for r in filas:
        if r['kind'] != 'event':
            continue
        prefijo = r['id'].split(':')[0]
        if prefijo in RUIDO:
            continue
        (avisos if r['id'] == r.get('cause') else otros)[prefijo] += 1
    out.append('')
    out.append('Avisos: ' + (', '.join(f'{k} {n}' for k, n in avisos.most_common()) or 'ninguno'))
    out.append('Otros eventos: ' + (', '.join(f'{k} {n}' for k, n in otros.most_common(15)) or 'ninguno'))
    if avisos:
        revisar.append(cuantos(sum(avisos.values()), 'aviso', 'avisos'))

    return [out[0], '', 'Para revisar: ' + ('; '.join(revisar) if revisar else 'nada')] + out[1:]


def main():
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument('carpeta')
    p.add_argument('--desde', type=date.fromisoformat)
    p.add_argument('--hasta', type=date.fromisoformat)
    p.add_argument('--silencio', type=int, default=5, help='minutos sin filas que cuentan como silencio')
    a = p.parse_args()
    if not Path(a.carpeta).is_dir():
        sys.exit(f'no existe la carpeta {a.carpeta}')
    filas, descartadas = leer(a.carpeta, a.desde, a.hasta)
    sys.stdout.reconfigure(encoding='utf-8')
    print('\n'.join(informe(filas, descartadas, a.silencio)))


if __name__ == '__main__':
    main()
