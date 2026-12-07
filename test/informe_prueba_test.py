"""tools/informe_prueba.py contra un día armado a mano: el master se cae 20 min con sensores llegando (silencio y
arranque), un nodo se calla con su hueco marcado, al final se callan todos con el hueco marcado (no es silencio:
el master seguía vivo para marcarlos) y una orden queda sin confirmar.
Uso: python test/informe_prueba_test.py   (lo corre CI, en .github/workflows/pruebas.yml)
"""
import importlib.util
import sys
import tempfile
from datetime import datetime, timedelta
from pathlib import Path

RAIZ = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('informe_prueba', RAIZ / 'tools' / 'informe_prueba.py')
ip = importlib.util.module_from_spec(spec)
spec.loader.exec_module(ip)

T0 = datetime.fromisoformat('2026-11-01T10:00:00-03:00')


def fila(minuto, kind, id_, value, cause='', n='', segundos=0):
    t = T0 + timedelta(minutes=minuto, seconds=segundos)
    return f'{t.isoformat()},cuarto,{kind},{id_},{value},{cause},,,{n}'


def dia():
    filas = []
    for m in list(range(0, 31)) + list(range(51, 61)):  # el master no escribe de 10:31 a 10:50
        filas.append(fila(m, 'sensor', 'a/temp', '24.5', n='5'))
    for m in range(0, 21):
        filas.append(fila(m, 'sensor', 'b/temp', '25', n='5'))
    filas.append(fila(22, 'event', 'sensor:b/temp', 'gap', 'expired'))
    filas.append(fila(51, 'event', 'master', 'arranque', '1.0.0'))
    filas.append(fila(61, 'event', 'sensor:a/temp', 'gap', 'expired'))
    filas.append(fila(100, 'event', 'luz', 'prendida', 'horario'))
    filas.append(fila(5, 'action', 'luz', 'on', 'manual'))
    filas.append(fila(5, 'state', 'luz', 'on', segundos=10))
    filas.append(fila(10, 'action', 'luz', 'off', 'regla:noche'))  # nunca llega el off
    filas.append(fila(15, 'action', 'luz', 'on', 'controlador:luz'))  # ya estaba on: no se espera estado
    for m, v, n in ((3, '1', '2'), (9, '0', '1'), (30, '1', '1')):  # binario: fila sólo cuando cambia (n = cambios)
        filas.append(fila(m, 'sensor', 'c/puerta', v, 'binary', n=n))
    return ['ts,room,kind,id,value,cause,min,max,n'] + sorted(filas)


def main():
    with tempfile.TemporaryDirectory() as d:
        (Path(d) / '2026-11-01.csv').write_text('\n'.join(dia()) + '\n', encoding='utf-8', newline='')
        texto = '\n'.join(ip.informe(*ip.leer(d, None, None), 5))
    esperado = [
        'Master: 1 arranque; 1 silencio de más de 5 min',
        'arranque 01-11 10:51 (1.0.0): sin filas los 21 min anteriores',
        'silencio desde 01-11 10:30: 21 min',
        'a/temp: 40,6 %, el tramo más largo sin dato 40 min; 1 hueco (expired 1), sin volver desde 01-11 11:01',
        'b/temp: 20,8 %, el tramo más largo sin dato 1 h 20 min; 1 hueco (expired 1), sin volver desde 01-11 10:22',
        'c/puerta: binario: 4 cambios',
        'sin confirmar a los 60 s: luz off 01-11 10:10 (regla:noche)',
        'Intervenciones: 1 orden manual, 0 cambios de config desde la web',
        'Para revisar: 1 silencio (el más largo, 21 min); a/temp con 40,6 % de los minutos; '
        'b/temp con 20,8 % de los minutos; 1 orden sin confirmar; 1 intervención',
    ]
    faltan = [e for e in esperado if e not in texto]
    # Un CSV de antes del offset (hora sin zona) junto a uno nuevo: se leen los dos y se ordenan.
    with tempfile.TemporaryDirectory() as d:
        cabeza = 'ts,room,kind,id,value,cause,min,max,n\n'
        (Path(d) / '2026-10-20.csv').write_text(cabeza + '2026-10-20T10:00:00,cuarto,event,luz,prendida,horario,,,\n',
                                                encoding='utf-8', newline='')
        (Path(d) / '2026-11-01.csv').write_text('\n'.join(dia()) + '\n', encoding='utf-8', newline='')
        filas, _ = ip.leer(d, None, None)
        if filas[0]['ts'] != '2026-10-20T10:00:00' or filas[0]['t'].tzinfo is None:
            faltan.append('el CSV sin offset va primero y con zona')
    # Lo que puede dejar un corte de luz al final del CSV: se descarta y se cuenta, sin cortar el informe.
    for nombre, cola in {'línea cortada tras kind': b'2026-11-01T12:00:00-03:00,cuarto,action,luz\n',
                         'línea cortada en ts': b'2026-11-01T12:0',
                         'NUL y bytes que no son UTF-8': b'\x00\x00\xff\xfe,cuarto\n'}.items():
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / '2026-11-01.csv').write_bytes(
                b'ts,room,kind,id,value,cause,min,max,n\n2026-11-01T10:00:00-03:00,cuarto,event,luz,prendida,horario,,,\n'
                + cola)
            try:
                filas, descartadas = ip.leer(d, None, None)
                ip.informe(filas, descartadas, 5)
                if (len(filas), descartadas) != (1, 1):
                    faltan.append(f'{nombre}: {len(filas)} filas y {descartadas} descartadas, no 1 y 1')
            except Exception as e:  # noqa: BLE001 — cualquier excepción es la falla que se prueba
                faltan.append(f'{nombre}: {type(e).__name__}: {e}')
    if faltan:
        print(texto)
        print('\nfaltan:\n' + '\n'.join(faltan))
        sys.exit(1)
    print(f'ok    informe de la prueba: {len(esperado) + 4} comprobaciones')


if __name__ == '__main__':
    main()
