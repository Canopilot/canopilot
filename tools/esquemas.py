"""Esquemas eléctricos de los nodos (schemdraw + matplotlib). Genera Nodos/<Nodo>/diagramas/esquema*.svg y .png.
Uso: python tools/esquemas.py [potencia clima riego]   (sin argumentos: todos)
Los pines salen de cada receta y su PINOUT.md; si no coinciden, manda la receta y este archivo se corrige.
Convención: +5 V y 3V3 como flechas de alimentación, masa del nodo como tierra; una masa ajena (otro nodo) va con el
símbolo de masa de señal y su nombre."""
import re
import sys
from pathlib import Path
import os
os.environ.setdefault('SOURCE_DATE_EPOCH', '0')  # SVG sin fecha: regenerar no ensucia el diff
import matplotlib
matplotlib.rcParams['svg.hashsalt'] = 'canopilot'  # ids de clip fijos
import schemdraw
import schemdraw.elements as elm

schemdraw.use('matplotlib')
RAIZ = Path(__file__).resolve().parents[1]
ROJO, NARANJA, AZUL, VERDE, VIOLETA, GRIS = '#be2c35', '#ae5800', '#1769b4', '#17754d', '#7943a6', '#506477'


def an(nombre):
    """Nombre de anchor: sólo letras, números y _."""
    return re.sub(r'\W', '_', nombre)


def nuevo(titulo, nota=''):
    d = schemdraw.Drawing(show=False)
    d.config(fontsize=11, unit=2.5, lw=1.4, margin=0.8)  # el bbox no cuenta el texto de los rótulos: sin margen se corta
    d.titulo, d.nota = titulo, nota
    return d


def guardar(d, nodo, nombre):
    out = RAIZ / 'Nodos' / nodo / 'diagramas'
    out.mkdir(parents=True, exist_ok=True)
    bb = d.get_bbox()
    d += elm.Label().at((bb.xmin, bb.ymax + 1.4)).label(d.titulo, fontsize=15, halign='left')
    if d.nota:
        d += elm.Label().at((bb.xmin, bb.ymin - 1.0)).label(d.nota, fontsize=10, color=GRIS, halign='left', valign='top')
    for ext in ('svg', 'png'):
        d.save(str(out / f'{nombre}.{ext}'), dpi=130)
    # LF también en Windows: las webs de los nodos embeben estos bytes y el --check los compara.
    svg = out / f'{nombre}.svg'
    svg.write_bytes(svg.read_bytes().replace(b'\r\n', b'\n'))
    print(f'{nodo}/diagramas/{nombre}.svg|png')


def bloque(titulo, izq=(), der=(), arriba=(), abajo=(), paso=1.0, ancho=4.0, pad=0.8, lbl=11, tit='top'):
    """Módulo o placa como caja. Pines laterales de arriba hacia abajo, separados `paso` y centrados en su lado: dos
    cajas con el mismo `paso` alinean sus pines anclando el primero. Arriba/abajo, de izquierda a derecha, con el
    nombre girado para que no se pisen. Cada pin es 'NOMBRE' o ('NOMBRE', 'anchor')."""
    pines = []
    def pin(p, lado, rot=0):
        nom, anc = (p, an(p)) if isinstance(p, str) else p
        return elm.IcPin(name=nom, side=lado, anchorname=anc, pinlblsize=10, rotation=rot)
    for lado, lista in (('L', izq), ('R', der)):
        pines += [pin(p, lado) for p in reversed(lista)]   # schemdraw los ordena de abajo hacia arriba
    for lado, lista in (('T', arriba), ('B', abajo)):
        pines += [pin(p, lado, 90) for p in lista]
    return elm.Ic(pins=pines, pinspacing=paso, edgepadH=pad, edgepadW=max(ancho - 2, 0.2),
                  lblsize=10).right().label(titulo, loc=tit, fontsize=lbl)


def esp32(izq=('VIN', 'GND'), der=(), paso=1.0):
    return bloque('ESP32 WROOM-32 (devkit)', izq, der, paso=paso, ancho=4.2)


def alimentacion(d, u, x=2.6, cooler=False):
    """+5 V de la fuente a VIN con el 1000 µF (y el cooler, si va); GND del devkit a masa. Sin cruces entre los dos."""
    d += elm.Line().at(u.VIN).left(x).color(ROJO)
    d += (c := elm.Dot().color(ROJO))
    if cooler:
        d += elm.Line().left(2.4).color(ROJO)
        d += (m := elm.Dot().color(ROJO))
        d += elm.Motor().at(m.center).down().label('cooler 5 V\n30×30, 2 cables', loc='top')
        d += elm.Ground()
        d += elm.Line().at(m.center).left(1.2).color(ROJO)
    else:
        d += elm.Line().left(1.2).color(ROJO)
    d += elm.Label().label('+5 V', loc='left', color=ROJO)
    d += elm.Capacitor(polar=True).at(c.center).down().label('1000 µF', loc='bottom')
    d += elm.Ground()
    d += elm.Line().at(u.GND).left(0.8)
    d += elm.Ground()


def vdd(d, punto, texto='3V3', largo=0.6, hacia='left', color=NARANJA):
    d += getattr(elm.Line().at(punto), hacia)(largo).color(color)
    d += elm.Vdd().label(texto).color(color)


def masa(d, punto, largo=0.6, hacia='left'):
    d += getattr(elm.Line().at(punto), hacia)(largo)
    d += elm.Ground()


def red(d, punto, texto, largo=1.0, hacia='right', color='black'):
    """Etiqueta de red: un cable que termina en un nombre (se une con el mismo nombre en otra parte del dibujo)."""
    d += getattr(elm.Line().at(punto), hacia)(largo).color(color)
    d += elm.Label().label(texto, loc='right' if hacia == 'right' else 'left', color=color)


def pie(d, punto, texto, color='black', hacia='down'):
    """Pin de alimentación de un módulo: abajo, masa con su símbolo; si no, el nombre de la red (3V3, +5 V, GND)."""
    d += getattr(elm.Line().at(punto), hacia)(0.5).color(color)
    if texto == 'GND' and hacia == 'down':
        d += elm.Ground()
    else:
        loc = {'down': 'bottom', 'up': 'top', 'right': 'right', 'left': 'left'}[hacia]
        d += elm.Label().label(texto, loc=loc, color=color, fontsize=10)


def reles(d, u, gpios, titulo, cargas, dx=4.0, dy=0.0, cables=True, paso=1.0, alim='abajo'):
    """Módulo de relés de disparo en bajo: IN alineados con los GPIO, cargas a la derecha, alimentación abajo."""
    n = len(gpios)
    pw = ['VCC', ('GND', 'GNDl'), 'JD-VCC', ('GND', 'GNDp')]
    m = bloque(titulo, [f'IN{i}' for i in range(1, n + 1)], [f'CH{i}' for i in range(1, n + 1)],
               **{alim: pw}, ancho=4.8, pad=1.4, paso=paso, tit='top' if alim == 'abajo' else 'bottom')
    x, y = u.absanchors[an(gpios[0])]
    d += m.anchor('IN1').at((x + dx, y + dy))
    for i, g in enumerate(gpios if cables else (), 1):
        d += elm.Line().at(getattr(u, an(g))).to(getattr(m, f'IN{i}'))
    for i, carga in enumerate(cargas, 1):
        red(d, getattr(m, f'CH{i}'), carga, 0.8, color=GRIS)
    h = 'down' if alim == 'abajo' else 'up'
    pie(d, m.VCC, '3V3', NARANJA, h)
    pie(d, m.GNDl, 'GND', hacia=h)
    pie(d, m.JD_VCC, '+5 V', ROJO, h)
    pie(d, m.GNDp, 'GND', hacia=h)
    return m

# ------------------------------------------------------------------------------------------------------------ potencia
def potencia():
    gp8 = ['GPIO16', 'GPIO17', 'GPIO18', 'GPIO19', 'GPIO21', 'GPIO22', 'GPIO23', 'GPIO25']
    gp4 = ['GPIO13', 'GPIO33', 'GPIO4', 'GPIO27']
    d = nuevo('POTENCIA — relés (disparo en bajo, jumper JD-VCC sacado)',
              'VCC de los módulos a 3V3 y JD-VCC a los +5 V centrales: así el alto de 3,3 V suelta el relé de verdad.\n'
              'Contactos COM–NA salvo CH8 (ventilación), que va COM–NC: relé suelto = ventiladores andando.\n'
              'Los 220 V de las cargas no se dibujan: ver PINOUT.md, "Bornes de carga".')
    d += (u := esp32(der=gp8 + gp4))
    alimentacion(d, u)
    reles(d, u, gp8, 'Módulo de 8 relés', ['lámpara 1 (NA)', 'lámpara 2 (NA)', 'lámpara 3 (NA)', 'lámpara 4 (NA)',
                                           'extracción, S5 (NA)', 'deshumidificador, S6 (NA)', 'válvula CO₂ (NA)',
                                           'ventilación, S8 (NC)'])
    # El de 4 va más abajo, para dejar lugar a la alimentación del de 8; cables en Z sin cruzarse.
    m4 = reles(d, u, gp4, 'Módulo de 4 relés', ['calefacción, S9 (NA)', 'humidificación, S10 (NA)',
                                                'libre, S11 (NA)', 'libre, S12 (NA)'], dy=-5.0, cables=False)
    for i, (g, k) in enumerate(zip(gp4, (3.2, 2.4, 1.6, 0.8)), 1):
        destino = getattr(m4, f'IN{i}')
        d += elm.Line().at(getattr(u, g)).right(k)
        d += elm.Line().down().toy(destino)
        d += elm.Line().right().tox(destino)
    guardar(d, 'Potencia', 'esquema-reles')

    d = nuevo('POTENCIA — dim y puerta',
              'Dim: transistor saturado = DIM a masa = luces al mínimo. El 10 kΩ lo mantiene cortado mientras arranca el ESP32.\n'
              'Puerta: switch de microondas COM–NO, cerrado con la puerta cerrada = GPIO35 bajo.\n'
              'GPIO35 no tiene pull-up interno: sin el 1 kΩ la entrada flota y puede leer «cerrada».')
    d += (u := esp32(der=('GPIO32', 'GPIO35'), paso=5.0))
    alimentacion(d, u)
    # Dim
    d += elm.Resistor().at(u.GPIO32).right().label('1 kΩ')
    d += (b := elm.Dot())
    d += elm.Line().right(0.8)
    d += (q := elm.BjtNpn(circle=True).anchor('base').label('2N2222', loc='right'))
    d += elm.Line().at(q.emitter).down(0.6)
    d += (e := elm.Dot())
    d += elm.Line().down(0.5)
    d += elm.Ground()
    d += elm.Resistor().at(b.center).down().toy(e.center).label('10 kΩ', loc='bottom')
    d += elm.Line().tox(e.center)
    d += elm.Line().at(e.center).right(3.0)
    d += elm.Label().label('DIM− de los drivers MOSO', loc='right')
    d += elm.Line().at(q.collector).up(0.5)
    d += elm.Line().tox(e.center[0] + 3.0).color(VIOLETA)
    d += elm.Label().label('DIM+ de los drivers MOSO', loc='right', color=VIOLETA)
    # Puerta
    d += elm.Line().at(u.GPIO35).right(1.5)
    d += (p := elm.Dot())
    d += elm.Resistor().up().label('1 kΩ\nobligatorio', loc='bottom')
    d += elm.Vdd().label('3V3').color(NARANJA)
    d += elm.Line().at(p.center).right(2.0)
    d += (p2 := elm.Dot())
    d += elm.Capacitor().down().label('100 nF\n(opcional)', loc='bottom')
    d += elm.Ground()
    d += elm.Line().at(p2.center).right(2.0)
    d += elm.Switch().down().label('switch de\nmicroondas\nCOM–NO', loc='bottom')
    d += elm.Ground()
    guardar(d, 'Potencia', 'esquema-dim-puerta')


# -------------------------------------------------------------------------------------------------------------- clima
def clima():
    d = nuevo('CLIMA — sensores, riel de 5 V y cooler',
              'I²C a 3V3 con pull-ups a 3V3 (los traen los módulos; si ninguno, 4,7 kΩ por línea). Una dirección por sensor.\n'
              'DHT opcionales: DATA por el BSS138 (LV a 3V3, HV a 5 V). Puertos vacíos no generan entidades.\n'
              'Divisor 10 kΩ / 10 kΩ 1 %: 2,5 V en GPIO35 con el riel en 5 V; el firmware multiplica por 2.')
    d += (u := esp32(der=('GPIO21', 'GPIO22', 'GPIO4', 'GPIO16', 'GPIO17', 'GPIO35'), paso=2.6))
    alimentacion(d, u, cooler=True)
    # Bus I2C: dos rieles horizontales con los sensores colgando.
    x0, ysda = u.absanchors['GPIO21']
    _, yscl = u.absanchors['GPIO22']
    xs = [x0 + 3.5, x0 + 8.5, x0 + 13.5]
    d += elm.Line().at(u.GPIO21).tox(xs[-1] + 4.6).color(AZUL)
    d += elm.Label().label('SDA', loc='right', color=AZUL)
    d += elm.Line().at(u.GPIO22).tox(xs[-1] + 4.6).color(VERDE)
    d += elm.Label().label('SCL', loc='right', color=VERDE)
    for x, (nom, addr) in zip(xs, [('SHT31', 'ADDR→GND: 0x44'), ('SHT30', 'ADDR→3V3: 0x45'), ('BH1750', 'ADDR→GND: 0x23')]):
        d += (sen := bloque(f'{nom}\n{addr}', abajo=('VCC', 'GND', 'SDA', 'SCL'), ancho=3.6, lbl=10)
              .anchor('VCC').at((x, ysda + 3.0)))
        d += elm.Line().at(sen.SDA).toy(ysda).color(AZUL)
        d += elm.Dot().color(AZUL)
        d += elm.Line().at(sen.SCL).toy(yscl).color(VERDE)
        d += elm.Dot().color(VERDE)
        d += elm.Line().at(sen.VCC).down(0.4).color(NARANJA)
        d += elm.Label().label('3V3', loc='bottom', color=NARANJA, fontsize=9)
        d += elm.Line().at(sen.GND).down(0.4)
        d += elm.Label().label('GND', loc='bottom', fontsize=9)
    # DHT por BSS138
    x4, y4 = u.absanchors['GPIO4']
    d += (lv := bloque('BSS138 4 canales', izq=('LV1', 'LV2', 'LV3'), der=('HV1', 'HV2', 'HV3'),
                       abajo=('LV', 'GND', 'HV'), paso=2.6, ancho=3.6)
          .anchor('LV1').at((x4 + 7.0, y4)))
    for i, g in enumerate(('GPIO4', 'GPIO16', 'GPIO17'), 1):
        d += elm.Line().at(getattr(u, g)).to(getattr(lv, f'LV{i}')).color(VIOLETA)
        d += elm.Line().at(getattr(lv, f'HV{i}')).right(2.0).color(VIOLETA).label(f'DHT {i}', loc='top', color=VIOLETA)
        d += (dh := bloque('', izq=('DATA',), der=('VCC', 'GND'), ancho=2.6, pad=0.3, paso=0.8, lbl=10)
              .anchor('DATA'))
        pie(d, dh.VCC, '5 V', ROJO, 'right')
        pie(d, dh.GND, 'GND', hacia='right')
    pie(d, lv.LV, '3V3', NARANJA)
    pie(d, lv.GND, 'GND')
    pie(d, lv.HV, '+5 V', ROJO)
    # Divisor del riel
    d += elm.Line().at(u.GPIO35).right(1.5)
    d += (m := elm.Dot())
    d += elm.Resistor().down().label('10 kΩ', loc='bottom')
    d += elm.Ground()
    d += elm.Resistor().at(m.center).right().label('10 kΩ')
    d += elm.Line().right(0.4).color(ROJO)
    d += elm.Label().label('+5 V (VIN)', loc='right', color=ROJO)
    guardar(d, 'Clima', 'esquema')
    clima_co2()


def clima_co2():
    d = nuevo('CLIMA — CO₂ y buzzer (si van)',
              'SCD30/40/41 al mismo bus I²C que los otros sensores, a 3V3. MH-Z19 o SenseAir S8 por UART a 9600 baudios:\n'
              'TX del sensor a GPIO33, RX del sensor a GPIO32, alimentado con 5 V (VIN). Por UART va uno solo; por I²C, SCD30 y SCD4x pueden ir juntos.\n'
              'Buzzer activo de 3 pines con transistor propio: I/O a GPIO18; suena desde 5000 ppm y calla debajo de 4000.\n'
              'Tensión del buzzer: leer la serigrafía del módulo. ESP32-C3: otros pines, ver PINOUT.md.')
    d += (u := esp32(der=('GPIO21', 'GPIO22', 'GPIO32', 'GPIO33', 'GPIO18'), paso=2.8))
    alimentacion(d, u)
    x, y = u.absanchors['GPIO21']
    d += (s := bloque('SCD30/40/41 (I²C)', izq=('SDA', 'SCL'), der=('VCC', 'GND'), paso=2.8, ancho=3.6)
          .anchor('SDA').at((x + 4.0, y)))
    d += elm.Line().at(u.GPIO21).to(s.SDA).color(AZUL)
    d += elm.Line().at(u.GPIO22).to(s.SCL).color(VERDE)
    pie(d, s.VCC, '3V3', NARANJA, 'right')
    pie(d, s.GND, 'GND', hacia='right')
    x, y = u.absanchors['GPIO32']
    d += (m := bloque('MH-Z19 o S8 (UART)', izq=('RX', 'TX'), der=('VCC', 'GND'), paso=2.8, ancho=3.6)
          .anchor('RX').at((x + 4.0, y)))
    d += elm.Line().at(u.GPIO32).to(m.RX).color(AZUL)
    d += elm.Line().at(u.GPIO33).to(m.TX).color(VERDE)
    pie(d, m.VCC, '5 V (VIN)', ROJO, 'right')
    pie(d, m.GND, 'GND', hacia='right')
    x, y = u.absanchors['GPIO18']
    d += (bz := bloque('Buzzer activo (módulo)', izq=('I/O',), der=('VCC', 'GND'), paso=0.8, ancho=3.6)
          .anchor('I_O').at((x + 4.0, y)))
    d += elm.Line().at(u.GPIO18).to(bz.I_O)
    pie(d, bz.VCC, '3V3 o 5 V (ver módulo)', NARANJA, 'right')
    pie(d, bz.GND, 'GND', hacia='right')
    guardar(d, 'Clima', 'esquema-co2')


# --------------------------------------------------------------------------------------------------------------- riego
def riego():
    d = nuevo('RIEGO — relés y flotantes de la solución',
              'Flotantes de contacto: cierran a GND con agua; pull-up interno + 10 kΩ a 3V3, 1 kΩ en serie al cable y 100 nF\n'
              'a GND. Relés: VCC a 3V3, JD-VCC a +5 V con el jumper sacado. Zonas y flotantes, opcionales. Cada relé corta un cable\n'
              'de su carga (fase o +) con fusible antes; con 220 V, la tierra va directa. El desagote no es parte del sistema.')
    # Con un módulo de 8: bomba y las seis zonas, y queda un canal libre. Con uno de 4: bomba y zonas 1 a 3.
    gp = ['GPIO16', 'GPIO17', 'GPIO18', 'GPIO21', 'GPIO22', 'GPIO23', 'GPIO13']
    fl = [('GPIO27', 'BAJO (aviso)'), ('GPIO32', 'CORTE (traba el riego)')]
    d += (u := esp32(der=gp + [g for g, _ in fl], paso=3.0))
    alimentacion(d, u)
    reles(d, u, gp, 'Módulo de 8 relés (CH8 libre)', ['bomba de riego', 'zona 1', 'zona 2 (opcional)', 'zona 3 (opcional)',
                                                      'zona 4 (opcional)', 'zona 5 (opcional)', 'zona 6 (opcional)'],
          paso=3.0, alim='arriba')
    for g, nom in fl:
        d += elm.Line().at(getattr(u, g)).right(1.0)
        d += (n1 := elm.Dot())
        d += elm.Resistor().up().length(1.4).label('10 kΩ', loc='bottom', fontsize=9)
        d += elm.Label().label('3V3', loc='top', color=NARANJA, fontsize=10)
        d += elm.Line().at(n1.center).right(1.0)
        d += (n2 := elm.Dot())
        d += elm.Capacitor().down().length(1.2).label('100 nF', loc='bottom', fontsize=9)
        d += elm.Ground()
        d += elm.Resistor().at(n2.center).right().label('1 kΩ')
        d += elm.Line().right(2.0).label('cable', loc='top', color=GRIS, fontsize=9)
        d += elm.SwitchReed().down().length(1.6).label(f'flotante\n{nom}', loc='bottom')
        d += elm.Ground()
    guardar(d, 'Riego', 'esquema')


NODOS = {'potencia': potencia, 'clima': clima, 'riego': riego}

if __name__ == '__main__':
    for n in (sys.argv[1:] or NODOS):
        NODOS[n]()
