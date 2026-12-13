// Potencia: dim por PWM (2N2222) y switch de la puerta. Estilo B. node tools/diagramas/potencia-esquema-dim-puerta.mjs
// Pines: Nodos/Potencia/potencia.yaml (dim_pin, puerta_pin) y PINOUT.md, «Dim por PWM» y «Puerta».
import {
  C, RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto, rotulo, tierra, terminal,
} from './estilo.mjs';
import { alimentacion, resistencia, capacitor, npn, interruptor } from './piezas-esquema.mjs';

guardar('potencia-esquema-dim-puerta', 'Nodos/Potencia/diagramas/esquema-dim-puerta', () => {
  const W = 820, TOP = 84, YD = 164, YP = 330, XT = 596;
  const notas = [
    [t('Dim: transistor saturado = DIM a masa = luces al mínimo. El 10 kΩ lo mantiene cortado mientras arranca el ESP32.',
      'Dim: transistor saturated = DIM to ground = lights at minimum. The 10 kΩ keeps it off while the ESP32 boots.')],
    [t('Puerta: el switch cierra con la puerta cerrada y GPIO35 lee bajo. GPIO35 no tiene pull-up interno: sin el 1 kΩ, flota.',
      'Door: the switch closes with the door shut and GPIO35 reads low. GPIO35 has no internal pull-up: without the 1 kΩ it floats.')],
  ];
  const H = 446 + pieAlto(notas);

  const E = bloque({
    x: 160, y: TOP, w: 150, h: YP + 42 - TOP, tono: 'esp', titulo: 'ESP32 WROOM-32', sub: '(devkit)',
    izq: [['3V3', RED.v3, 164], ['VIN', RED.v5, 196], ['GND', RED.gnd, 228]],
    der: [['GPIO32', RED.sig, YD], ['GPIO35', RED.sig, YP]],
  });
  const al = alimentacion(E);
  let s = E.fondo + al.fondo;

  // Dim: GPIO32 → 1 kΩ → base; 10 kΩ de base a emisor; colector a DIM+, emisor a DIM− y masa.
  const XB = 424, YE = 230, q = npn(440, YD), [cx, cy] = q.c, [ex, ey] = q.e;
  s += cable(`M${E.pin('GPIO32').x} ${YD}H330`, RED.sig) + resistencia(330, YD, 394, YD, { col1: RED.sig }) + cable(`M394 ${YD}H440`, RED.sig);
  s += resistencia(XB, YD, XB, YE, { col1: RED.sig, col2: RED.gnd });
  s += cable(`M${XB} ${YE}H${XT - 4}M${ex} ${ey}V${YE + 16}`, RED.gnd) + tierra(ex, YE + 16);
  s += cable(`M${cx} ${cy}V118H${XT - 4}`, RED.aux);
  s += q.svg + punto(XB, YD, RED.sig) + punto(ex, YE, RED.gnd) + terminal(XT, 118) + terminal(XT, YE);
  s += texto(362, YD - 14, '1 kΩ', { ancla: 'middle' }) + texto(XB - 12, (YD + YE) / 2 + 5, '10 kΩ', { ancla: 'end' });
  s += texto(ex + 22, YD + 5, '2N2222');
  s += texto(XT + 12, 118 + 4.5, t('DIM+ de los drivers MOSO', 'DIM+ of the MOSO drivers'), { clase: 'car' });
  s += texto(XT + 12, YE + 4.5, t('DIM− de los drivers MOSO', 'DIM− of the MOSO drivers'), { clase: 'car' });

  // Puerta: GPIO35 con 1 kΩ a 3V3, 100 nF a masa (opcional) y el switch NO a masa.
  const XP = 370, XC = 490, XS = 640;
  s += cable(`M${E.pin('GPIO35').x} ${YP}H${XS}`, RED.sig);
  s += resistencia(XP, YP, XP, 276, { col1: RED.sig, col2: RED.v3 }) + rotulo(XP, 265, '3V3', RED.v3, 40, 'centro');
  s += capacitor(XC, YP, YP + 64, { col1: RED.sig, col2: RED.gnd }) + tierra(XC, YP + 64);
  const k = interruptor(XS, YP, YP + 80, { col1: RED.sig, col2: RED.gnd });
  s += k.svg + tierra(XS, YP + 80) + punto(XP, YP, RED.sig) + punto(XC, YP, RED.sig);
  s += texto(XP + 14, YP - 30, '1 kΩ') + texto(XP + 14, YP - 13, t('Obligatorio', 'Required'), { color: C.danger });
  s += texto(XC + 20, YP + 30, '100 nF') + texto(XC + 20, YP + 47, t('(opcional)', '(optional)'), { clase: 'car' });
  s += texto(XS - 12, k.a + 4.5, 'NO', { ancla: 'end', color: C.muted }) +
    texto(XS - 12, k.b + 4.5, 'COM', { ancla: 'end', color: C.muted });
  s += texto(XS + 24, k.a + 13, t('Switch de', 'Microwave'), { peso: 600 }) + texto(XS + 24, k.a + 30, t('microondas', 'switch'), { peso: 600 });

  s += E.frente + al.frente;
  s += leyenda([[RED.v5, '+5 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')], [RED.aux, 'DIM+']],
    { ancho: W, cols: 5, colW: 86, ultima: 60 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Potencia, «Dim por PWM» y «Puerta».', 'Potencia PINOUT, "Dimming by PWM" and "Door".'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Potencia: dim y puerta', 'Potencia: dimming and door'),
    alt: t('Esquema del dim y la puerta: GPIO32 a un 2N2222 que lleva DIM a masa; GPIO35 con 1 kΩ a 3V3 y el switch de microondas a GND',
      'Dimming and door schematic: GPIO32 drives a 2N2222 that pulls DIM to ground; GPIO35 with 1 kΩ to 3V3 and the microwave switch to GND'),
  }, s);
});
