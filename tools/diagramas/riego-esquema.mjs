// Riego: módulo de relés (bomba y zonas) y los dos flotantes del tanque de solución. Estilo B.
// node tools/diagramas/riego-esquema.mjs. Pines: Nodos/Riego/riego.yaml (substitutions) y PINOUT.md.
import {
  C, RED, t, negrita, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto, rotulo, tierra, terminal,
} from './estilo.mjs';
import { alimentacion, alimentacionModulo, resistencia, capacitor, reed } from './piezas-esquema.mjs';

guardar('riego-esquema', 'Nodos/Riego/diagramas/esquema', () => {
  const W = 840, TOP = 84, MX = 420, MW = 240;
  const fila = (i) => TOP + 80 + i * 32;
  const gp = ['GPIO16', 'GPIO17', 'GPIO18', 'GPIO21', 'GPIO22', 'GPIO23', 'GPIO13'];
  const cargas = [t('Bomba de riego', 'Irrigation pump'), ...[1, 2, 3, 4, 5, 6].map((n) => t(`Zona ${n}`, `Zone ${n}`))];
  const flot = [
    ['GPIO27', 500, t('Flotante BAJO', 'BAJO float switch'), t('(aviso)', '(alert)')],
    ['GPIO32', 610, t('Flotante CORTE', 'CORTE float switch'), t('(traba el riego)', '(interlock)')],
  ];
  const notas = [
    [t('Todo es opcional: cableá sólo lo que uses. Con un módulo de 4 relés entran la bomba y las zonas 1 a 3.',
      'Everything is optional: wire only what you use. A 4-relay module fits the pump and zones 1 to 3.')],
    [t('Flotantes: con agua cierran a GND. Pull-up interno + 10 kΩ a 3V3, 1 kΩ en serie al cable y 100 nF a GND.',
      'Float switches: they close to GND in water. Internal pull-up + 10 kΩ to 3V3, 1 kΩ in series with the cable and 100 nF to GND.')],
  ];
  const H = 702 + pieAlto(notas);

  const E = bloque({
    x: 160, y: TOP, w: 150, h: 652 - TOP, tono: 'esp', titulo: 'ESP32 WROOM-32', sub: '(devkit)',
    izq: [['3V3', RED.v3, fila(0)], ['VIN', RED.v5, fila(1)], ['GND', RED.gnd, fila(2)]],
    der: [...gp.map((g, i) => [g, RED.sig, fila(i)]), ...flot.map(([g, y]) => [g, RED.sig, y])],
  });
  const M = bloque({
    x: MX, y: TOP, w: MW, h: fila(6) + 62 - TOP, tono: 'modulo',
    titulo: t('Módulo de 8 relés', '8-relay module'), sub: t('(CH8 libre, jumper JD-VCC sacado)', '(CH8 free, JD-VCC jumper removed)'),
    izq: gp.map((_, i) => [`IN${i + 1}`, RED.sig, fila(i)]),
    der: gp.map((_, i) => [`CH${i + 1}`, RED.carga, fila(i)]),
    abajo: [['VCC', RED.v3, 457, 46], ['GND', RED.gnd, 509, 46], ['JD-VCC', RED.v5, 571, 60], ['GND', RED.gnd, 631, 46]],
  });
  const al = alimentacion(E), am = alimentacionModulo(M);
  let s = E.fondo + M.fondo + al.fondo + am.fondo, frente = '';

  // GPIO → IN, y las cargas a la derecha.
  s += gp.map((g, i) => cable(`M${E.pin(g).x} ${fila(i)}H${M.izq[i].x}`, RED.sig)).join('');
  const XT = MX + MW + 32;
  s += cable(M.der.map((p) => `M${p.x} ${p.y}H${XT - 4}`).join(''), RED.carga, 1.8);
  M.der.forEach((p, i) => { frente += terminal(XT, p.y) + texto(XT + 12, p.y + 4.5, negrita(cargas[i]), { clase: 'car' }); });

  // Flotantes: 10 kΩ a 3V3, 100 nF a masa, 1 kΩ en serie, el cable y el reed a masa.
  const XN = 350, XC = 400, XF = 580;
  for (const [g, y, nombre, rol] of flot) {
    s += cable(`M${E.pin(g).x} ${y}H420`, RED.sig) + resistencia(420, y, 484, y, { col1: RED.sig });
    s += `<path d="M484 ${y}H${XF}" fill="none" stroke="${RED.sig}" stroke-width="2.2" stroke-dasharray="7 5"/>`;
    s += resistencia(XN, y, XN, y - 56, { col1: RED.sig, col2: RED.v3 });
    s += capacitor(XC, y, y + 56, { col1: RED.sig, col2: RED.gnd }) + tierra(XC, y + 56);
    s += reed(XF, y, y + 64, { col1: RED.sig, col2: RED.gnd }) + tierra(XF, y + 64);
    frente += punto(XN, y, RED.sig) + punto(XC, y, RED.sig) + rotulo(XN, y - 67, '3V3', RED.v3, 40, 'centro');
    frente += texto(XN + 14, y - 24, '10 kΩ') + texto(XC + 20, y + 33, '100 nF') + texto(452, y - 14, '1 kΩ', { ancla: 'middle' });
    frente += texto(532, y - 8, 'Cable', { clase: 'car' });
    frente += texto(XF + 22, y + 28, nombre, { peso: 600 }) + texto(XF + 22, y + 46, rol, { color: C.muted });
  }

  s += E.frente + M.frente + al.frente + am.frente + frente;
  s += leyenda([[RED.v5, '+5 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')], [RED.carga, t('Carga', 'Load')]],
    { ancho: W, cols: 5, colW: 86, ultima: 66 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Riego y riego.yaml. Los 220 V de las cargas no se dibujan.', "Riego PINOUT and riego.yaml. The loads' 220 V is not drawn."),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Riego: relés y flotantes', 'Riego: relays and float switches'),
    alt: t('Esquema del Riego: ESP32 con la bomba y seis zonas en un módulo de 8 relés, y los flotantes BAJO en GPIO27 y CORTE en GPIO32',
      'Riego schematic: ESP32 with the pump and six zones on an 8-relay module, and the BAJO float switch on GPIO27 and CORTE on GPIO32'),
  }, s);
});
