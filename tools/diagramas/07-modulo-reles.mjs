// Un canal del módulo de relés con VCC y JD-VCC separados. Estilo B (esquema). node tools/diagramas/07-modulo-reles.mjs
import {
  C, RED, t, negrita, resalta, guardar, lienzo, pie, pieAlto, leyenda, texto,
  bloque, cable, pin, rotulo, tierra, terminal, bobina, inversor, PIN,
} from './estilo.mjs';

guardar('07-modulo-reles', 'aprender/img/07-modulo-reles', () => {
  const W = 1000;
  const R1 = 206, R2 = 266, R3 = 326;          // filas de pines
  const TOP = 120, MX = 420;                  // arriba de los bloques; borde izquierdo del módulo
  const notas = [
    [t(`Con el jumper JD-VCC sacado hay dos alimentaciones. Los IN, del lado de VCC (${resalta('3V3', RED.v3)} del ESP32); las bobinas,`,
      `With the JD-VCC jumper removed there are two supplies. The INs are on the VCC side (the ESP32's ${resalta('3V3', RED.v3)}); the coils,`),
    t(`de JD-VCC (${resalta('+5 V', RED.v5)} de la fuente, con su GND). Así el alto de 3,3 V suelta el relé de verdad.`,
      `on JD-VCC (${resalta('+5 V', RED.v5)} from the power supply, with its GND). That way the 3.3 V high really releases the relay.`)],
    [t(`${negrita('Disparo en bajo:')} IN a GND prende el relé. Las bobinas de los 12 relés de la Potencia tiran ~1 A.`,
      `${negrita('Low trigger:')} IN to GND turns the relay on. The coils of the Power node's 12 relays draw ~1 A.`)],
  ];
  const H = 486 + pieAlto(notas);

  const E = bloque({
    x: 104, y: TOP, w: 200, h: 176, tono: 'esp', titulo: 'ESP32-WROOM-32', sub: '(devkit)',
    izq: [['3V3', RED.v3, R1], ['GND', RED.gnd, R2]], der: [['GPIO16', RED.sig, R1]],
  });
  const M = bloque({
    x: MX, y: TOP, w: 300, h: 290, tono: 'modulo',
    titulo: t('Módulo de relés, canal 1', 'Relay module, channel 1'), sub: t('(jumper JD-VCC sacado)', '(JD-VCC jumper removed)'),
    izq: [['IN1', RED.sig, R1], ['VCC', RED.v3, R2], ['GND', RED.gnd, R3]],
    der: [['COM', RED.carga, R1], [t('NA', 'NO'), RED.carga, R2], ['NC', RED.carga, R3]],
    abajo: [['JD-VCC', RED.v5, 530], ['GND', RED.gnd, 620]],
  });
  const MX1 = M.der[0].borde, MY1 = M.abajo[0].borde;
  let s = E.fondo + M.fondo;

  // Adentro del módulo: el relé (bobina + contacto inversor). Dibujo, no cableado de la placa.
  s += `<rect x="506" y="240" width="138" height="110" rx="10" fill="${C.surf}" fill-opacity=".75" stroke="${C.line}" stroke-opacity=".55"/>\n`;
  s += bobina(530, 261) + '\n';
  const k = inversor({ desde: MX1 - PIN.margen - PIN.ancho, yCOM: R1, yNA: R2, yNC: R3, px: 586, py: (R2 + R3) / 2, kx: 628 });
  s += `<path d="M553 310H${k.hoja(310) - 3}" stroke="${C.line}" stroke-width="1.5" stroke-dasharray="4 3"/>\n`;
  s += k.svg;

  // Cables
  s += cable(`M78 ${R1}H${E.izq[0].x}`, RED.v3) + '\n';
  s += cable(`M${E.izq[1].x} ${R2}H80v16`, RED.gnd) + '\n' + tierra(80, R2 + 16) + '\n';
  s += cable(`M${E.der[0].x} ${R1}H${M.izq[0].x}`, RED.sig) + '\n';
  s += cable(`M${MX - 26} ${R2}H${M.izq[1].x}`, RED.v3) + '\n';
  s += cable(`M${MX - 26} ${R3}H${M.izq[2].x}`, RED.gnd) + '\n';
  const [JD, GN] = M.abajo;
  s += cable(`M${JD.x} ${JD.y}V${MY1 + 26}`, RED.v5) + '\n';
  s += cable(`M${GN.x} ${GN.y}V${MY1 + 30}`, RED.gnd) + '\n' + tierra(GN.x, MY1 + 30) + '\n';
  s += cable(M.der.map((p) => `M${p.x} ${p.y}H${MX1 + 32}`).join(''), RED.carga, 1.8) + '\n';
  for (const p of M.der) s += terminal(MX1 + 36, p.y) + '\n';

  s += E.frente + M.frente;

  // Rótulos de red
  s += rotulo(78, R1, '3V3', RED.v3, 40) + '\n';
  s += rotulo(MX - 26, R2, '3V3', RED.v3, 40) + '\n';
  s += rotulo(MX - 26, R3, t('GND del ESP32', 'ESP32 GND'), RED.gnd, t(114, 90)) + '\n';
  s += rotulo(JD.x, MY1 + 37, '+5 V', RED.v5, 44, 'centro') + '\n';

  // Carga
  const CX = MX1 + 48;
  s += texto(CX, R1 + 4.5, `${negrita('COM:')} ${t('común de la carga', 'load common')}`, { clase: 'car' }) + '\n';
  s += texto(CX, R2 + 4.5, `${negrita(t('NA:', 'NO:'))} ${t('cerrado con el relé prendido', 'closed with the relay on')}`, { clase: 'car' }) + '\n';
  s += texto(CX, R3 + 4.5, `${negrita('NC:')} ${t('cerrado con el relé suelto', 'closed with the relay off')}`, { clase: 'car' }) + '\n';

  s += leyenda([[RED.v5, '+5 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')]], { ancho: W });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Potencia; PUESTA-EN-MARCHA §1.0. Los 220 V de la carga no se dibujan.',
      "Power node PINOUT; PUESTA-EN-MARCHA §1.0. The load's 220 V is not drawn."),
  });
  return lienzo({ ancho: W, alto: H, titulo: t('Módulo de relés: VCC y JD-VCC separados (un canal)', 'Relay module: separate VCC and JD-VCC (one channel)') }, s);
});
