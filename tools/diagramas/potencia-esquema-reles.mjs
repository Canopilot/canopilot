// Potencia: los módulos de 4 (CH1-CH4, las lámparas) y de 8 relés (CH5-CH12) y sus GPIO. Estilo B. node tools/diagramas/potencia-esquema-reles.mjs
// Pines: Nodos/Potencia/potencia.yaml (salida1…12) y PINOUT.md.
import {
  RED, t, negrita, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, terminal,
} from './estilo.mjs';
import { alimentacion, alimentacionModulo } from './piezas-esquema.mjs';

guardar('potencia-esquema-reles', 'Nodos/Potencia/diagramas/esquema-reles', () => {
  const W = 840, TOP = 84, P = 32, MX = 420, MW = 240;
  const fila = (y0, i) => y0 + 80 + i * P;          // fila i de un bloque que empieza en y0
  const Y8 = 392;                                    // arriba del módulo de 8 (el de 4 va primero)
  const NA = t('NA', 'NO');
  const g4 = ['GPIO16', 'GPIO17', 'GPIO18', 'GPIO19'];
  const g8 = ['GPIO21', 'GPIO22', 'GPIO23', 'GPIO25', 'GPIO13', 'GPIO33', 'GPIO4', 'GPIO27'];
  const salida = (n) => t(`Salida ${n}`, `Output ${n}`);
  const c4 = [1, 2, 3, 4].map((n) => [t(`Lámpara ${n}`, `Lamp ${n}`), NA]);
  const c8 = [[salida(5), NA], [salida(6), NA], [t('Válvula CO₂', 'CO₂ valve'), NA], [salida(8), 'NC'],
    ...[9, 10, 11, 12].map((n) => [salida(n), NA])];
  const notas = [
    [t('Disparo en bajo, con el jumper JD-VCC sacado: VCC a 3V3 y JD-VCC a +5 V. Así el alto de 3,3 V suelta el relé.',
      'Active low, with the JD-VCC jumper removed: VCC to 3V3 and JD-VCC to +5 V. That way the 3.3 V high releases the relay.')],
    [t('Cada canal hace lo que le elijas en el master; acá, lo de fábrica. Contactos COM–NA, salvo CH8 en COM–NC.',
      'Each channel does whatever you pick in the master; shown here, the factory setup. COM–NO contacts, except CH8 on COM–NC.')],
  ];

  const modulo = (y, n, titulo, ch0) => bloque({            // ch0: canal de Canopilot del IN1, menos 1
    x: MX, y, w: MW, h: fila(y, n - 1) + 62 - y, tono: 'modulo', titulo, sub: t('(jumper JD-VCC sacado)', '(JD-VCC jumper removed)'),
    izq: Array.from({ length: n }, (_, i) => [`IN${i + 1}`, RED.sig, fila(y, i)]),
    der: Array.from({ length: n }, (_, i) => [`CH${ch0 + i + 1}`, RED.carga, fila(y, i)]),
    abajo: [['VCC', RED.v3, 457, 46], ['GND', RED.gnd, 509, 46], ['JD-VCC', RED.v5, 571, 60], ['GND', RED.gnd, 631, 46]],
  });
  const M4 = modulo(TOP, 4, t('Módulo de 4 relés', '4-relay module'), 0);
  const M8 = modulo(Y8, 8, t('Módulo de 8 relés', '8-relay module'), 4);
  const E = bloque({
    x: 160, y: TOP, w: 150, h: fila(Y8, 7) + 32 - TOP, tono: 'esp', titulo: 'ESP32 WROOM-32', sub: '(devkit)',
    izq: [['3V3', RED.v3, fila(TOP, 0)], ['VIN', RED.v5, fila(TOP, 1)], ['GND', RED.gnd, fila(TOP, 2)]],
    der: [...g4.map((g, i) => [g, RED.sig, fila(TOP, i)]), ...g8.map((g, i) => [g, RED.sig, fila(Y8, i)])],
  });
  const al = alimentacion(E), a8 = alimentacionModulo(M8), a4 = alimentacionModulo(M4);
  const yFin = M8.abajo[0].borde + 44;
  const H = yFin + 30 + pieAlto(notas);

  let s = E.fondo + M8.fondo + M4.fondo + al.fondo + a8.fondo + a4.fondo;
  // GPIO → IN, en línea recta
  s += [...g4, ...g8].map((g, i) => {
    const p = E.pin(g), q = (i < 4 ? M4 : M8).izq[i < 4 ? i : i - 4];
    return cable(`M${p.x} ${p.y}H${q.x}`, RED.sig);
  }).join('\n') + '\n';
  // Cargas
  const XT = MX + MW + 32;
  for (const [M, cargas] of [[M4, c4], [M8, c8]]) {
    s += cable(M.der.map((p) => `M${p.x} ${p.y}H${XT - 4}`).join(''), RED.carga, 1.8) + '\n';
    M.der.forEach((p, i) => {
      s += terminal(XT, p.y) + texto(XT + 12, p.y + 4.5, `${negrita(cargas[i][0])} (${cargas[i][1]})`, { clase: 'car' }) + '\n';
    });
  }
  s += E.frente + M8.frente + M4.frente + al.frente + a8.frente + a4.frente;

  s += leyenda([[RED.v5, '+5 V'], [RED.v3, '3V3'], [RED.gnd, 'GND'], [RED.sig, t('Señal', 'Signal')], [RED.carga, t('Carga', 'Load')]],
    { ancho: W, cols: 5, colW: 86, ultima: 66 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Potencia y potencia.yaml. Los 220 V de las cargas no se dibujan.',
      "Potencia PINOUT and potencia.yaml. The loads' 220 V is not drawn."),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Potencia: módulos de relés', 'Potencia: relay modules'),
    alt: t('Esquema de la Potencia: ESP32 con 12 GPIO a los módulos de 4 y 8 relés. El de 4 va arriba, con las lámparas 1 a 4 (CH1 a CH4, GPIO16 a 19); el de 8 va abajo, con CH5 a CH12 (GPIO21, 22, 23, 25, 13, 33, 4 y 27). VCC a 3V3 y JD-VCC a +5 V',
      'Potencia schematic: ESP32 with 12 GPIOs to the 4- and 8-relay modules. The 4-relay module is on top, with lamps 1 to 4 (CH1 to CH4, GPIO16 to 19); the 8-relay module is below, with CH5 to CH12 (GPIO21, 22, 23, 25, 13, 33, 4 and 27). VCC to 3V3 and JD-VCC to +5 V'),
  }, s);
});
