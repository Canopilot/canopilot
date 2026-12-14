// Potencia en las Waveshare: relés en la placa, dim por PWM (2N2222) y switch de la puerta. Estilo B, como
// potencia-esquema-reles.mjs y potencia-esquema-dim-puerta.mjs. node tools/diagramas/potencia-esquema-ws.mjs
// Pines: Nodos/Potencia/potencia-s3.yaml, potencia-s3-6ch.yaml y PINOUT.md («Placas Waveshare»).
import {
  C, RED, t, negrita, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto, rotulo, tierra, terminal,
} from './estilo.mjs';
import { bornesWS, alimentacionWS, patita, resistencia, npn, interruptor } from './piezas-esquema.mjs';

const W = 840, TOP = 84, EX = 160, EW = 220, ER = EX + EW, XT = ER + 32;
const fila = (i) => TOP + 80 + i * 32;
const VIN = bornesWS(fila(0), fila(1));
const carga = (i) => (i < 2 ? t(`Lámpara ${i + 1}`, `Lamp ${i + 1}`) : t(`Salida ${i + 1}`, `Output ${i + 1}`));
const notaDim = () => [t('Dim: transistor saturado = DIM a masa = luces al mínimo. El 10 kΩ lo mantiene cortado mientras arranca el ESP32.',
  'Dim: transistor saturated = DIM to ground = lights at minimum. The 10 kΩ keeps it off while the ESP32 boots.')];
const LEY = () => [[RED.v5, '+12/24 V'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')], [RED.carga, t('Carga', 'Load')], [RED.aux, 'DIM+']];

// Relés de la placa: cada CH a su borne, con el nombre de fábrica (CH1 y CH2 lámparas; el resto, salidas).
function reles(E, n) {
  const der = E.der.slice(0, n);
  return {
    fondo: cable(der.map((p) => `M${p.x} ${p.y}H${XT - 4}`).join(''), RED.carga, 1.8),
    frente: der.map((p, i) => terminal(XT, p.y) + texto(XT + 12, p.y + 4.5, negrita(carga(i)), { clase: 'car' })).join(''),
  };
}

// Dim: el GPIO → 1 kΩ → base; 10 kΩ de base a masa; colector a DIM+, emisor a DIM− y masa (como el del devkit).
function dim(E, g, YD) {
  const XB = ER + 114, YE = YD + 66, XD = ER + 250, q = npn(ER + 130, YD), [cx, cy] = q.c, [ex, ey] = q.e;
  let s = cable(`M${E.pin(g).x} ${YD}H${ER + 20}`, RED.sig) + resistencia(ER + 20, YD, ER + 84, YD, { col1: RED.sig }) +
    cable(`M${ER + 84} ${YD}H${ER + 130}`, RED.sig);
  s += resistencia(XB, YD, XB, YE, { col1: RED.sig, col2: RED.gnd });
  s += cable(`M${XB} ${YE}H${XD - 4}M${ex} ${ey}V${YE + 16}`, RED.gnd) + tierra(ex, YE + 16);
  s += cable(`M${cx} ${cy}V${YD - 46}H${XD - 4}`, RED.aux);
  s += q.svg + punto(XB, YD, RED.sig) + punto(ex, YE, RED.gnd) + terminal(XD, YD - 46) + terminal(XD, YE);
  s += texto(ER + 52, YD - 14, '1 kΩ', { ancla: 'middle' }) + texto(XB - 12, (YD + YE) / 2 + 5, '10 kΩ', { ancla: 'end' });
  s += texto(ex + 22, YD + 5, '2N2222');
  s += texto(XD + 12, YD - 46 + 4.5, t('DIM+ de los drivers MOSO', 'DIM+ of the MOSO drivers'), { clase: 'car' });
  s += texto(XD + 12, YE + 4.5, t('DIM− de los drivers MOSO', 'DIM− of the MOSO drivers'), { clase: 'car' });
  return s;
}

// Rótulos del switch de microondas (NO arriba, COM abajo) y su nombre a la derecha.
const rotulosSwitch = (XS, k) =>
  texto(XS - 12, k.a + 4.5, 'NO', { ancla: 'end', color: C.muted }) + texto(XS - 12, k.b + 4.5, 'COM', { ancla: 'end', color: C.muted }) +
  texto(XS + 24, k.a + 13, t('Switch de', 'Microwave'), { peso: 600 }) + texto(XS + 24, k.a + 30, t('microondas', 'switch'), { peso: 600 });

// Texto chico adentro de la placa, a la izquierda de un pin: el número de pata.
const alLado = (p, s) => texto(p.cx - p.pw / 2 - 8, p.y + 4.5, s, { tam: 12.5, color: C.muted, ancla: 'end' });
const rotuloGrupo = (y, s) => texto(ER - 12, y - 26, s, { tam: 12.5, color: C.muted, ancla: 'end' });

guardar('potencia-esquema-s3w', 'Nodos/Potencia/diagramas/esquema-s3w', () => {
  const YD = 470, YG = 566, YP = 640, YQ = 704, XS = 520, YB = YQ + 32;
  const notas = [
    [t('Lámparas: CH1 y CH2. Qué hace cada CH y si va en NA o NC se elige en el master.',
      'Lamps: CH1 and CH2. What each CH does and whether it goes on NO or NC is chosen in the master.')],
    notaDim(),
    [t('Puerta: el switch cierra con la puerta cerrada. DI1 es una entrada aislada: va de DI1 a DGND, sin resistencias.',
      'Door: the switch closes with the door shut. DI1 is an isolated input: it goes from DI1 to DGND, no resistors.')],
  ];
  const H = YB + 50 + pieAlto(notas);
  const E = bloque({
    x: EX, y: TOP, w: EW, h: YB - TOP, tono: 'esp', titulo: 'ESP32-S3-ETH-8DI-8RO', sub: '(Waveshare)', izq: VIN,
    der: [...Array.from({ length: 8 }, (_, i) => [`CH${i + 1}`, RED.carga, fila(i)]),
      ['GPIO1', RED.sig, YD], ['G', RED.gnd, YG], ['DI1', RED.sig, YP], ['DGND', RED.gnd, YQ]],
  });
  const al = alimentacionWS(E), r = reles(E, 8), g = patita(E.pin('G'));
  let s = E.fondo + al.fondo + r.fondo + g.fondo + dim(E, 'GPIO1', YD);

  // Puerta: DI1 → NO del switch; COM → DGND. Entrada aislada: sin pull-up ni capacitor.
  const k = interruptor(XS, YP, YQ, { col1: RED.sig, col2: RED.gnd });
  s += cable(`M${E.pin('DI1').x} ${YP}H${XS}`, RED.sig) + cable(`M${XS} ${YQ}H${E.pin('DGND').x}`, RED.gnd) + k.svg + rotulosSwitch(XS, k);

  s += E.frente + al.frente + r.frente + g.frente;
  s += alLado(E.pin('GPIO1'), 'pin 23') + alLado(E.pin('G'), 'pin 19');
  s += rotuloGrupo(YD, t('Conector 2×14', '2×14 header')) + rotuloGrupo(YP, t('Entradas', 'Inputs'));
  s += leyenda(LEY(), { ancho: W, cols: 5, colW: 92, ultima: 60 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Potencia › Placas Waveshare; potencia-s3.yaml. Los 220 V de las cargas no se dibujan.',
      "Power node PINOUT › Waveshare boards; potencia-s3.yaml. The loads' 220 V is not drawn."),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Potencia: placa 8DI-8RO', 'Power node: 8DI-8RO board'),
    alt: t('Esquema de la Potencia en la Waveshare ESP32-S3-ETH-8DI-8RO: fuente de 12 o 24 V a la bornera; lámparas 1 y 2 en CH1 y CH2 y salidas 3-8 en CH3-CH8; dim desde GPIO1 (pin 23) con un 2N2222; switch de la puerta entre DI1 y DGND',
      'Power node schematic on the Waveshare ESP32-S3-ETH-8DI-8RO: 12 or 24 V supply to the terminal block; lamps 1 and 2 on CH1 and CH2 and outputs 3-8 on CH3-CH8; dimming from GPIO1 (pin 23) with a 2N2222; door switch between DI1 and DGND'),
  }, s);
});

guardar('potencia-esquema-s3w6', 'Nodos/Potencia/diagramas/esquema-s3w6', () => {
  const YD = 410, YG = 506, Y3 = 556, YP = 620, XP = ER + 60, XS = 600, YB = YP + 40;
  const notas = [
    [t('Lámparas: CH1 y CH2. Qué hace cada CH y si va en NA o NC se elige en el master.',
      'Lamps: CH1 and CH2. What each CH does and whether it goes on NO or NC is chosen in the master.')],
    notaDim(),
    [t('Puerta: el switch cierra con la puerta cerrada e IO4 lee bajo. Usá el pull-up interno; con un cable largo, sumá el 1 kΩ.',
      'Door: the switch closes with the door shut and IO4 reads low. It uses the internal pull-up; with a long cable, add the 1 kΩ.')],
  ];
  const H = YP + 110 + pieAlto(notas);
  const E = bloque({
    x: EX, y: TOP, w: EW, h: YB - TOP, tono: 'esp', titulo: 'ESP32-S3-Relay-6CH', sub: '(Waveshare)', izq: VIN,
    der: [...Array.from({ length: 6 }, (_, i) => [`CH${i + 1}`, RED.carga, fila(i)]),
      ['IO5', RED.sig, YD], ['GND', RED.gnd, YG], ['3V3', RED.v3, Y3], ['IO4', RED.sig, YP]],
  });
  const al = alimentacionWS(E), r = reles(E, 6), g = patita(E.pin('GND'));
  let s = E.fondo + al.fondo + r.fondo + g.fondo + dim(E, 'IO5', YD);

  // Puerta: IO4 → NO del switch, COM a masa; el 1 kΩ a 3V3 sólo con un cable largo.
  const k = interruptor(XS, YP, YP + 80, { col1: RED.sig, col2: RED.gnd });
  s += cable(`M${E.pin('IO4').x} ${YP}H${XS}`, RED.sig) + k.svg + tierra(XS, YP + 80) + rotulosSwitch(XS, k);
  s += cable(`M${E.pin('3V3').x} ${Y3}H${XP}`, RED.v3) + resistencia(XP, YP, XP, Y3, { col1: RED.sig, col2: RED.v3 });
  s += punto(XP, YP, RED.sig) + texto(XP + 14, (Y3 + YP) / 2 - 4, '1 kΩ') +
    texto(XP + 14, (Y3 + YP) / 2 + 13, t('(si el cable es largo)', '(if the cable is long)'), { clase: 'car' });

  s += E.frente + al.frente + r.frente + g.frente;
  s += rotuloGrupo(YD, t('Conector H1', 'H1 header'));
  s += leyenda([LEY()[0], [RED.v3, '3V3'], ...LEY().slice(1)], { ancho: W, cols: 3, colW: 100, ultima: 60 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Potencia › Placas Waveshare; potencia-s3-6ch.yaml. Los 220 V de las cargas no se dibujan.',
      "Power node PINOUT › Waveshare boards; potencia-s3-6ch.yaml. The loads' 220 V is not drawn."),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Potencia: placa Relay-6CH', 'Power node: Relay-6CH board'),
    alt: t('Esquema de la Potencia en la Waveshare ESP32-S3-Relay-6CH: fuente de 12 o 24 V a la bornera; lámparas 1 y 2 en CH1 y CH2 y salidas 3-6 en CH3-CH6; dim desde IO5 del conector H1 con un 2N2222; switch de la puerta entre IO4 y GND',
      'Power node schematic on the Waveshare ESP32-S3-Relay-6CH: 12 or 24 V supply to the terminal block; lamps 1 and 2 on CH1 and CH2 and outputs 3-6 on CH3-CH6; dimming from IO5 on the H1 header with a 2N2222; door switch between IO4 and GND'),
  }, s);
});
