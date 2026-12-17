// El tablero de la Potencia de frente, con las piezas en su lugar, para las tres placas (devkit con módulos de
// relés, 8DI-8RO y Relay-6CH). Vista de conjunto: dónde va cada pieza y por dónde entra cada cable, con un toma en
// una de las cargas y el detalle de qué cable va a cada borne del toma. Por etapas (Armar el tablero §3): lo nuevo
// de cada etapa en color, lo de antes apagado y lo que viene, sin dibujar. Estilo C, con las piezas de estilo.mjs
// (caja, led, ranuras, bornera, devkit, moduloReles, cablePlano, panel, nota, leyenda); el Wago y el capacitor son los
// de alimentacion-5v.mjs y el prensacables, el de curva-cable.mjs.
// Forma de las Waveshare (wiki de Waveshare, fotos con medidas): caja para riel DIN; arriba la bornera de 7 a 36 V,
// las entradas, el USB y la red; abajo los bornes de los relés, con CH1 a la derecha.
// El toma: IRAM 2071 de 10 A, dos ranuras planas en V invertida, a 30° de la vertical, y la de tierra abajo; en la
// Argentina se pone con la tierra abajo y, así visto de frente, la fase va en la ranura de la derecha (Wikipedia, «AC
// power plugs and sockets» › Argentina IRAM 2073 and 2071, que cita a plugsocketmuseum.nl).
// Colores de los cables: los de IEC 60445, que sigue la Argentina (Wikipedia, «Electrical code» › Color codes).
// node tools/diagramas/tablero-armado.mjs
import {
  C, RED, t, guardar, lienzo, pie, pieAlto, texto, leyenda, panel, nota, caja, bornera, devkit, moduloReles, led,
  ranuras, cablePlano, sombra, sombraCable, oscurecer, llamada, rotulo as pildora, tierra as simboloTierra,
} from './estilo.mjs';

const escala = (x, y, k, svg) => `<g transform="translate(${x} ${y}) scale(${k})">${svg}</g>`;
const apagado = (s) => `<g opacity=".3">${s}</g>`;

// ===================================================================================== caja, en sus coordenadas
const BW = 640, BH = 580, FIN = BH - 12;
const S1 = 226, S2 = 252, SC = (S1 + S2) / 2;      // la separación: baja tensión arriba, 220 V abajo
const FY = 202, FH = 136;                          // fuentes: la salida arriba, la entrada de 220 V abajo
const RIEL = 448, AP = 32, ARR = RIEL - AP + 7, ABA = RIEL + AP - 7;   // riel DIN y bornes de sus aparatos
// Cables de 220 V, por altura: la fase de las fuentes (YL), los rótulos del riel (YR), el tramo de cada fusible a su
// COM (PEINE), la fase de las fuentes abajo del riel (YT), el bus de los fusibles (BUS) y
// las borneras de las cargas (BORN, con PB entre bornes).
const YL = 378, YR = 399, PEINE = ARR - 14, YT = ABA + 10, BUS = ABA + 32, BORN = 544, PB = 26;
const PEINE_T = ARR - 37;   // el peine de la fase del diferencial a las térmicas; debajo, las colas del neutro
const PF = { x: 36, y: 40, w: 140, h: 76 };        // placa perforada; arriba, lugar para su cola de 3V3
const WG = { x5: 116, xg: 160, y: 132, paso: 14 }; // Wagos +5 V y GND
// Prensacables de la pared izquierda (y). Con el devkit, la puerta y el dim cambian de lugar: la puerta entra a los bornes
// de arriba de la placa perforada, para que su pista salga por arriba de la del dim y los cables al devkit no se crucen.
const GLI = { red: 16, dim: 82, puerta: 123, nodos: [146, 166] };
const GS = 0.62, GD = 22 * GS;                     // escala del prensacables y cuánto sobresale
const EXT = 30;                                    // cable afuera de la caja
const PLACA = { x: 250, h: 170 };                  // Waveshare
const MOD = { x8: 124, x4: 434, y: 190, k: 0.45 }; // módulos de relés del devkit, parados (los IN arriba)
const DK = { x: 236, y: 40, k: 0.5 };              // devkit
const PROT = { dif: 36, tR: 92, tF: 148 };        // diferencial y térmicas bipolares (polos: N a la izquierda, L); tR: a los fusibles; tF: a las fuentes
const U = 2.2;                                     // px por mm del toma, en la caja
const ALTO_TOMA = 26 * U + 4;
const ABAJO = BH + GD + EXT;                       // donde terminan los cables de abajo, afuera

// ===================================================================================== piezas
// Prensacables de curva-cable.mjs: la tuerca contra la caja y la cúpula afuera. (x, y): por donde sale el cable.
// Los filtros de sombra cortan lo que queda a la izquierda de x = 0: lo de afuera a la izquierda va sin sombra.
function prensacables(x, y, dir) {
  const v = dir === 'abajo';
  const r = (cx, cy, w, h, f, rx = 2) => (v ? `<rect x="${cx - w / 2}" y="${cy}" width="${w}" height="${h}" rx="${rx}" fill="${f}"/>`
    : `<rect x="${cx}" y="${cy - w / 2}" width="${h}" height="${w}" rx="${rx}" fill="${f}"/>`);
  const s = v ? r(0, -22, 34, 10, C.gris) + r(0, -12, 26, 12, C.muted, 5) + `<path d="M-13 -7h26" stroke="${C.surf}" stroke-opacity=".3"/>`
    : r(12, 0, 34, 10, C.gris) + r(0, 0, 26, 12, C.muted, 5) + `<path d="M7 -13v26" stroke="${C.surf}" stroke-opacity=".3"/>`;
  return `<g transform="translate(${x} ${y}) scale(${GS})">${s}</g>`;   // sin sombra: el filtro corta x < 0
}

// Wago de alimentacion-5v.mjs, parado: las entradas a la izquierda y las palancas a la derecha. { svg, slot }.
function wago(x, y, n) {
  const p = WG.paso, w = 30, h = p * n + 8;
  let s = sombra(`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="5" fill="${C.surf2}" stroke="${C.borde}" stroke-width="1.2"/>`);
  const slot = [];
  for (let i = 0; i < n; i++) {
    const cy = y + 11 + p * i;
    s += `<rect x="${x + w - 16}" y="${cy - 5.5}" width="12" height="11" rx="2.5" fill="${C.naranja}"/>`;
    s += `<rect x="${x + 4}" y="${cy - 4}" width="6" height="8" rx="1.5" fill="${C.pizarra}" fill-opacity=".5"/>`;
    slot.push({ x: x + 7, y: cy });
  }
  return { svg: s, slot };
}

// Capacitor electrolítico de pie de alimentacion-5v.mjs, con la franja del −.
function capacitor(cx, cy) {
  const w = 16, h = 28, x = cx - w / 2, y = cy - h / 2;
  return `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="3" fill="${C.pizarra}"/>` +
    `<rect x="${x + w - 6}" y="${y + 2}" width="4" height="${h - 4}" rx="1" fill="${C.borde}"/>` +
    `<ellipse cx="${cx}" cy="${y + 2}" rx="${w / 2 - 1}" ry="2" fill="${C.gris}"/>`;
}

// Fuente cerrada a caballo de las zonas: la caja, el LED y la rejilla de fuente(), con la bornera de salida arriba y
// la de 220 V abajo. { svg, sal: [+, −], ent }.
function fuenteCaja(x, titulo, rotular) {
  const w = 86;
  let s = caja(x, FY, w, FH);
  if (rotular) s += texto(x + w / 2, FY + 60, titulo, { ancla: 'middle', peso: 700, tam: 14 });
  s += led(x + 16, FY + 84) + ranuras(x + 30, FY + 78, 2, 3, 10, 4, 8);
  const sal = bornera({ x: x + 26, y: FY + 14, n: 2, paso: 34, celda: [20, 18] });
  const ent = bornera({ x: x + 26, y: FY + FH - 14, n: 2, paso: 34, celda: [20, 18] });
  return { svg: s + sal.svg + ent.svg, sal: sal.borne, ent: ent.borne };
}

// Placa Waveshare en su caja para riel, de frente: arriba las borneras de RS485 y de 7 a 36 V, la de las entradas
// (8DI-8RO), el USB, la red (8DI-8RO) y la antena; abajo, tres bornes por relé, de CHn (izquierda) a CH1 (derecha).
// Las posiciones de arriba, como fracción del ancho de la caja, salen de las fotos de la wiki de Waveshare vistas con los
// relés abajo (8DI-8RO: details-size-1.jpg y details-inter.jpg; Relay-6CH: introduction-02.jpg girada 180°) y del
// esquemático de la Relay-6CH (H1 es su fila de 20 pines). Los bornes de 7 a 36 V van «−» a la izquierda y «+» a la derecha.
// En el conector (8DI-8RO: 2×14, fila de arriba los pines impares; Relay-6CH: H1) se dibujan los pines con el orden de la
// wiki; dim y puerta, a sus pines.
// { svg, ch(k): {x, y, d} (el medio del canal k y la distancia a sus bornes de los costados), pwr: [−, +], di: [DI8…DI1,
// DGND, COM], rj45, hdr: {dim, gnd, puerta, gndPuerta}, arriba(f) }.
const FRAC = {
  s3w: { rs: 0.135, rsP: 0.03, pw: 0.242, pwP: 0.03, dis: 0.317, disP: 0.0314, usb: 0.662, ant: 0.857 },
  s3w6: { rs: 0.164, rsP: 0.041, pw: 0.297, pwP: 0.037, usb: 0.478, ant: 0.78 },
};
function placaWS(x, y, w, h, n, nombre, { di = false, red = false, rotular = true } = {}) {
  const verde = C.verde, verdeOsc = oscurecer(C.verde, 0.3), F = di ? FRAC.s3w : FRAC.s3w6;
  let s = `<rect x="${x - 10}" y="${y + 30}" width="${w + 20}" height="${h - 60}" rx="5" fill="${C.ink}"/>`;   // orejas
  for (const ox of [x - 5, x + w + 5]) s += `<circle cx="${ox}" cy="${y + 42}" r="2.6" fill="${C.muted}"/><circle cx="${ox}" cy="${y + h - 42}" r="2.6" fill="${C.muted}"/>`;
  s += `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="7" fill="${C.pizarra}"/>`;
  s += `<rect x="${x + 12}" y="${y + 30}" width="${w - 24}" height="${h - 74}" rx="4" fill="${oscurecer(C.pizarra, 0.25)}"/>`;
  if (rotular) s += `<text x="${x + w / 2}" y="${y + h / 2 - 4}" text-anchor="middle" font-size="13" font-weight="700" fill="${C.surf}">${nombre}</text>`;
  // k bornes con el primero en la fracción f0 del ancho y paso px entre ellos
  const tira = (f0, k, yy, paso) => {
    const xc = x + f0 * w;
    let r = `<rect x="${xc - 6}" y="${yy - 8}" width="${(k - 1) * paso + 12}" height="16" rx="2" fill="${verde}"/>`;
    const b = [];
    for (let i = 0; i < k; i++) { r += `<circle cx="${xc + i * paso}" cy="${yy}" r="3" fill="${verdeOsc}"/>`; b.push({ x: xc + i * paso, y: yy - 8 }); }
    return { svg: r, b };
  };
  s += tira(F.rs, 3, y + 12, F.rsP * w).svg;
  const pw = tira(F.pw, 2, y + 12, F.pwP * w);
  s += pw.svg;
  let dis = null;
  if (di) { dis = tira(F.dis, 10, y + 12, F.disP * w); s += dis.svg; }
  const ux = x + F.usb * w;
  s += `<rect x="${ux}" y="${y + 4}" width="16" height="8" rx="2.5" fill="${C.borde}"/><rect x="${ux + 3}" y="${y + 6.5}" width="10" height="3" rx="1.5" fill="${C.ink}"/>`;
  let rj45 = null;
  if (red) {
    const rx = x + 0.74 * w;
    s += `<rect x="${rx}" y="${y - 4}" width="26" height="22" rx="2" fill="url(#metal)" stroke="${C.gris}"/><rect x="${rx + 6}" y="${y + 6}" width="14" height="9" rx="1" fill="${C.ink}"/>`;
    rj45 = { x: rx + 13, y: y - 4 };
  }
  const ax = x + F.ant * w;
  s += `<rect x="${ax - 4}" y="${y - 12}" width="8" height="16" rx="2" fill="${C.warn}"/><rect x="${ax - 2.5}" y="${y - 24}" width="5" height="13" rx="2" fill="${C.ink}"/>`;
  // el conector, adentro, debajo de las borneras. 8DI-8RO: 2×14, columna c = 1…14 con los pines 2c−1 (arriba) y 2c (abajo),
  // el pin 1 a la derecha, de 0,715 a 0,4885 del ancho. Relay-6CH: H1, 20 pines con el 1 (5V) a la derecha, de 0,752 a 0,384.
  const hy = y + 38;
  const pin = (f) => ({ x: x + f * w, y: hy });
  let hdr;
  if (di) {
    const px = (c) => 0.715 - (c - 0.5) * 0.01679;
    s += `<rect x="${x + 0.4885 * w - 3}" y="${hy - 4}" width="${0.2265 * w + 6}" height="14" rx="2" fill="${C.ink}"/>`;
    for (let c = 1; c <= 14; c++) for (const r of [0, 6]) s += `<rect x="${x + px(c) * w - 1.5}" y="${hy + r - 1.5}" width="3" height="3" fill="${C.gris}"/>`;
    if (rotular) s += `<text x="${x + 0.715 * w + 8}" y="${hy + 7}" font-size="9.5" font-weight="600" fill="${C.surf}">2×14</text>`;
    hdr = { dim: pin(px(12)), gnd: pin(px(10)), xv: x + 0.634 * w };   // pin 23 (GPIO1) y pin 19 (GND); xv: entre la última bornera y el USB
  } else {
    const px = (p) => 0.752 - (p - 0.5) * 0.0184;
    s += `<rect x="${x + 0.384 * w - 3}" y="${hy - 4}" width="${0.368 * w + 6}" height="8" rx="2" fill="${C.ink}"/>`;
    for (let p = 1; p <= 20; p++) s += `<rect x="${x + px(p) * w - 1.5}" y="${hy - 1.5}" width="3" height="3" fill="${C.gris}"/>`;
    if (rotular) s += `<text x="${x + 0.752 * w + 8}" y="${hy + 3.5}" font-size="9.5" font-weight="600" fill="${C.surf}">H1</text>`;
    hdr = { dim: pin(px(14)), gnd: pin(px(13)), puerta: pin(px(15)), gndPuerta: pin(px(18)), xv: x + 0.6 * w };   // GPIO5, GND, GPIO4, GND; xv: entre el USB y la antena
  }
  const yb = y + h - 12, pc = (w - 24) / n;
  s += `<rect x="${x + 12}" y="${yb - 9}" width="${w - 24}" height="18" rx="2" fill="${verde}"/>`;
  const ch = {};
  for (let i = 0; i < n; i++) {
    const k = n - i, cx = x + 12 + i * pc + pc / 2;
    for (const d of [-pc / 3.3, 0, pc / 3.3]) s += `<circle cx="${cx + d}" cy="${yb}" r="3.2" fill="${verdeOsc}"/>`;
    if (i) s += `<path d="M${x + 12 + i * pc} ${yb - 9}v18" stroke="${verdeOsc}" stroke-width="1"/>`;
    if (rotular) s += `<text x="${cx}" y="${yb - 16}" text-anchor="middle" font-size="10.5" font-weight="600" fill="${C.surf}">CH${k}</text>`;
    ch[k] = { x: cx, y: yb, d: pc / 3.3 };
  }
  return { svg: sombra(s), ch: (k) => ch[k], pwr: pw.b, di: dis?.b, rj45, hdr, arriba: (f) => ({ x: x + f * w, y }) };
}

// Placa perforada, con el circuito de PINOUT de Potencia › Dim por PWM y Puerta: la bornera de baja tensión soldada en el
// borde izquierdo, una pista por borne (con su nombre encima) y, en las pistas, el 2N2222 y sus resistencias.
//   dim: DIM+ al colector; DIM− al emisor, que es el GND; la base, por 1 kΩ al GPIO del dim, y 10 kΩ de base a emisor.
//   puerta (sólo con el devkit): el borne al GPIO35, con 1 kΩ de pull-up a 3V3; la otra punta del switch, al borne GND.
// Con la Waveshare va sólo el dim: la puerta entra directo a la placa (8DI-8RO: DI1, sin resistencia; Relay-6CH: pull-up
// interno) y el GND del emisor sale con un cable al GND de la placa. Con el devkit, el GND y el 3V3 van en colas.
// El 2N2222 de frente, con la cara plana a la izquierda: de arriba abajo E, B, C (las patas varían según el fabricante).
// Resistencias con sus bandas: 1 kΩ marrón, negro, rojo; 10 kΩ marrón, negro, naranja.
// armada = false: la placa sola, como se fija en la etapa 1.
// { svg, borne(nombre), sale: { dim, puerta?, gnd? } }: sale, de dónde parte cada cable, en el borde derecho.
let perforadas = 0;   // un id por patrón de agujeros
const PF_FILA = { puerta: 20, GND: 34, 'DIM−': 48, 'DIM+': 62 };   // y de cada borne, desde el borde de arriba (paso 14)
const PF_BASE = 55, PF_UNION = 66, PF_R2 = 98, PF_R3 = 120, PF_TIERRA = 128;   // la base del 2N2222 y las columnas
function perforada({ rotular = true, armada = true, puerta = false } = {}) {
  const { x, y, w, h } = PF, X = (lx) => x + lx, Y = (ly) => y + ly;
  const filas = puerta ? ['puerta', 'GND', 'DIM−', 'DIM+'] : ['DIM−', 'DIM+'], F = (n) => Y(PF_FILA[n]);
  let p = `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="4" fill="${C.dia}" stroke="${C.naranja}" stroke-opacity=".6"/>`;
  const id = `agujeros-${++perforadas}`;
  p += `<pattern id="${id}" x="${x + 5}" y="${y + 5}" width="10" height="10" patternUnits="userSpaceOnUse"><circle cx="5" cy="5" r="1.5" fill="${C.borde}"/></pattern>`;
  p += `<rect x="${x + (armada ? 56 : 6)}" y="${y + 4}" width="${w - (armada ? 60 : 12)}" height="${h - 8}" fill="url(#${id})"/>`;
  const b = bornera({ x: X(12), y: F(filas[0]), n: filas.length, paso: 14, dir: 'v', celda: [13, 11] });
  const borne = (n) => b.borne[filas.indexOf(n)];
  const sale = { dim: { x: X(w), y: Y(PF_BASE) } };
  if (puerta) sale.puerta = { x: X(w), y: F('puerta') };
  else sale.gnd = { x: X(w), y: F('GND') };
  if (!armada) return { svg: sombra(p), borne, sale };

  // pistas: de cada borne a su pieza; DIM− y GND, unidos
  const x0 = X(18.5), xT = X(77);   // la salida de los bornes; las patas del 2N2222
  let d = `M${x0} ${F('DIM+')}H${xT}M${x0} ${F('DIM−')}H${xT}M${X(PF_UNION)} ${F('DIM−')}V${F('GND')}`;
  d += puerta ? `M${x0} ${F('GND')}H${X(PF_TIERRA)}V${F('GND') + 2}M${x0} ${F('puerta')}H${X(w)}M${X(PF_R3)} ${F('puerta')}V${y - 2}`
    : `M${X(PF_UNION)} ${F('GND')}H${X(w)}`;
  d += `M${xT} ${Y(PF_BASE)}H${X(w)}M${X(PF_R2)} ${F('GND')}V${Y(PF_BASE)}`;
  let pistas = `<path d="${d}" fill="none" stroke="${C.muted}" stroke-width="1.6" stroke-linecap="round"/>`;
  const nodos = [[PF_UNION, F('DIM−')], [PF_UNION, F('GND')], [PF_R2, F('GND')], [PF_R2, Y(PF_BASE)]];
  pistas += nodos.map(([lx, yy]) => `<circle cx="${X(lx)}" cy="${yy}" r="2.2" fill="${C.muted}"/>`).join('');
  // el 2N2222: las patas (E, B, C) y el cuerpo encima
  let piezas = [F('DIM−'), Y(PF_BASE), F('DIM+')].map((yy) => `<circle cx="${xT}" cy="${yy}" r="2" fill="${C.muted}"/>`).join('');
  piezas += `<path d="M${X(80)} ${Y(42)}A13 13 0 0 1 ${X(80)} ${Y(68)}Z" fill="${C.ink}"/>`;
  // resistencias, acostadas sobre su pista (dir 'h') o paradas ('v'), centradas en (cx, cy)
  const res = (cx, cy, dir, bandas) => {
    const [bw, bh] = dir === 'h' ? [18, 9] : [9, 13];
    return `<rect x="${cx - bw / 2}" y="${cy - bh / 2}" width="${bw}" height="${bh}" rx="3.5" fill="${C.surf2}" stroke="${C.borde}"/>` +
      bandas.map((col, k) => (dir === 'h' ? `<rect x="${cx - 5.5 + k * 4}" y="${cy - bh / 2}" width="2.2" height="${bh}" fill="${col}"/>`
        : `<rect x="${cx - bw / 2}" y="${cy - 4.5 + k * 3.6}" width="${bw}" height="2" fill="${col}"/>`)).join('');
  };
  const R1K = [C.warn, C.ink, C.rojo], R10K = [C.warn, C.ink, C.naranja];
  piezas += res(X(113), Y(PF_BASE), 'h', R1K) + res(X(PF_R2), (F('GND') + Y(PF_BASE)) / 2, 'v', R10K);
  if (puerta) piezas += res(X(PF_R3), Y(10), 'v', R1K);
  let s = sombra(p) + pistas + sombra(piezas) + b.svg;
  if (puerta) {
    s += simboloTierra(X(PF_TIERRA), F('GND') + 2, RED.gnd);
    s += pildora(X(PF_R3), y - 13, '3V3', RED.v3, 37, 'centro');
  }
  if (rotular) {
    filas.forEach((n) => { s += texto(X(20), F(n) - 3, n === 'puerta' ? t('puerta', 'door') : n, { tam: 9, peso: 600 }); });
    // las patas del 2N2222 y el valor de cada resistencia
    ['E', 'B', 'C'].forEach((l, i) => { s += `<text x="${X(84)}" y="${[F('DIM−'), Y(PF_BASE), F('DIM+')][i] + 2}" text-anchor="middle" font-size="5.6" font-weight="700" fill="${C.surf}">${l}</text>`; });
    const val = (vx, vy, txt, ancla = 'middle') => `<text x="${vx}" y="${vy}" text-anchor="${ancla}" font-size="7.5" font-weight="700" fill="${C.ink}">${txt}</text>`;
    s += val(X(113), Y(PF_BASE) + 13, '1k') + val(X(PF_R2) + 7, (F('GND') + Y(PF_BASE)) / 2 + 3, '10k', 'start');
    if (puerta) s += val(X(PF_R3) - 7, Y(13), '1k', 'end');
  }
  return { svg: s, borne, sale };
}

// ---- riel DIN y lo que va en él (de frente, centrado en el riel)
function riel(x0, x1, yc = RIEL) {
  let s = `<rect x="${x0}" y="${yc - 10}" width="${x1 - x0}" height="20" rx="2" fill="url(#metal)" stroke="${C.borde}"/>`;
  for (let x = x0 + 12; x < x1 - 20; x += 26) s += `<rect x="${x}" y="${yc - 3}" width="16" height="6" rx="3" fill="${C.borde}"/>`;
  return s + [x0, x1].map((x) => `<rect x="${x - 4}" y="${yc - 14}" width="8" height="28" rx="2" fill="${C.muted}"/>`).join('');
}
const bornesRiel = (xs) => xs.map((x) => `<rect x="${x - 6}" y="${ARR - 4}" width="12" height="9" rx="2" fill="${C.ink}" fill-opacity=".55"/><rect x="${x - 6}" y="${ABA - 5}" width="12" height="9" rx="2" fill="${C.ink}" fill-opacity=".55"/>`).join('');
const palanca = (x) => `<rect x="${x}" y="${RIEL - 12}" width="14" height="24" rx="2" fill="${C.ink}"/><rect x="${x + 1.5}" y="${RIEL - 10.5}" width="11" height="10" rx="1.5" fill="${C.surf2}"/>`;
function diferencial(x, rotular) {
  let s = `<rect x="${x}" y="${RIEL - AP}" width="52" height="${2 * AP}" rx="4" fill="${C.surf}" stroke="${C.borde}"/>` + palanca(x + 8);
  s += `<rect x="${x + 31}" y="${RIEL - 7}" width="13" height="13" rx="3" fill="${C.naranja}"/>` + bornesRiel([x + 14, x + 38]);
  if (rotular) s += `<text x="${x + 26}" y="${RIEL + 23}" text-anchor="middle" font-size="9.5" font-weight="700" fill="${C.ink}">30 mA</text>`;
  return s;
}
// Térmica bipolar (AEA 90364-7-770 §770.16.5): dos módulos, un polo para el N (izquierda) y otro para la L, con la palanca doble.
const termica = (x) => `<rect x="${x}" y="${RIEL - AP}" width="52" height="${2 * AP}" rx="4" fill="${C.surf}" stroke="${C.borde}"/>` +
  `<rect x="${x + 8}" y="${RIEL - 12}" width="36" height="24" rx="2" fill="${C.ink}"/><rect x="${x + 9.5}" y="${RIEL - 10.5}" width="33" height="10" rx="1.5" fill="${C.surf2}"/>` + bornesRiel([x + 14, x + 38]);
function fusible(xc) {
  const x = xc - 13;
  let s = `<rect x="${x}" y="${RIEL - AP}" width="26" height="${2 * AP}" rx="4" fill="${C.surf2}" stroke="${C.borde}"/>`;
  s += `<rect x="${x + 5}" y="${RIEL - 18}" width="16" height="36" rx="4" fill="${C.pizarra}"/><rect x="${x + 8}" y="${RIEL - 13}" width="10" height="26" rx="3" fill="${C.surf}"/>`;
  s += `<rect x="${x + 8}" y="${RIEL - 13}" width="10" height="4" fill="url(#metal)"/><rect x="${x + 8}" y="${RIEL + 9}" width="10" height="4" fill="url(#metal)"/>`;
  return s + bornesRiel([xc]);
}

// Toma de 10 A con tierra (IRAM 2071) de frente, con la tierra abajo: las dos ranuras planas a 30° de la vertical,
// en V invertida, a 7,92 mm del centro, y la de tierra a 10,31 mm abajo. y: borde de arriba; u: px por mm.
// { svg, izq, der, tierra: el centro de cada ranura }.
function toma(cx, y, u) {
  const w = 20 * u, h = 26 * u, oy = y + 9.9 * u;
  let s = `<rect x="${cx - w / 2}" y="${y}" width="${w}" height="${h}" rx="${3 * u}" fill="${C.surf}" stroke="${C.borde}" stroke-width="1.2"/>`;
  s += `<rect x="${cx - w / 2 + 2 * u}" y="${y + 2 * u}" width="${w - 4 * u}" height="${h - 4 * u}" rx="${2 * u}" fill="none" stroke="${C.claro}"/>`;
  const ranura = (p, ang) => `<rect x="${p.x - 0.85 * u}" y="${p.y - 3.2 * u}" width="${1.7 * u}" height="${6.4 * u}" rx="${0.5 * u}" fill="${C.ink}" transform="rotate(${ang} ${p.x} ${p.y})"/>`;
  const izq = { x: cx - 6.86 * u, y: oy - 3.96 * u }, der = { x: cx + 6.86 * u, y: oy - 3.96 * u }, tierra = { x: cx, y: oy + 10.31 * u };
  s += ranura(izq, 30) + ranura(der, -30) + ranura(tierra, 0);
  return { svg: sombra(s), izq, der, tierra };
}

// ===================================================================================== las tres placas
// cargas: los canales de las tres cargas de ejemplo (cualquier salida sirve para cualquier carga); la del medio, con
// un toma. El devkit: [módulo, canal]; la primera, en el 5, para que su NA no caiga sobre la fase de las térmicas a las fuentes.
const PLACAS = {
  devkit: {
    archivo: 'devkit', cargas: [[8, 5], [8, 2], [4, 3]],
    etapas: () => t('El tablero con el devkit, por etapas', 'The devkit panel, stage by stage'),
    titulo: () => t('El tablero con el devkit y módulos de relés', 'The panel with the devkit and relay modules'),
    alt: () => t('El tablero de la Potencia con el devkit: arriba, la placa perforada, el devkit y los Wagos; a caballo de la separación, la fuente de 5 V y los módulos de 8 y de 4 relés; abajo, el riel DIN con el diferencial, las térmicas bipolares y los fusibles, y las borneras de las cargas, una con un toma; y el detalle de qué cable va a cada borne del toma',
      'The Power node panel with the devkit: on top, the perfboard, the devkit and the Wago connectors; straddling the separation, the 5 V supply and the 8- and 4-relay modules; at the bottom, the DIN rail with the RCD, the double-pole breakers and the fuses, and the load terminals, one with an outlet; and the detail of which wire goes to each outlet terminal'),
    fuentes: () => t('Armar el tablero §1, §2 y §6; PINOUT de Potencia; AEA 90364-7-770 §770.16.5.', 'Assembling the control panel §1, §2 and §6; Power node PINOUT; AEA 90364-7-770 §770.16.5.'),
  },
  s3w: {
    archivo: '8di-8ro', cargas: [6, 4, 2], nombre: 'ESP32-S3-ETH-8DI-8RO', ancho: 330, n: 8, red: true,
    etapas: () => t('El tablero con la 8DI-8RO, por etapas', 'The 8DI-8RO panel, stage by stage'),
    titulo: () => t('El tablero con la ESP32-S3-ETH-8DI-8RO', 'The panel with the ESP32-S3-ETH-8DI-8RO'),
    alt: () => t('El tablero de la Potencia con la 8DI-8RO: arriba, la placa perforada y los Wagos; a caballo de la separación, las fuentes de 5 V y de 12 o 24 V y la placa en su riel; abajo, el riel DIN con el diferencial, las térmicas bipolares y los fusibles, y las borneras de las cargas, una con un toma; y el detalle de qué cable va a cada borne del toma',
      'The Power node panel with the 8DI-8RO: on top, the perfboard and the Wago connectors; straddling the separation, the 5 V and the 12 or 24 V supplies and the board on its rail; at the bottom, the DIN rail with the RCD, the double-pole breakers and the fuses, and the load terminals, one with an outlet; and the detail of which wire goes to each outlet terminal'),
    fuentes: () => t('Armar el tablero §1, §2 y §5.1; PINOUT de Potencia; wiki de Waveshare; AEA 90364-7-770 §770.16.5.',
      'Assembling the control panel §1, §2, §5.1; PINOUT; Waveshare wiki; AEA 90364-7-770 §770.16.5.'),
  },
  s3w6: {
    archivo: 'relay-6ch', cargas: [5, 3, 1], nombre: 'ESP32-S3-Relay-6CH', ancho: 270, n: 6, red: false,
    etapas: () => t('El tablero con la Relay-6CH, por etapas', 'The Relay-6CH panel, stage by stage'),
    titulo: () => t('El tablero con la ESP32-S3-Relay-6CH', 'The panel with the ESP32-S3-Relay-6CH'),
    alt: () => t('El tablero de la Potencia con la Relay-6CH: arriba, la placa perforada y los Wagos; a caballo de la separación, las fuentes de 5 V y de 12 o 24 V y la placa en su riel; abajo, el riel DIN con el diferencial, las térmicas bipolares y los fusibles, y las borneras de las cargas, una con un toma; y el detalle de qué cable va a cada borne del toma',
      'The Power node panel with the Relay-6CH: on top, the perfboard and the Wago connectors; straddling the separation, the 5 V and the 12 or 24 V supplies and the board on its rail; at the bottom, the DIN rail with the RCD, the double-pole breakers and the fuses, and the load terminals, one with an outlet; and the detail of which wire goes to each outlet terminal'),
    fuentes: () => t('Armar el tablero §1, §2 y §5.2; PINOUT de Potencia; wiki de Waveshare; AEA 90364-7-770 §770.16.5.',
      'Assembling the control panel §1, §2, §5.2; PINOUT; Waveshare wiki; AEA 90364-7-770 §770.16.5.'),
  },
};

// ===================================================================================== el tablero
// La caja de una placa en sus coordenadas. etapa 1-4: lo de etapas anteriores, apagado; lo de esta, en color; lo que
// viene, no va. etapa 0: la vista de conjunto, con todo el cableado y los rótulos.
// Un cable punto a punto va entero. Lo que va a una red de muchas puntas (el neutro, la tierra, el GND) termina en una
// cola: un tramo corto de su color con el rótulo de la red o el símbolo de tierra.
function tablero(placa, etapa) {
  const P = PLACAS[placa], ws = placa !== 'devkit', vista = etapa === 0;
  const gli = ws ? GLI : { ...GLI, dim: GLI.puerta, puerta: GLI.dim };
  const capas = () => [[], [], [], [], []];
  const pz = capas(), cb = capas(), ex = capas(), co = capas(), rot = [];
  const cable = (e, d, col, w = 3.4) => cb[e].push(cablePlano(d, col, w));
  const izqA = capas();   // cables de afuera de la pared izquierda: sin sombra (x < 0)
  const afuera = (e, d, col, w = 4) => (d.startsWith(`M${-GD - EXT} `) ? izqA : ex)[e].push(cablePlano(d, col, w));
  const rotulo = (x, y, s, o = {}) => rot.push(texto(x, y, s, { tam: 12, peso: 600, ...o }));
  // colas: hacia arriba (dy < 0) o abajo, con el rótulo de la red (N, +5 V…) o el símbolo de tierra (txt = null)
  const cola = (e, x, y, dy, col, txt) => {
    cable(e, `M${x} ${y}V${y + dy}`, col, 3);
    const yf = y + dy;
    if (txt) co[e].push(pildora(x, yf + Math.sign(dy) * 11, txt, col, Math.round(txt.length * 7.3 + 15), 'centro'));
    else co[e].push(dy > 0 ? simboloTierra(x, yf, col)
      : cablePlano(`M${x - 10} ${yf}h20M${x - 6} ${yf - 5.5}h12M${x - 2} ${yf - 11}h4`, col, 2.4));
  };

  // ---- etapa 1: la caja, el riel, las fuentes, la placa (o el devkit y los módulos), la placa perforada y los prensacables
  let base = caja(0, 0, BW, BH);
  base += `<rect x="12" y="12" width="${BW - 24}" height="${S1 - 12}" rx="4" fill="${C.infoSoft}"/>`;
  base += `<rect x="12" y="${S1}" width="${BW - 24}" height="${S2 - S1}" fill="${C.surf2}"/>`;
  base += `<path d="M12 ${S1}H${BW - 12}M12 ${S2}H${BW - 12}" stroke="${C.borde}" stroke-dasharray="6 5"/>`;
  base += `<rect x="12" y="${S2}" width="${BW - 24}" height="${FIN - S2}" rx="4" fill="${C.dangerSoft}"/>`;
  if (vista) {
    rotulo(BW - 24, 32, t('Baja tensión', 'Low voltage'), { ancla: 'end', peso: 700, tam: 13, color: C.info });
    rotulo(BW - 24, FIN - 4, '220 V', { ancla: 'end', peso: 700, tam: 13, color: C.danger });
  }
  pz[1].push(riel(30, BW - 24));
  const F5 = fuenteCaja(24, '5 V · 5 A', vista);
  const F12 = ws ? fuenteCaja(142, t('12 o 24 V', '12 or 24 V'), vista) : null;
  pz[1].push(F5.svg + (F12 ? F12.svg : ''));

  // la placa y sus cargas: el COM, en el medio del canal, y el NA, a un costado (sin rótulo: el orden, en la serigrafía)
  let cargas, pl = null;
  if (ws) {
    const y0 = SC - PLACA.h / 2;
    pz[1].push(riel(PLACA.x - 22, PLACA.x + P.ancho + 22, SC));
    pl = placaWS(PLACA.x, y0, P.ancho, PLACA.h, P.n, P.nombre, { di: placa === 's3w', red: P.red, rotular: vista });
    pz[1].push(pl.svg);
    // NA, COM y NC de izquierda a derecha (serigrafía de las dos placas: details-size-1.jpg y main.jpg de la wiki)
    cargas = P.cargas.map((k) => { const c = pl.ch(k); return { com: { x: c.x, y: c.y }, na: { x: c.x - c.d, y: c.y } }; });
  } else {
    const k = MOD.k, mods = { 8: moduloReles(0, 0, { canales: 8, rot: 90 }), 4: moduloReles(0, 0, { canales: 4, rot: 90 }) };
    const ox = { 8: MOD.x8, 4: MOD.x4 };
    const en = (m, p) => ({ x: ox[m] + p.x * k, y: MOD.y + p.y * k });
    pz[1].push(sombra(escala(MOD.x8, MOD.y, k, mods[8].svg) + escala(MOD.x4, MOD.y, k, mods[4].svg)));
    pz[1].push(sombra(escala(DK.x, DK.y, DK.k, devkit(0, 0, { rot: 90 }).svg)));
    cargas = P.cargas.map(([m, c]) => ({ com: en(m, mods[m].borne('COM', c)), na: en(m, mods[m].borne('NA', c)), m }));
    P.inM = [8, 4].map((m) => { const xs = [1, 2, 3, 4].map((c) => en(m, mods[m].pin(`IN${c}`))); return { x: (xs[0].x + xs[3].x) / 2, y: xs[0].y }; });
    P.pwrM = [8, 4].map((m) => ['VCC', 'JD-VCC', 'GND:2'].map((n) => en(m, mods[m].pin(n))));
  }
  // Cada carga: el fusible del lado del COM, con un escalón hasta él; la bornera del lado del NA, con la fase justo
  // debajo del NA y después el neutro y la tierra; el cable de la carga sale debajo del neutro.
  cargas.forEach((c) => {
    const lado = c.na.x > c.com.x ? 1 : -1;
    c.xf = c.com.x - lado * 18;
    c.xs = [0, 1, 2].map((i) => c.na.x + lado * i * PB);
    c.sale = c.xs[1];
  });
  pz[1].push(perforada({ armada: false }).svg);

  const izq = [gli.dim, gli.puerta, ...GLI.nodos, ...(P.red ? [GLI.red] : [])];
  const xEnt = PROT.dif + 26;   // la entrada de 220 V, debajo del diferencial
  const aba = [xEnt, ...cargas.map((c) => c.sale)];
  pz[1].push(izq.map((y) => prensacables(-GD, y, 'izq')).join('') + aba.map((x) => prensacables(x, BH + GD, 'abajo')).join(''));

  // ---- etapa 2: la placa y su banco
  const PFA = perforada({ rotular: vista, puerta: !ws });
  pz[2].push(PFA.svg);
  const bx = PF.x + 12, pfDer = PF.x + PF.w, yp = [gli.puerta - 3, gli.puerta + 3];
  afuera(2, `M${-GD - EXT} ${gli.puerta}H${-GD}`, 'azul');
  if (ws) {
    const y0 = SC - PLACA.h / 2;
    // su fuente de 12 o 24 V a la bornera de 7 a 36 V: el − (pwr[0]) a la izquierda y el + (pwr[1]) a la derecha; el borne de la
    // izquierda de la fuente es el − y sube más alto, para que los cables no se crucen
    cable(2, `M${F12.sal[0].x} ${F12.sal[0].y}V${FY - 16}H${pl.pwr[0].x}V${pl.pwr[0].y}`, 'negro');
    cable(2, `M${F12.sal[1].x} ${F12.sal[1].y}V${FY - 8}H${pl.pwr[1].x}V${pl.pwr[1].y}`, RED.v5);
    // el dim, de la placa perforada al conector de la placa: la resistencia de la base del 2N2222 y el GND del emisor (8DI-8RO:
    // pin 23 y GND del 2×14; Relay-6CH: GPIO5 y GND de H1). Entran por la derecha de las borneras y, adentro de la placa, van a
    // sus pines; la base (el pin de la izquierda) lleva el cable de abajo de afuera y el de arriba de adentro, para que no se crucen
    const { dim, gnd, xv } = pl.hdr;
    cable(2, `M${pfDer} ${PFA.sale.dim.y}H${xv}V${y0 + 24}H${dim.x}V${dim.y}`, 'violeta', 2.4);
    cable(2, `M${pfDer} ${PFA.sale.gnd.y}H${xv + 6}V${y0 + 29}H${gnd.x}V${gnd.y}`, 'negro', 2.4);
    // la puerta, directo a la placa por debajo de la placa perforada (8DI-8RO: DI1 y DGND; Relay-6CH: GPIO4 y GND de H1).
    // El pin más a la derecha va por el cable de arriba: así no se cruzan
    const [ps, pg] = placa === 's3w' ? [pl.di[7], pl.di[8]] : [pl.hdr.puerta, pl.hdr.gndPuerta];
    const arriba = ps.x > pg.x, ap = ws && placa === 's3w' ? 3.4 : 2.4;
    cable(2, `M0 ${yp[arriba ? 0 : 1]}H${ps.x}V${ps.y}`, 'azul', ap);
    cable(2, `M0 ${yp[arriba ? 1 : 0]}H${pg.x}V${pg.y}`, 'negro', ap);
    if (P.red) {
      afuera(2, `M${-GD - EXT} ${GLI.red}H${-GD}`, 'naranja');
      cable(2, `M0 ${GLI.red}H${pl.rj45.x}V${pl.rj45.y}`, 'naranja', 4);
    }
  } else {
    // los IN de los módulos, el capacitor entre VIN y GND, y la placa perforada al devkit
    const dkAb = DK.y + 84, dkDer = DK.x + 163;
    // VIN, GND, GPIO32 y GPIO35 están en el header de arriba (VIN y GND junto al USB; devkit.pin, el mismo dibujo del devkit);
    // 3V3, en el de abajo, junto al USB
    const dk = devkit(0, 0, { rot: 90 }), enDK = (n) => { const q = dk.pin(n); return { x: DK.x + q.x * DK.k, y: DK.y + q.y * DK.k }; };
    const vin = enDK('VIN'), gnd = enDK('GND'), v33 = enDK('3V3'), g32 = enDK('GPIO32'), g35 = enDK('GPIO35');
    cable(2, `M${P.inM[0].x} ${dkAb}V${P.inM[0].y}`, 'azul', 6);
    cable(2, `M${dkDer} ${DK.y + 78}H${P.inM[1].x - 10}Q${P.inM[1].x} ${DK.y + 78} ${P.inM[1].x} ${DK.y + 88}V${P.inM[1].y}`, 'azul', 6);
    // la placa perforada al devkit, por arriba de todo: la puerta (GPIO35) por afuera, porque sale más arriba de la placa y va
    // al pin más lejano; el dim (GPIO32), por adentro
    const yA = 14, yB = 19;
    cable(2, `M${pfDer} ${PFA.sale.puerta.y}H${pfDer + 5}V${yA}H${g35.x}V${g35.y}`, 'azul', 2.4);
    cable(2, `M${pfDer} ${PFA.sale.dim.y}H${pfDer + 10}V${yB}H${g32.x}V${g32.y}`, 'violeta', 2.4);
    // el capacitor (a 0,6), debajo de esos cables y a la derecha de VIN y GND: el + a VIN por el cable de arriba; el − a GND
    // por el de abajo y, por un ramal, a su tierra (la del devkit: GND de los Wagos)
    const kC = 0.6, cxC = gnd.x + 19, cyC = yB + 12, piC = cyC + 14 * kC, xm = cxC + 3.5 * kC, xt = cxC + 18, yt = cyC + 6;
    pz[2].push(sombra(escala(cxC, cyC, kC, capacitor(0, 0))));
    cable(2, `M${cxC - 4 * kC} ${piC}V${vin.y - 3}H${vin.x}V${vin.y}`, RED.v5, 2.4);
    cable(2, `M${xm} ${piC}V${gnd.y - 1.5}H${gnd.x}V${gnd.y}M${xm} ${piC + 2}H${xt}V${yt}`, 'negro', 2.4);
    co[2].push(`<circle cx="${xm}" cy="${piC + 2}" r="2.4" fill="${RED.gnd}"/>`);
    co[2].push(cablePlano(`M${xt - 10} ${yt}h20M${xt - 6} ${yt - 5.5}h12M${xt - 2} ${yt - 11}h4`, RED.gnd, 2.4));
    // VIN, a +5 V de los Wagos: en cola, a la izquierda del devkit. 3V3 (VCC de los módulos y pull-up de la puerta): en cola,
    // abajo, a la izquierda de las colas de los módulos
    const yv = vin.y - 7.5;
    cable(2, `M${vin.x} ${vin.y}V${yv}H${DK.x - 2}`, RED.v5, 3);
    co[2].push(pildora(DK.x - 2, yv, '+5 V', RED.v5, 44, 'der'));
    cable(2, `M${v33.x} ${v33.y}V${dkAb + 1}`, RED.v3, 3);
    co[2].push(pildora(v33.x + 14, dkAb + 12, '3V3', RED.v3, 37, 'der'));
    // la puerta a su borne y la otra punta del switch al borne GND: el cable de arriba, al borne de arriba
    cable(2, `M0 ${yp[0]}H20L26 ${PFA.borne('puerta').y}H${bx}`, 'azul');
    cable(2, `M0 ${yp[1]}H26L32 ${PFA.borne('GND').y}H${bx}`, 'negro');
    // los módulos: GND, JD-VCC a +5 V y VCC a 3V3, en colas a la izquierda, una sobre otra
    P.pwrM.forEach(([vcc, jd, gnd]) => {
      const xr = gnd.x - 8;
      [[gnd, 'GND', RED.gnd, 'negro'], [jd, '+5 V', RED.v5, RED.v5], [vcc, '3V3', RED.v3, RED.v3]].forEach(([p, txt, col, cc], i) => {
        const yy = p.y - 16 - 24 * i, w = Math.round(txt.length * 7.3 + 15);
        cable(2, `M${p.x} ${p.y}V${yy}H${xr}`, cc, 2.4);
        co[2].push(pildora(xr, yy, txt, col, w, 'der'));
      });
    });
    if (vista) { rotulo(cxC - 8, cyC + 2, '1000 µF', { tam: 11, ancla: 'end' }); rotulo(dkDer + 8, DK.y + 30, t('ESP32 (devkit)', 'ESP32 (devkit)'), { tam: 11.5 }); }
  }

  // ---- etapa 3: los Wagos y un cable de dos polos a cada nodo
  const W5 = wago(WG.x5, WG.y, 3), WN = wago(WG.xg, WG.y, 3);
  pz[3].push(W5.svg + WN.svg);
  GLI.nodos.forEach((gy, i) => {
    afuera(3, `M${-GD - EXT} ${gy - 3}H${-GD}`, RED.v5, 3.4);
    afuera(3, `M${-GD - EXT} ${gy + 3}H${-GD}`, 'negro', 3.4);
    // el + derecho al Wago +5 V; el GND, por debajo de él y por el canal entre los dos Wagos
    const r = W5.slot[i], n = WN.slot[i], yb = WG.y + 53 + 5 * i, xc = WG.x5 + 34 + 4 * i;
    cable(3, `M0 ${gy - 3}H${r.x - 23}V${r.y}H${r.x}`, RED.v5);
    cable(3, `M0 ${gy + 3}H${64 - 6 * i}V${yb}H${xc}V${n.y}H${n.x}`, 'negro');
  });
  cable(3, `M${F5.sal[0].x} ${F5.sal[0].y}V${W5.slot[2].y}H${W5.slot[2].x}`, RED.v5);
  cable(3, `M${F5.sal[1].x} ${F5.sal[1].y}V${WG.y + 65}H${WG.x5 + 42}V${WN.slot[2].y}H${WN.slot[2].x}`, 'negro');
  if (vista) rotulo(ws ? WG.xg + 38 : WG.x5, ws ? WG.y + 14 : WG.y - 3, t('Wagos +5 V y GND', 'Wago +5 V and GND'), { tam: 11.5 });

  // ---- etapa 4: 220 V. La fase, entera; el neutro y la tierra, en colas.
  const xF = cargas.map((c) => c.xf);
  const dN = PROT.dif + 14, dL = PROT.dif + 38;
  const rN = PROT.tR + 14, rL = PROT.tR + 38, fNp = PROT.tF + 14, fLp = PROT.tF + 38;   // los polos de cada térmica
  pz[4].push(diferencial(PROT.dif, false) + termica(PROT.tR) + termica(PROT.tF) + xF.map(fusible).join(''));
  cargas.forEach((c) => {
    const x0 = Math.min(...c.xs), tr = c.xs[1] > c.xs[0] ? [RED.fase, RED.neutro, RED.tierra] : [RED.tierra, RED.neutro, RED.fase];
    pz[4].push(bornera({ x: x0, y: BORN, n: 3, paso: PB, celda: [14, 14], trazos: tr }).svg);
  });
  // la entrada: fase y neutro al diferencial, la tierra a su cola
  const yE = BH - 14;
  afuera(4, `M${xEnt} ${ABAJO}V${BH + GD}`, RED.carga, 5);
  cable(4, `M${xEnt} ${BH}V${yE}`, RED.carga, 5);
  cable(4, `M${xEnt} ${yE}V${yE - 16}H${dN}V${ABA}`, RED.neutro);
  cable(4, `M${xEnt + 6} ${yE}V${yE - 16}H${dL}V${ABA}`, RED.fase);
  cable(4, `M${xEnt - 6} ${yE}V${yE - 6}H${24}`, RED.tierra);
  co[4].push(simboloTierra(24, yE - 6, RED.tierra));
  // arriba del diferencial: el neutro, en cola; la fase, por el peine a las dos térmicas. Son bipolares (AEA 90364-7-770
  // §770.16.5): el neutro de cada circuito sale de su térmica, no del diferencial, y cada una tiene sus colas arriba y abajo
  const fN = [F5.ent[0], ...(ws ? [F12.ent[0]] : [])], fL = [F5.ent[1], ...(ws ? [F12.ent[1]] : [])];
  [dN, rN, fNp].forEach((x) => cola(4, x, ARR, -8, RED.neutro, 'N'));
  cable(4, `M${dL} ${ARR}V${PEINE_T}H${fLp}V${ARR}M${rL} ${PEINE_T}V${ARR}`, RED.fase);
  // la térmica de la derecha, a las fuentes (por la derecha de las dos, hasta el YL y de ahí a cada fuente); la de la
  // izquierda, a los fusibles
  const xSub = PROT.tF + 52 + 10;
  cable(4, `M${fLp} ${ABA}V${YT}H${xSub}V${YL}` + fL.map((b) => `M${xSub} ${YL}H${b.x}V${b.y}`).join(''), RED.fase);
  fN.forEach((b) => cola(4, b.x, b.y, 20, RED.neutro, 'N'));
  [rN, fNp].forEach((x) => cola(4, x, ABA, 6, RED.neutro, 'N'));
  cable(4, `M${rL} ${ABA}V${BUS}H${Math.max(...xF)}` + xF.map((x) => `M${x} ${BUS}V${ABA}`).join(''), RED.fase);
  cargas.forEach((c, i) => {
    cable(4, `M${c.xf} ${ARR}V${PEINE}H${c.com.x}V${c.com.y}`, RED.fase);       // el fusible, antes del COM
    cable(4, `M${c.na.x} ${c.na.y}V${BORN - 7}`, RED.fase);                      // del NA a su bornera
    cola(4, c.xs[1], BORN - 8, -10, RED.neutro, 'N');
    cola(4, c.xs[2], BORN - 8, -12, RED.tierra, null);
    cable(4, `M${c.sale} ${BORN + 7}V${BH}`, RED.carga, 5);
    afuera(4, `M${c.sale} ${BH + GD}V${i === 1 ? ABAJO + 4 : ABAJO}`, RED.carga, 5);
  });
  const TM = toma(cargas[1].sale, ABAJO + 4, U);
  ex[4].push(TM.svg);
  // el DIM, después del electricista
  afuera(4, `M${-GD - EXT} ${gli.dim}H${-GD}`, 'violeta');
  cable(4, `M0 ${gli.dim}H20L26 ${PFA.borne('DIM−').y}H${bx}M20 ${gli.dim}L26 ${PFA.borne('DIM+').y}H${bx}`, 'violeta', 3);

  if (vista) {
    // en dos renglones, entre el cable de la entrada y las borneras de las cargas, debajo de las colas del neutro
    [t('Térmicas', 'Double-pole'), t('bipolares', 'breakers')].forEach((l, i) => rotulo(dL + 12, BUS + 11 + 15 * i, l, { tam: 11 }));
    const c0 = cargas.reduce((a, c) => (c.com.x < a.com.x ? c : a)), xFus = Math.min(c0.com.x, c0.na.x) - 8;
    // a la derecha del cable de un fusible, donde no lo corta un NA: el primero si el fusible va a la izquierda del COM; si no, el último
    const fusDer = cargas[0].xf > cargas[0].com.x;
    rotulo((fusDer ? Math.max(...xF) : Math.min(...xF)) + 7, ABA + 22, t('Fusibles', 'Fuses'), { tam: 11 });
    // «Riel DIN», entre las térmicas y los fusibles si entra; si no, a la derecha del último fusible
    const xUlt = Math.max(...cargas.flatMap((c) => [c.com.x, c.na.x])), xRiel = xFus - 46 - xSub > 70 ? (xSub + xFus - 46) / 2 : (xUlt + BW - 24) / 2;
    rotulo(xRiel, YR, t('Riel DIN', 'DIN rail'), { ancla: 'middle', tam: 11, color: C.muted });
    // las borneras: a la izquierda de la primera si entra; si no, debajo, en el hueco más ancho entre dos cables
    const xB = Math.min(...cargas.flatMap((c) => c.xs)) - 20, ss = cargas.map((c) => c.sale).sort((a, b) => a - b);
    if (xB - 140 > xEnt + 24) rotulo(xB, BORN + 4, t('Borneras de las cargas', 'Load terminals'), { ancla: 'end', tam: 11 });
    else {
      const hueco = ss.slice(1).map((v, i) => [v - ss[i], (v + ss[i]) / 2]).reduce((a, b) => (b[0] > a[0] ? b : a));   // el más ancho
      rotulo(hueco[1], BORN + 26, t('Borneras de las cargas', 'Load terminals'), { ancla: 'middle', tam: 11 });
    }
    rotulo(PF.x, PF.y - 4, t('Placa perforada', 'Perfboard'), { tam: 11.5 });
    // los cables de afuera
    const xe = -GD - EXT - 8;
    if (P.red) rotulo(xe, GLI.red + 4, t('Red', 'Network'), { ancla: 'end' });
    rotulo(xe, gli.dim + 4, 'DIM', { ancla: 'end' });
    rotulo(xe, gli.puerta + 4, t('Puerta', 'Door'), { ancla: 'end' });
    rotulo(xe, (GLI.nodos[0] + GLI.nodos[1]) / 2 + 4, t('A los nodos', 'To the nodes'), { ancla: 'end' });
    rotulo(xe, SC + 4, t('Separación', 'Separation'), { ancla: 'end' });
    rot.push(llamada(16, SC, xe + 6));
    rotulo(xe, RIEL + 22, t('Diferencial de 30 mA', '30 mA RCD'), { ancla: 'end' });
    rot.push(llamada(PROT.dif + 6, RIEL + 18, xe + 6));
    rotulo(xEnt, ABAJO + 16, t('Entrada de 220 V', '220 V input'), { ancla: 'middle' });
    rotulo(cargas[0].sale, ABAJO + 16, t('Cargas', 'Loads'), { ancla: 'middle' });
    rotulo(cargas[1].sale + 30, ABAJO + 4 + 13 * U, t('Toma de 10 A', '10 A outlet'));
  }

  const capa = (e) => pz[e].join('') + sombraCable(cb[e].join('') + ex[e].join('')) + izqA[e].join('') + co[e].join('');
  let s = base;
  if (vista) s += [1, 2, 3, 4].map(capa).join('') + rot.join('');
  else for (let e = 1; e <= etapa; e++) s += e < etapa ? apagado(capa(e)) : capa(e);
  return s;
}

// ===================================================================================== las figuras
const ley = (placa) => [
  [RED.v5, placa === 'devkit' ? '+5 V' : '+5 V, +12/24 V'], ...(placa === 'devkit' ? [[RED.v3, '3V3']] : []), [RED.gnd, 'GND'],
  [RED.sig, t('Señal', 'Signal')], [RED.aux, 'DIM'], ...(placa === 's3w' ? [[C.naranja, t('Red', 'Network')]] : []),
  [RED.fase, t('Fase', 'Live')], [RED.neutro, t('Neutro (N)', 'Neutral (N)')], [RED.tierra, t('Tierra', 'Earth')],
  [RED.carga, t('Cable de la carga', 'Load cable')],
];
const formaLey = (placa, W) => ({ ancho: W, cols: 3, colW: placa === 'devkit' ? 116 : 130, ultima: 112 });
const AVISO = () => [
  t('220 V: con las térmicas bajas. Si nunca cableaste 220 V, lo hace un electricista matriculado.',
    'With 220 V, the breakers off. If you have never wired 220 V, a licensed electrician does it.'),
  t('Antes de energizar: caja cerrada, prensacables y continuidad de tierra.', 'Before energizing: box closed, cable glands and earth continuity.')];

// El detalle del toma: las tres borneras de la salida y qué cable va a cada ranura.
function detalleToma(x, y, w) {
  const h = 206;
  let s = panel({ x, y, w, h, clave: t('Un toma:', 'An outlet:'), titulo: t('qué cable va a cada borne', 'which wire goes to each terminal'),
    sub: t('Para un equipo con ficha. La fase pasa por el relé; el neutro y la tierra van directos.', 'For a device with a plug. The live goes through the relay; the neutral and the earth go straight.') });
  const bx = x + 300, y0 = y + 90, paso = 40, cols = [RED.fase, RED.neutro, RED.tierra];
  const b = bornera({ x: bx, y: y0, n: 3, paso, dir: 'v', celda: [22, 20], trazos: cols });
  const lin = [
    t('Fase (marrón), del relé (NA)', 'Live (brown), from the relay (NO)'),
    t('Neutro (celeste), directo', 'Neutral (light blue), straight'),
    t('Tierra (verde y amarillo), directa', 'Earth (green and yellow), straight'),
  ];
  const tm = toma(x + 520, y + 68, 4.6);
  let cab = '';
  lin.forEach((l, i) => {
    const yy = b.borne[i].y;
    s += texto(x + 24, yy - 9, l, { tam: 12.5 });
    cab += cablePlano(`M${x + 24} ${yy}H${bx - 12}`, cols[i], 4);
  });
  // de frente y con la tierra abajo: la fase entra por arriba a la ranura de la derecha; el neutro, a la de la
  // izquierda; la tierra, a la de abajo
  const N = tm.izq, F = tm.der, T = tm.tierra, sx = bx + 12, yArr = y + 58;
  cab += cablePlano(`M${sx} ${b.borne[0].y}H${N.x - 18}V${yArr}H${F.x}V${F.y}`, cols[0], 4);
  cab += cablePlano(`M${sx} ${b.borne[1].y}H${N.x}V${N.y}`, cols[1], 4);
  cab += cablePlano(`M${sx} ${b.borne[2].y}H${T.x}V${T.y}`, cols[2], 4);
  s += b.svg + tm.svg + sombraCable(cab);
  s += [F, N, T].map((p, i) => `<circle cx="${p.x}" cy="${p.y}" r="3.4" fill="${cols[i]}" stroke="${C.surf}" stroke-width="1.2"/>`).join('');
  const tx = x + 600;
  s += texto(tx, y + 92, t('Toma de 10 A con tierra', '10 A earthed outlet'), { peso: 700, tam: 13 });
  s += texto(tx, y + 110, '(IRAM 2071)', { tam: 12.5, color: C.muted });
  s += texto(tx, y + 136, t('De frente, con la tierra abajo:', 'Seen from the front, earth down:'), { tam: 12.5 });
  s += texto(tx, y + 154, t('la fase, a la ranura de la derecha;', 'live to the right-hand slot;'), { tam: 12.5 });
  s += texto(tx, y + 172, t('el neutro, a la de la izquierda;', 'neutral to the left-hand one;'), { tam: 12.5 });
  s += texto(tx, y + 190, t('la tierra, a la de abajo.', 'earth to the bottom one.'), { tam: 12.5 });
  return { svg: s, h };
}

// ---- A: la vista de conjunto, con el detalle del toma
function vista(placa) {
  const P = PLACAS[placa];
  const W = 900, BX = 196, BY = 104;
  const yDet = BY + ABAJO + ALTO_TOMA + 22;
  const det = detalleToma(24, yDet, W - 48);
  const yAv = yDet + det.h + 14;
  const notas = [[t('Ubicación de ejemplo, no a escala. Un cable corto que termina en un rótulo (N, +5 V) o en el símbolo de tierra va a esa red:',
    'Example layout, not to scale. A short wire that ends in a label (N, +5 V) or in the earth symbol goes to that net:'),
  t('ese tramo no se dibuja entero.', 'that run is not drawn in full.')]];
  const H = yAv + 56 + 14 + pieAlto(notas);
  let s = escala(BX, BY, 1, tablero(placa, 0));
  s += leyenda(ley(placa), formaLey(placa, W));
  s += det.svg + nota({ x: 24, y: yAv, w: W - 48, h: 56, tipo: 'peligro', lineas: AVISO() });
  s += pie({ ancho: W, alto: H, notas, fuentes: P.fuentes() + t(' El toma: Wikipedia, IRAM 2071; los colores, IEC 60445.', ' Outlet: Wikipedia, IRAM 2071; colours, IEC 60445.') });
  return lienzo({ ancho: W, alto: H, titulo: P.titulo(), alt: P.alt() }, s);
}

// ---- C: las cuatro etapas, 2 × 2
const ETAPAS = [
  [() => t('Etapa 1:', 'Stage 1:'), () => t('la caja, sin electrónica', 'the box, no electronics'),
    () => t('Todo fijado y sin cables, con los prensacables', 'Everything mounted, no wires, with the cable glands')],
  [() => t('Etapa 2:', 'Stage 2:'), () => t('la placa y su banco, sin cargas', 'the board and its bench, no loads'),
    (placa) => ({
      devkit: t('Los IN, el capacitor y la placa perforada', 'The INs, the capacitor and the perfboard'),
      s3w: t('Su fuente, la red, la puerta y la placa perforada', 'Its supply, the network, the door and the perfboard'),
      s3w6: t('Su fuente, la puerta y la placa perforada', 'Its supply, the door and the perfboard'),
    })[placa]],
  [() => t('Etapa 3:', 'Stage 3:'), () => t('la salida de 5 V a los nodos', 'the 5 V output to the nodes'),
    () => t('Los Wagos y un cable de dos polos a cada nodo', 'The Wago connectors and a two-pole cable to each node')],
  [() => t('Etapa 4:', 'Stage 4:'), () => t('220 V, con las térmicas bajas', '220 V, with the breakers down'),
    () => t('Las protecciones, las cargas, un toma y el DIM', 'The protections, the loads, an outlet and the DIM')],
];
const peligro = (x, y) => `<path d="M${x} ${y - 9} L${x + 10} ${y + 9} L${x - 10} ${y + 9} Z" fill="${C.danger}" stroke="${C.danger}" stroke-width="2.5" stroke-linejoin="round"/>` +
  `<rect x="${x - 1.2}" y="${y - 3}" width="2.4" height="7" rx="1.2" fill="${C.surf}"/><circle cx="${x}" cy="${y + 6.6}" r="1.4" fill="${C.surf}"/>`;
function etapas(placa) {
  const P = PLACAS[placa];
  const W = 900, k = 0.56, PW = (W - 48 - 16) / 2, OX = 20 + (GD + EXT) * k, OY = 62;
  const PH = Math.ceil(OY + (ABAJO + ALTO_TOMA) * k + 14), Y0 = 104;
  const yAv = Y0 + 2 * PH + 16 + 14;
  const H = yAv + 56 + 14 + pieAlto();
  let s = '';
  ETAPAS.forEach(([clave, titulo, sub], i) => {
    const px = 24 + (i % 2) * (PW + 16), py = Y0 + Math.floor(i / 2) * (PH + 16);
    s += panel({ x: px, y: py, w: PW, h: PH, clave: clave(), titulo: titulo(), sub: sub(placa) });
    if (i === 3) s += peligro(px + PW - 22, py + 26);
    s += escala(px + OX, py + OY, k, tablero(placa, i + 1));
  });
  s += leyenda(ley(placa), formaLey(placa, W));
  s += nota({ x: 24, y: yAv, w: W - 48, h: 56, tipo: 'peligro', lineas: AVISO() });
  s += pie({ ancho: W, alto: H, fuentes: t('Armar el tablero §3. Lo nuevo de cada etapa, en color; lo de antes, apagado. AEA 90364-7-770 §770.16.5.',
    'Assembling the control panel §3. What each stage adds, in color; what came before, faded. AEA 90364-7-770 §770.16.5.') });
  return lienzo({
    ancho: W, alto: H, titulo: P.etapas(),
    alt: t(`Las cuatro etapas de armado del tablero con ${P.nombre ?? 'el devkit'}: 1, todo fijado y sin cables; 2, la placa y su banco; 3, la salida de 5 V a los nodos; 4, el 220 V, con un toma en una de las cargas`,
      `The four build stages of the panel with ${P.nombre ?? 'the devkit'}: 1, everything mounted, no wires; 2, the board and its bench; 3, the 5 V output to the nodes; 4, the 220 V, with an outlet on one of the loads`),
  }, s);
}

// todos.mjs corre las figuras que tienen guardar( al principio de una línea.
guardar('tablero-devkit', 'guias/img/tablero-devkit', () => vista('devkit'));
guardar('tablero-8di-8ro', 'guias/img/tablero-8di-8ro', () => vista('s3w'));
guardar('tablero-relay-6ch', 'guias/img/tablero-relay-6ch', () => vista('s3w6'));
guardar('tablero-etapas-devkit', 'guias/img/tablero-etapas-devkit', () => etapas('devkit'));
guardar('tablero-etapas-8di-8ro', 'guias/img/tablero-etapas-8di-8ro', () => etapas('s3w'));
guardar('tablero-etapas-relay-6ch', 'guias/img/tablero-etapas-relay-6ch', () => etapas('s3w6'));
