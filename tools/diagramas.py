"""Diagramas de circuito de las lecciones (aprender/) y las guías (guias/) (schemdraw + matplotlib).
Genera aprender/img/*.svg y guias/img/*.svg. Los dibujos físicos (tablero, tubo, prensacables, multímetro) no salen
de acá: son SVG escritos a mano con la misma paleta.
Uso: python tools/diagramas.py [nombre ...]   (sin argumentos: todos)
Misma convención, paleta y SVG sin fecha que tools/esquemas.py, de donde se importan. Cada SVG lleva fondo blanco
propio, para que se lea en el modo oscuro de GitHub. Valores y pines, sólo los de los PINOUT y las docs."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from esquemas import ROJO, NARANJA, AZUL, VERDE, VIOLETA, GRIS, RAIZ, bloque, esp32, nuevo, pie, red  # noqa: E402
import schemdraw.elements as elm  # noqa: E402


def guardar(d, carpeta, nombre):
    out = RAIZ / carpeta / 'img'
    out.mkdir(parents=True, exist_ok=True)
    bb = d.get_bbox()
    d += elm.Label().at((bb.xmin, bb.ymax + 1.4)).label(d.titulo, fontsize=15, halign='left')
    if d.nota:
        d += elm.Label().at((bb.xmin, bb.ymin - 1.0)).label(d.nota, fontsize=10, color=GRIS, halign='left', valign='top')
    svg = out / f'{nombre}.svg'
    d.save(str(svg), transparent=False)  # fondo blanco propio: se lee igual en el modo oscuro
    svg.write_bytes(svg.read_bytes().replace(b'\r\n', b'\n'))
    print(f'{carpeta}/img/{nombre}.svg')


# ------------------------------------------------------------------------------------------------------------- aprender
def simbolos():
    d = nuevo('Los símbolos de nuestros esquemas',
              'Una línea es un cable. Con punto, se unen; sin punto, se cruzan y no se tocan.\n'
              'Los rótulos iguales (3V3, GND, +5 V) están unidos aunque no se dibuje la línea entre ellos.\n'
              'El color sólo ayuda a seguir el cable: no cambia nada eléctrico.')
    d += elm.Line().at((0, 0)).right(3)
    d += elm.Line().at((1.5, -1.5)).up(3)
    d += elm.Dot().at((1.5, 0))
    d += elm.Label().at((1.5, -2.4)).label('se unen')
    d += elm.Line().at((5, 0)).right(3)
    d += elm.Line().at((6.5, -1.5)).up(3)
    d += elm.Label().at((6.5, -2.4)).label('no se tocan')
    d += elm.Line().at((10.5, 1.5)).down(1.5)
    d += elm.Ground()
    d += elm.Label().at((10.5, -2.4)).label('GND')
    d += elm.Line().at((13.5, -1)).up(2.5).color(NARANJA)
    d += elm.Vdd().label('3V3').color(NARANJA)
    d += elm.Label().at((13.5, -2.4)).label('rótulo')
    d += elm.Resistor().at((16, 0)).right(3).label('10 kΩ')
    d += elm.Label().at((17.5, -2.4)).label('resistencia')
    d += elm.Capacitor(polar=True).at((21.5, 0)).right(3).label('1000 µF')
    d += elm.Label().at((23, -2.4)).label('capacitor con +')
    guardar(d, 'aprender', '01-simbolos')


def divisor():
    d = nuevo('Divisor de tensión: el riel de 5 V de Clima',
              'Dos resistencias iguales en serie, de 5 V a GND. Por las dos pasa\n'
              'la misma corriente: 5 V ÷ 20 kΩ = 0,25 mA. En el medio queda la mitad:\n'
              '2,5 V. El firmware lo multiplica por 2 y publica «Riel 5V».\n'
              'Fuente: PINOUT de Clima, «Medición del riel de 5 V».')
    d += (n := elm.Dot())
    d += elm.Resistor().up().label('10 kΩ 1 %', loc='bottom')
    d += elm.Vdd().label('+5 V (VIN)').color(ROJO)
    d += elm.Resistor().at(n.center).down().label('10 kΩ 1 %', loc='bottom')
    d += elm.Ground()
    d += elm.Line().at(n.center).right(2.0).color(AZUL)
    d += elm.Label().label('GPIO35: 2,5 V', loc='right', color=AZUL)
    guardar(d, 'aprender', '02-divisor')


def caida_cable():
    d = nuevo('Caída en el cable: lo que sale de la fuente no es lo que llega al nodo',
              'La corriente va por el hilo de +5 V y vuelve por el de GND: cae tensión en los dos.\n'
              'Más largo, más fino o más corriente (los picos de WiFi) = más caída. El regulador del devkit\n'
              'pide ~4,3 V en VIN; el 1000 µF cubre los picos de milisegundos.\n'
              'Fuentes: HARDWARE §3, PINOUT de Clima («Consumo»).')
    d += (f := elm.SourceV().up().label('fuente central\n5,1-5,2 V', loc='bottom'))
    d += elm.Resistor().right().label('hilo de +5 V', loc='top').color(ROJO)
    d += elm.Line().right(1.2).color(ROJO)
    d += (b := elm.Dot().color(ROJO))
    d += (c := elm.Capacitor(polar=True).down().label('1000 µF', loc='bottom'))
    d += (g := elm.Dot())
    d += elm.Resistor().left().tox(f.end[0] + 2.5).label('hilo de GND', loc='bottom')
    d += elm.Line().tox(f.start[0])
    x, y = b.center
    d += (m := bloque('Nodo\n(devkit)', izq=('VIN', 'GND'), paso=2.5, ancho=3.0).anchor('VIN').at((x + 4.5, y)))
    d += elm.Line().at(b.center).to(m.VIN).color(ROJO)
    d += elm.Line().at(g.center).to(m.GND)
    d += elm.Label().at((x + 2.25, y + 0.35)).label('en VIN: un poco menos', fontsize=10, color=ROJO)
    guardar(d, 'aprender', '02-caida-cable')


def cinco_a_tres():
    d = nuevo('5 V y 3,3 V en un Clima',
              'El devkit recibe 5 V en VIN, y su regulador da 3,3 V en el pin 3V3, que es una salida.\n'
              'Los sensores I²C van a 3V3: sus líneas nunca pasan de 3,3 V. El DHT va a 5 V y su DATA\n'
              'cruza por el BSS138, con un pull-up de cada lado. Del lado de los GPIO, nunca más de 3,3 V.\n'
              'Fuente: PINOUT de Clima.')
    d += (u := esp32(izq=('VIN', '3V3', 'GND'), der=('GPIO21', 'GPIO22', 'GPIO4'), paso=3.4))
    pie(d, u.VIN, '+5 V', ROJO, 'left')
    pie(d, u['3V3'], '3V3 (salida)', NARANJA, 'left')
    d += elm.Line().at(u.GND).left(0.6)
    d += elm.Ground()
    x, y = u.absanchors['GPIO21']
    d += (s := bloque('Sensor I²C', izq=('SDA', 'SCL'), der=('VCC', 'GND'), paso=3.4, ancho=3.0)
          .anchor('SDA').at((x + 4.0, y)))
    d += elm.Line().at(u.GPIO21).to(s.SDA).color(AZUL)
    d += elm.Line().at(u.GPIO22).to(s.SCL).color(VERDE)
    pie(d, s.VCC, '3V3', NARANJA, 'right')
    pie(d, s.GND, 'GND', hacia='right')
    x, y = u.absanchors['GPIO4']
    d += (lv := bloque('BSS138', izq=('LV1',), der=('HV1',), abajo=('LV', 'GND', 'HV'), paso=1.0, ancho=3.0)
          .anchor('LV1').at((x + 4.0, y)))
    d += elm.Line().at(u.GPIO4).to(lv.LV1).color(VIOLETA)
    pie(d, lv.LV, '3V3', NARANJA)
    pie(d, lv.GND, 'GND')
    pie(d, lv.HV, '+5 V', ROJO)
    d += elm.Line().at(lv.HV1).right(1.6).color(VIOLETA)
    d += (dh := bloque('DHT', izq=('DATA',), der=('VCC', 'GND'), paso=0.8, ancho=2.4, pad=0.3).anchor('DATA'))
    pie(d, dh.VCC, '5 V', ROJO, 'right')
    pie(d, dh.GND, 'GND', hacia='right')
    guardar(d, 'aprender', '03-5v-y-3v3')


def pull_up_down():
    d = nuevo('Pull-up y pull-down',
              'Izquierda, la puerta de la Potencia: el 1 kΩ a 3V3 es obligatorio, porque GPIO35\n'
              'no tiene pull-up interno (README de Potencia). Suelto, el pin lee alto; con el contacto\n'
              'cerrado, bajo. Un cable cortado se lee «abierta». Derecha, un pull-down: al revés.\n'
              'Los pulls internos del ESP32 son de ~45 kΩ (hoja del ESP32, tabla 5-3).')
    d += elm.Vdd().label('3V3').color(NARANJA)
    d += elm.Resistor().down().label('1 kΩ', loc='bottom')
    d += (n := elm.Dot())
    d += elm.Switch().down().label('switch de puerta\nCOM–NO', loc='bottom')
    d += elm.Ground()
    d += elm.Line().at(n.center).right(1.6).color(AZUL)
    d += elm.Label().label('GPIO35', loc='right', color=AZUL)
    d += elm.Label().at((n.center[0] - 1.6, n.center[1] - 4.1)).label(
        'PULL-UP\nsuelto: alto · cerrado: bajo', halign='left', fontsize=10)
    d += elm.Vdd().at((n.center[0] + 8.0, n.center[1] + 2.5)).label('3V3').color(NARANJA)
    d += elm.Switch().down().label('contacto', loc='bottom')
    d += (p := elm.Dot())
    d += elm.Resistor().down().label('pull-down', loc='bottom')
    d += elm.Ground()
    d += elm.Line().at(p.center).right(1.6).color(AZUL)
    d += elm.Label().label('GPIO', loc='right', color=AZUL)
    d += elm.Label().at((p.center[0] - 1.6, p.center[1] - 4.1)).label(
        'PULL-DOWN\nsuelto: bajo · cerrado: alto', halign='left', fontsize=10)
    guardar(d, 'aprender', '06-pull-up-pull-down')


def modulo_reles():
    d = nuevo('Módulo de relés: VCC y JD-VCC separados (un canal)',
              'Con el jumper JD-VCC sacado hay dos alimentaciones. Los IN, del lado de VCC (3V3 del ESP32); las bobinas,\n'
              'de JD-VCC (+5 V de la fuente, con su GND). Así el alto de 3,3 V suelta el relé de verdad.\n'
              'Disparo en bajo: IN a GND prende el relé. Las bobinas de los 12 relés de la Potencia tiran ~1 A.\n'
              'Fuentes: PINOUT de Potencia y PUESTA-EN-MARCHA §1.0. Los 220 V de la carga no se dibujan.')
    d += (u := esp32(izq=('3V3', 'GND'), der=('GPIO16',), paso=1.6))
    d += elm.Line().at(u['3V3']).left(0.6).color(NARANJA)
    d += elm.Label().label('3V3', loc='left', color=NARANJA)
    d += elm.Line().at(u.GND).left(0.6)
    d += elm.Ground()
    x, y = u.absanchors['GPIO16']
    d += (m := bloque('Módulo de relés, canal 1\n(jumper JD-VCC sacado)', izq=('IN1', 'VCC', ('GND', 'GNDl')),
                      der=('COM', 'NA', 'NC'), abajo=('JD-VCC', ('GND', 'GNDp')), paso=1.6, ancho=5.4, pad=1.0)
          .anchor('IN1').at((x + 4.0, y)))
    d += elm.Line().at(u.GPIO16).to(m.IN1).color(AZUL)
    pie(d, m.VCC, '3V3', NARANJA, 'left')
    pie(d, m.GNDl, 'GND del ESP32', hacia='left')
    pie(d, m.JD_VCC, '+5 V', ROJO)
    pie(d, m.GNDp, 'GND')
    for p, txt in (('COM', 'COM: común de la carga'), ('NA', 'NA: cerrado con el relé prendido'),
                   ('NC', 'NC: cerrado con el relé suelto')):
        red(d, getattr(m, p), txt, 0.8, color=GRIS)
    guardar(d, 'aprender', '07-modulo-reles')


def bus_i2c():
    d = nuevo('Bus I²C con sus pull-ups (Clima)',
              'Los chips sólo bajan SDA y SCL a GND; los pull-ups las suben a 3,3 V. Si los módulos ya los traen, no se\n'
              'agregan: estos 4,7 kΩ van sólo si ninguno los tiene. Cada chip, una dirección: dos SHT3x andan con ADDR\n'
              'distinto. Un cruce sin punto no es una conexión. Fuente: PINOUT de Clima, «I²C · todos los sensores a 3V3».')
    d += (u := esp32(izq=(), der=('GPIO21', 'GPIO22'), paso=1.6))
    x0, ysda = u.absanchors['GPIO21']
    _, yscl = u.absanchors['GPIO22']
    xs = [x0 + 6.0, x0 + 12.0, x0 + 18.0]
    d += elm.Line().at(u.GPIO21).tox(xs[-1] + 4.2).color(AZUL)
    d += elm.Label().label('SDA', loc='right', color=AZUL)
    d += elm.Line().at(u.GPIO22).tox(xs[-1] + 4.2).color(VERDE)
    d += elm.Label().label('SCL', loc='right', color=VERDE)
    for x, y, color in ((x0 + 1.4, ysda, AZUL), (x0 + 3.0, yscl, VERDE)):
        d += elm.Dot().at((x, y)).color(color)
        d += elm.Resistor().at((x, y)).up().toy(ysda + 3.6).label('4,7 kΩ', loc='bottom', fontsize=9).color(color)
        d += elm.Vdd().label('3V3').color(NARANJA)
    for x, (nom, addr) in zip(xs, [('SHT3x', 'ADDR→GND: 0x44'), ('SHT3x', 'ADDR→3V3: 0x45'),
                                   ('BH1750', 'ADDR→GND: 0x23')]):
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
    guardar(d, 'aprender', '08-bus-i2c')


# ---------------------------------------------------------------------------------------------------------------- guías
def alarma_serie():
    d = nuevo('La alarma de CO₂ en serie con la válvula',
              'La válvula recibe tensión sólo si pasan las dos cosas: Canopilot manda ON (CH7 cerrado) y la alarma está\n'
              'alimentada y sin disparo (su contacto cerrado). Sin tensión o disparada, la alarma abre y la válvula, que es NC,\n'
              'cierra. Tensión de la válvula: la tuya (HARDWARE §2.1 recomienda una de 220 V). Con 220 V, con las térmicas bajas.\n'
              'Fuentes: HARDWARE §4, PUESTA-EN-MARCHA §1.8.')
    d += (f := elm.SourceV().up().label('alimentación\nde la válvula', loc='bottom'))
    d += elm.Line().right(1.0)
    d += elm.Switch().right().label('CH7 · COM–NA\n(relé de la Potencia)', loc='top')
    d += elm.Line().right(1.0)
    d += elm.Switch().right().label('contacto de la alarma\n(cerrado: alimentada\ny sin disparo)', loc='top')
    d += elm.Line().right(1.0)
    d += (v := elm.Inductor2().down().label('válvula de CO₂\nsolenoide NC,\nde resorte', loc='bottom'))
    d += elm.Line().tox(f.start[0])
    guardar(d, 'guias', 'alarma-serie')


def alarma_intermedio():
    d = nuevo('Alarma que no es fail-safe: con un relé intermedio (sin probar)',
              'Izquierda: la bobina del relé intermedio se alimenta de la MISMA fuente que la alarma, a través del contacto\n'
              'de la alarma que está cerrado en reposo. Derecha: el NA de ese relé va en serie con CH7 y la válvula.\n'
              'Sin tensión en la alarma, o con la alarma disparada, la bobina cae y la válvula queda sin tensión.\n'
              'Este relé también se puede soldar: pasá las tres pruebas de PUESTA §1.8. Armado sin probar en banco.')
    d += (fa := elm.SourceV().up().label('fuente de\nla alarma', loc='bottom'))
    d += elm.Switch(nc=True).right().label('contacto de la alarma\n(cerrado en reposo)', loc='top')
    d += elm.Line().right(3.0)
    d += (bob := elm.Inductor2().down().label('bobina del\nrelé intermedio', loc='top'))
    d += elm.Line().tox(fa.start[0])
    x = bob.start[0] + 4.5
    d += (k := elm.Switch().at((x, fa.start[1])).up().label('NA del relé\nintermedio', loc='bottom'))
    d += elm.Line().at(bob.center).to(k.center).linestyle('--').color(GRIS)
    d += elm.Switch().at(k.end).right().label('CH7 · COM–NA', loc='top')
    d += elm.Inductor2().right().label('válvula NC', loc='top')
    d += elm.Line().right(0.8)
    d += (fv := elm.SourceV().down().reverse().label('alimentación\nde la válvula', loc='bottom'))
    d += elm.Line().tox(x)
    guardar(d, 'guias', 'alarma-rele-intermedio')


DIBUJOS = {'01-simbolos': simbolos, '02-divisor': divisor, '02-caida-cable': caida_cable, '03-5v-y-3v3': cinco_a_tres,
           '06-pull-up-pull-down': pull_up_down, '07-modulo-reles': modulo_reles, '08-bus-i2c': bus_i2c,
           'alarma-serie': alarma_serie, 'alarma-rele-intermedio': alarma_intermedio}

if __name__ == '__main__':
    for n in (sys.argv[1:] or DIBUJOS):
        DIBUJOS[n]()
