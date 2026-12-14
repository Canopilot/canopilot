// Aire: LED IR con su NPN y el DS18B20 opcional de la rejilla. Estilo B. node tools/diagramas/aire-esquema.mjs
// Pines: Nodos/Aire/aire.yaml (pin_ir, pin_ds) y aire-c3.yaml; valores: PINOUT.md, «LED IR con transistor».
import { C, RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto } from './estilo.mjs';
import { resistencia, npn } from './piezas-esquema.mjs';

const TR = C.muted;
// LED vertical: ánodo arriba (yA), cátodo abajo (yK), y dos flechas a la derecha (emite).
function ledIR(x, yA, yK) {
  const m = (yA + yK) / 2;
  let s = cable(`M${x} ${yA}V${m - 10}`, RED.v5) + cable(`M${x} ${m + 10}V${yK}`, RED.carga);
  s += `<path d="M${x - 11} ${m - 10}H${x + 11}L${x} ${m + 10}Z" fill="${C.surf}" stroke="${TR}" stroke-width="2" stroke-linejoin="round"/>`;
  s += cable(`M${x - 12} ${m + 10}H${x + 12}`, TR, 2.4);
  for (const d of [-9, 3]) {
    const x0 = x + 16, y0 = m + d;
    s += cable(`M${x0} ${y0}l12 -9`, TR, 1.6) + `<path d="M${x0 + 14} ${y0 - 10.5}l-6.5 1l3.5 4.5Z" fill="${TR}"/>`;
  }
  return s + '\n';
}

guardar('aire-esquema', 'Nodos/Aire/diagramas/esquema', () => {
  const W = 820, TOP = 84, EX = 150, EW = 160;
  const YV = 160, YA = 236, YB = 330, YG = 400, Y3 = 470, YD = 530, YG2 = 590;
  const XL = 600, XR1 = 350, XB = 500, XR = 450, SX = 630;
  const notas = [
    [t('Ningún cable va al split: el LED apunta a la ventana de su receptor, a 1-3 cm.',
      "No wire goes to the split unit: the LED points at its receiver window, 1-3 cm away.")],
    [t('El 100 Ω deja unos 36 mA en el LED. El 10 kΩ mantiene apagado el transistor mientras arranca el ESP32.',
      'The 100 Ω lets about 36 mA through the LED. The 10 kΩ keeps the transistor off while the ESP32 boots.')],
    [t('ESP32-C3 SuperMini (aire-c3.yaml): el mismo cableado, con el LED en GPIO4 y el DS18B20 en GPIO5.',
      'ESP32-C3 SuperMini (aire-c3.yaml): the same wiring, with the LED on GPIO4 and the DS18B20 on GPIO5.')],
  ];
  const H = YG2 + 50 + pieAlto(notas);

  const E = bloque({
    x: EX, y: TOP, w: EW, h: YG2 + 30 - TOP, tono: 'esp', titulo: 'ESP32-WROOM-32', sub: t('(devkit, por USB)', '(devkit, on USB)'),
    der: [['VIN', RED.v5, YV], ['GPIO25', RED.sig, YB], ['GND', RED.gnd, YG], ['3V3', RED.v3, Y3], ['GPIO26', RED.sig, YD], ['GND', RED.gnd, YG2]],
  });
  const S = bloque({
    x: SX, y: Y3 - 70, w: 150, h: YG2 + 30 - (Y3 - 70), tono: 'sensor', titulo: 'DS18B20', sub: t('(opcional)', '(optional)'),
    izq: [['VDD', RED.v3, Y3], ['DATA', RED.sig, YD], ['GND', RED.gnd, YG2]],
  });
  let s = E.fondo + S.fondo;

  // LED: VIN → 100 Ω → ánodo; cátodo → colector; GPIO25 → 1 kΩ → base; 10 kΩ de base a emisor; emisor a GND.
  const q = npn(XL - 36, YB), [cx, cy] = q.c, [ex, ey] = q.e;
  s += cable(`M${E.pin('VIN').x} ${YV}H${XL}`, RED.v5) + resistencia(XL, YV, XL, YA, { col1: RED.v5 });
  s += ledIR(XL, YA, cy);
  s += cable(`M${E.pin('GPIO25').x} ${YB}H${XR1}`, RED.sig) + resistencia(XR1, YB, XR1 + 80, YB, { col1: RED.sig }) +
    cable(`M${XR1 + 80} ${YB}H${XL - 36}`, RED.sig);
  s += resistencia(XB, YB, XB, YG, { col1: RED.sig, col2: RED.gnd });
  s += cable(`M${E.pin('GND').x} ${YG}H${ex}V${ey}`, RED.gnd);
  s += q.svg + punto(XB, YB, RED.sig) + punto(XB, YG, RED.gnd);
  s += texto(XL - 16, (YV + YA) / 2 + 5, '100 Ω, ¼ W', { ancla: 'end' });
  s += texto(XL - 20, (YA + cy) / 2 - 2, t('LED IR 940 nm', 'IR LED 940 nm'), { peso: 600, ancla: 'end' });
  s += texto(XL - 20, (YA + cy) / 2 + 16, t('Ánodo arriba', 'Anode on top'), { color: C.muted, ancla: 'end' });
  s += texto(XL + 50, (YA + cy) / 2 - 2, t('Al receptor', "To the split's"), { clase: 'car' });
  s += texto(XL + 50, (YA + cy) / 2 + 16, t('del split', 'receiver'), { clase: 'car' });
  s += texto(XR1 + 40, YB - 14, '1 kΩ', { ancla: 'middle' }) + texto(XB - 12, (YB + YG) / 2 + 5, '10 kΩ', { ancla: 'end' });
  s += texto(XL + 22, YB + 5, t('NPN, p. ej. 2N2222', 'NPN, e.g. 2N2222'));

  // DS18B20: VDD a 3V3, DATA a GPIO26 con 4,7 kΩ a 3V3, GND a GND.
  s += cable(`M${E.pin('3V3').x} ${Y3}H${S.pin('VDD').x}`, RED.v3);
  s += cable(`M${E.pin('GPIO26').x} ${YD}H${S.pin('DATA').x}`, RED.sig);
  s += cable(`M${E.pin('GND', 2).x} ${YG2}H${S.pin('GND').x}`, RED.gnd);
  s += resistencia(XR, Y3, XR, YD, { col1: RED.v3, col2: RED.sig }) + punto(XR, Y3, RED.v3) + punto(XR, YD, RED.sig);
  s += texto(XR - 12, (Y3 + YD) / 2 + 5, t('4,7 kΩ', '4.7 kΩ'), { ancla: 'end' });

  s += E.frente + S.frente;
  s += leyenda([[RED.v5, '+5 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')], [RED.carga, 'LED']],
    { ancho: W, cols: 3, colW: 86, ultima: 60 });
  s += pie({ ancho: W, alto: H, notas, fuentes: t('PINOUT del Aire; aire.yaml; aire-c3.yaml.', 'Air node PINOUT; aire.yaml; aire-c3.yaml.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Aire: LED IR y sensor de salida', 'Air node: IR LED and outlet sensor'),
    alt: t('Esquema del Aire: VIN con 100 Ω al LED IR, el LED al colector de un NPN, GPIO25 con 1 kΩ a la base y 10 kΩ a masa; el DS18B20 opcional en GPIO26 con 4,7 kΩ a 3V3',
      'Air node schematic: VIN through 100 Ω to the IR LED, the LED to the collector of an NPN, GPIO25 through 1 kΩ to the base and 10 kΩ to ground; the optional DS18B20 on GPIO26 with 4.7 kΩ to 3V3'),
  }, s);
});
