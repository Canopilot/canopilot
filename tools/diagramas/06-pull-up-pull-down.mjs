// Pull-up de la puerta de la Potencia (1 kΩ a 3V3, GPIO35) y un pull-down genérico. Estilo B (esquema).
// node tools/diagramas/06-pull-up-pull-down.mjs
import { C, RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto, tierra, rotulo } from './estilo.mjs';
import { resistenciaV } from './piezas-esquema.mjs';

// Contacto abierto vertical entre (x, y0) y (x, y1): dos bornes y la palanca levantada. No está en estilo.mjs.
const contacto = (x, y0, y1) =>
  cable(`M${x} ${y1 - 4}L${x + 20} ${y0 + 4}`, C.muted, 2.6) + '\n' +
  [y0, y1].map((y) => `<circle cx="${x}" cy="${y}" r="4.5" fill="${C.surf}" stroke="${C.muted}" stroke-width="2"/>`).join('');

guardar('06-pull-up-pull-down', 'aprender/img/06-pull-up-pull-down', () => {
  const W = 780, MID = W / 2;
  const YR = 126, YN = 244, YG = 350;          // rótulo 3V3, nodo de la entrada, tierra
  const notas = [[
    t('GPIO35 no tiene pull-up propio: el 1 kΩ de afuera es obligatorio. Con la puerta cerrada pasan 3,3 mA;',
      'GPIO35 has no pull-up of its own: the external 1 kΩ is required. With the door closed, 3.3 mA flows;'),
    t('un cable cortado se lee como puerta abierta. Los pulls internos del ESP32 son de unos 45 kΩ.',
      'a cut wire reads as an open door. The ESP32 internal pulls are about 45 kΩ.'),
  ]];
  const H = 436 + pieAlto(notas);
  let s = `<path d="M${MID} 74V${YG + 66}" stroke="${C.claro}"/>\n`;

  // Una mitad: arriba (3V3 → …) y abajo (… → GND), con la entrada en el medio.
  const mitad = ({ x0, titulo, gpio, pullUp, etR, etC }) => {
    const X = x0 + 80;
    const E = bloque({ x: x0 + 180, y: 176, w: 156, h: 96, tono: 'esp', titulo: 'ESP32', izq: [[gpio, RED.sig, YN]] });
    let m = texto(x0 + 4, 92, titulo, { tam: 15, peso: 700 }) + '\n' + E.fondo;
    const arriba = [YR + 26, YN - 34], abajo = [YN + 22, YG - 22];  // tramo de la resistencia o del contacto
    const [rTramo, cTramo] = pullUp ? [arriba, abajo] : [abajo, arriba];
    m += cable(`M${X} ${YR + 11}V${arriba[0]}`, RED.v3) + '\n';
    m += cable(`M${X} ${arriba[1]}V${abajo[0]}M${X} ${YN}H${E.izq[0].x}`, RED.sig) + '\n';
    m += cable(`M${X} ${abajo[1]}V${YG}`, RED.gnd) + '\n' + tierra(X, YG) + '\n';
    m += resistenciaV(X, rTramo[0], rTramo[1] - rTramo[0]) + '\n';
    m += contacto(X, cTramo[0], cTramo[1]) + '\n';
    m += punto(X, YN, RED.sig, 4) + '\n' + E.frente;
    m += rotulo(X, YR, '3V3', RED.v3, 44, 'centro') + '\n';
    m += texto(X + 18, (rTramo[0] + rTramo[1]) / 2 + 5, etR, { tam: 14, peso: 600 }) + '\n';
    etC.forEach((l, i) => { m += texto(X + 30, (cTramo[0] + cTramo[1]) / 2 + 5 + (i - (etC.length - 1) / 2) * 18, l, { tam: 14, peso: i ? 400 : 600, color: i ? C.muted : C.ink }) + '\n'; });
    // Qué lee la entrada
    const [suelto, cerrado] = pullUp ? [[t('alto', 'high'), RED.v3], [t('bajo', 'low'), RED.gnd]] : [[t('bajo', 'low'), RED.gnd], [t('alto', 'high'), RED.v3]];
    m += texto(x0 + 4, YG + 46, `${t('Contacto abierto', 'Contact open')}: <tspan font-weight="700" fill="${suelto[1]}">${suelto[0]}</tspan> · ${t('cerrado', 'closed')}: <tspan font-weight="700" fill="${cerrado[1]}">${cerrado[0]}</tspan>`, { tam: 14 }) + '\n';
    return m;
  };

  s += mitad({
    x0: 24, titulo: t('Pull-up · la puerta de la Potencia', 'Pull-up · the Power node door'), gpio: 'GPIO35', pullUp: true,
    etR: '1 kΩ', etC: [t('Switch de puerta', 'Door switch'), 'COM-NO'],
  });
  s += mitad({
    x0: MID + 18, titulo: t('Pull-down · genérico', 'Pull-down · generic'), gpio: 'GPIO', pullUp: false,
    etR: 'Pull-down', etC: [t('Contacto', 'Contact')],
  });

  s += leyenda([[RED.v3, '3V3'], [RED.sig, t('Entrada', 'Input')], [RED.gnd, 'GND']], { ancho: W, cols: 3, colW: 84, ultima: 44 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('README de Potencia › La puerta: switch de microondas; hoja del ESP32, tabla 5-3.', 'Power node README › The door: microwave switch; ESP32 datasheet, table 5-3.'),
  });
  return lienzo({ ancho: W, alto: H, titulo: t('Pull-up y pull-down', 'Pull-up and pull-down') }, s);
});
