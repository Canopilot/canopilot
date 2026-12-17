// Alimentación de los nodos: fuente central de 5 V con Wagos (hasta 10 m) o 12 V con un buck por nodo (más de 10 m).
// Estilo C (ilustración plana). node tools/diagramas/alimentacion-5v.mjs
import {
  C, t, negrita, guardar, lienzo, pie, texto, panel, nota, fuente, caja, bornera, cablePlano, sombra, sombraCable,
  preset,
} from './estilo.mjs';

// ---- primitivas que estilo.mjs no trae ----
// Wago de palanca visto de arriba: n entradas en fila, los cables entran por abajo (abajo=true) o por arriba.
function wago(x, y, n, abajo) {
  const w = 16 * n + 8, h = 30;
  let s = sombra(`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="5" fill="${C.surf2}" stroke="${C.borde}" stroke-width="1.2"/>`);
  const slot = [];
  for (let i = 0; i < n; i++) {
    const cx = x + 12 + 16 * i;
    s += `<rect x="${cx - 5.5}" y="${abajo ? y + 4 : y + h - 16}" width="11" height="12" rx="2.5" fill="${C.naranja}"/>`;
    s += `<rect x="${cx - 4}" y="${abajo ? y + h - 10 : y + 4}" width="8" height="6" rx="1.5" fill="${C.pizarra}" fill-opacity=".5"/>`;
    slot.push({ x: cx, y: abajo ? y + h - 6 : y + 6 });
  }
  return { svg: s, slot, w, h };
}
// Capacitor electrolítico de pie, con la franja del −.
function capacitor(cx, cy) {
  const w = 16, h = 28, x = cx - w / 2, y = cy - h / 2;
  return `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="3" fill="${C.pizarra}"/>` +
    `<rect x="${x + w - 6}" y="${y + 2}" width="4" height="${h - 4}" rx="1" fill="${C.borde}"/>` +
    `<ellipse cx="${cx}" cy="${y + 2}" rx="${w / 2 - 1}" ry="2" fill="${C.gris}"/>`;
}
// Nodo: caja con bornera 5V/VIN y GND a la izquierda y el capacitor de 1000 µF. { svg, frente, mas, menos }
// «5V/VIN» va pegado: es la serigrafía del pin (según la placa dice 5V o VIN).
const NW = 144;
function nodo(x, y, nombre, paso = 28) {
  const y1 = y + 40, h = 40 + paso + 28;
  let s = caja(x, y, NW, h, 'blanco');
  s += texto(x + 12, y + 22, nombre, { tam: 14, peso: 700 });
  const b = bornera({ x: x + 20, y: y1, n: 2, paso, dir: 'v', celda: [20, 20], trazos: [C.rojo, C.muted] });
  s += b.fondo + texto(x + 36, y1 + 4.5, '5V/VIN', { tam: 13 }) + texto(x + 36, y1 + paso + 4.5, 'GND', { tam: 13 });
  s += capacitor(x + 118, y1 + paso / 2) + texto(x + 118, y + h - 8, '1000 µF', { tam: 13, ancla: 'middle' });
  return { svg: s, frente: b.frente, mas: b.borne[0], menos: b.borne[1] };
}
// Fuente compacta con la bornera vertical a la derecha y el preset adentro, lejos de los bornes.
function fuenteV(x, y, w, h, titulo, yMas, yMenos, ajuste = true) {
  let s = fuente(x, y, { w, h, titulo, compacta: true });
  if (ajuste) s += preset(x + 72, y + h - 34);
  const b = bornera({ x: x + w - 17, y: yMas, n: 2, paso: yMenos - yMas, dir: 'v', trazos: [C.rojo, C.muted] });
  s += texto(x + w - 34, yMas + 4.5, '+', { tam: 14, peso: 700, color: C.rojo, ancla: 'end' });
  s += texto(x + w - 34, yMenos + 4.5, '−', { tam: 14, peso: 700, ancla: 'end' });
  return { svg: s + b.fondo, frente: b.frente, mas: b.borne[0], menos: b.borne[1] };
}

guardar('alimentacion-5v', 'guias/img/alimentacion-5v', () => {
  const W = 900, H = 812;
  const CW = 4;                                 // grosor de los cables
  let s = '';

  // =============================== hasta 10 m: 5 V con Wagos ===============================
  s += panel({ x: 16, y: 58, w: 868, h: 390, clave: t('Hasta 10 m:', 'Up to 10 m:'), titulo: t('5 V a cada nodo', '5 V to each node'),
    sub: t('Fuente central de 5 V y 5 A, en la caja de la Potencia', 'Central 5 V, 5 A supply, in the Power node box') });
  {
    s += `<rect x="30" y="118" width="456" height="296" rx="12" fill="none" stroke="${C.line}" stroke-width="1.4" stroke-dasharray="7 5"/>`;
    s += texto(44, 402, t('Caja de la Potencia', 'Power node box'), { tam: 13, color: C.muted });
    const F = fuenteV(44, 206, 150, 104, '5 V · 5 A', 230, 286);
    s += F.svg;
    s += `<path d="M123 290V318" stroke="${C.muted}" stroke-width="1.2"/>`;
    s += texto(44, 334, t('Ajustada a 5,1-5,2 V', 'Set to 5.1-5.2 V'), { tam: 13, peso: 600 });

    const WM = wago(222, 128, 5, true), WG = wago(222, 362, 5, false);
    const P = nodo(328, 214, t('Potencia', 'Power')), K = nodo(526, 214, t('Clima', 'Climate')), R = nodo(728, 214, t('Riego', 'Irrigation'));
    s += P.svg + K.svg + R.svg;
    // De cada Wago sale un cable por nodo; el más cercano va más abajo (o más arriba) para no cruzarse.
    const yM = [null, 196, 184, 172], yG = [null, 328, 340, 352];
    const destinos = [P, K, R];
    let cables = cablePlano(`M${F.mas.x} ${F.mas.y}H${WM.slot[0].x}V${WM.slot[0].y}`, 'rojo', CW) +
      cablePlano(`M${F.menos.x} ${F.menos.y}H${WG.slot[0].x}V${WG.slot[0].y}`, 'negro', CW);
    destinos.forEach((d, i) => {
      const xb = d.mas.x - 34;                  // bajada, a la izquierda de la caja del nodo
      cables += cablePlano(`M${WM.slot[i + 1].x} ${WM.slot[i + 1].y}V${yM[i + 1]}H${xb}V${d.mas.y}H${d.mas.x}`, 'rojo', CW);
      cables += cablePlano(`M${WG.slot[i + 1].x} ${WG.slot[i + 1].y}V${yG[i + 1]}H${xb}V${d.menos.y}H${d.menos.x}`, 'negro', CW);
    });
    s += sombraCable(cables) + WM.svg + WG.svg + F.frente + P.frente + K.frente + R.frente;
    s += texto(WM.slot[4].x + 18, 148, 'Wago +5 V', { tam: 13, peso: 700, color: C.rojo });
    s += texto(WG.slot[4].x + 18, 382, 'Wago GND', { tam: 13, peso: 700 });
    s += texto(K.mas.x - 26, 206, t('0,5 mm² por polo', '0.5 mm² per pole'), { tam: 13, peso: 600 });
    s += texto(R.mas.x - 26, 206, '1 mm²', { tam: 13, peso: 600 });

    s += nota({ x: 520, y: 362, w: 352, h: 75, tipo: 'peligro', lineas: [
      t('USB y fuente, nunca a la vez.', 'USB and supply, never together.'),
      t('Para grabar por USB, desenchufá del nodo', 'To flash over USB, unplug the supply'),
      t('el cable de la fuente.', 'cable from the node.')] });
  }

  // =============================== más de 10 m: 12 V y buck ===============================
  s += panel({ x: 16, y: 460, w: 868, h: 306, clave: t('Más de 10 m:', 'Over 10 m:'),
    titulo: t('12 V y un buck en cada nodo, también en los cercanos', '12 V and a buck on every node, the near ones too'),
    sub: t('Fuente central de 12 V y 3 A; con 0,5 mm² por polo llega a unos 50 m', 'Central 12 V, 3 A supply; with 0.5 mm² per pole it reaches about 50 m') });
  {
    const Y1 = 576, Y2 = 632;
    const F = fuenteV(44, 536, 150, 124, '12 V · 3 A', Y1, Y2, false);
    // Buck LM2596: placa azul, bobina, preset, IN a la izquierda y OUT a la derecha
    const bx = 380, by = 536, bw = 170, bh = 124;
    s += F.svg;
    s += sombra(`<rect x="${bx}" y="${by}" width="${bw}" height="${bh}" rx="6" fill="${C.azul}"/>`);
    s += `<path d="M${bx + 18} ${Y2 + 18}H${bx + bw - 18}" stroke="${C.noche}" stroke-width="3" stroke-opacity=".55" stroke-linecap="round"/>`;
    s += `<circle cx="${bx + 85}" cy="${Y1}" r="18" fill="${C.ink}"/><circle cx="${bx + 85}" cy="${Y1}" r="8" fill="${C.pizarra}"/>`;
    s += preset(bx + 78, Y2 - 11, C.noche, C.dia);
    s += texto(bx + bw / 2, by + 16, 'LM2596', { tam: 11, peso: 700, color: C.surf, ancla: 'middle' });
    for (const [x, y, txt, a] of [[bx + 34, Y1, 'IN+', 'start'], [bx + 34, Y2, 'IN−', 'start'], [bx + bw - 34, Y1, 'OUT+', 'end'], [bx + bw - 34, Y2, 'OUT−', 'end']])
      s += texto(x, y + 4, txt, { tam: 11, peso: 700, color: C.surf, ancla: a });
    const bIn = bornera({ x: bx + 18, y: Y1, n: 2, paso: Y2 - Y1, dir: 'v', celda: [20, 20], trazos: [C.rojo, C.muted] });
    const bOut = bornera({ x: bx + bw - 18, y: Y1, n: 2, paso: Y2 - Y1, dir: 'v', celda: [20, 20], trazos: [C.rojo, C.muted] });
    s += bIn.fondo + bOut.fondo;
    s += texto(bx + bw / 2, by - 10, t('Buck LM2596', 'LM2596 buck'), { tam: 14, peso: 700, ancla: 'middle' });
    s += texto(bx + bw / 2, by + bh + 22, t('Entrada y salida comparten GND', 'Input and output share GND'), { tam: 13, ancla: 'middle' });

    const N = nodo(728, 536, t('Nodo', 'Node'), Y2 - Y1);
    s += N.svg;
    const xm = 286;                              // corte: el cable es largo
    s += sombraCable(
      cablePlano(`M${F.mas.x} ${Y1}H${xm - 7}M${xm + 7} ${Y1}H${bIn.borne[0].x}`, 'rojo', CW) +
      cablePlano(`M${F.menos.x} ${Y2}H${xm - 7}M${xm + 7} ${Y2}H${bIn.borne[1].x}`, 'negro', CW) +
      cablePlano(`M${bOut.borne[0].x} ${Y1}H${N.mas.x}`, 'rojo', CW) +
      cablePlano(`M${bOut.borne[1].x} ${Y2}H${N.menos.x}`, 'negro', CW));
    for (const y of [Y1, Y2]) s += `<path d="M${xm - 10} ${y + 9}L${xm - 4} ${y - 9}M${xm + 4} ${y + 9}L${xm + 10} ${y - 9}" stroke="${C.muted}" stroke-width="1.6"/>`;
    s += texto(xm, Y1 - 16, t('Hasta ~50 m', 'Up to ~50 m'), { tam: 13, peso: 600, ancla: 'middle' });
    s += F.frente + bIn.frente + bOut.frente + N.frente;

    s += nota({ x: 32, y: 694, w: 836, h: 56, tipo: 'peligro', lineas: [
      t('Ajustá el buck antes de conectar el nodo: de fábrica puede dar hasta 12 V y quema el ESP32.',
        'Adjust the buck before connecting the node: out of the box it can give up to 12 V and burn the ESP32.'),
      t('Con 12 V en la entrada y nada en la salida, medí la salida y girá el preset hasta 5,1-5,2 V.',
        'With 12 V on the input and nothing on the output, measure the output and turn the preset to 5.1-5.2 V.')] });
  }

  s += pie({ ancho: W, alto: H, fuentes: t('HARDWARE §3; Qué comprar › Fuentes; Armar el tablero › Etapa 3.',
    'HARDWARE §3; What to buy › Power supplies; Assembling the control panel › Stage 3.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Alimentación de los nodos: 5 V hasta 10 m, 12 V y buck más lejos', 'Powering the nodes: 5 V up to 10 m, 12 V and a buck beyond'),
    alt: t('Fuente central de 5 V y 5 A en la caja de la Potencia, Wago +5 V y Wago GND, y un cable a cada nodo con 1000 µF; a más de 10 m, fuente de 12 V y un buck LM2596 por nodo',
      'Central 5 V, 5 A supply in the Power node box, a +5 V Wago and a GND Wago, and one cable to each node with 1000 µF; beyond 10 m, a 12 V supply and an LM2596 buck per node'),
  }, s);
});
