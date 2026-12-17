// Base común de los diagramas de aprender/ y guias/. Node, sin dependencias.
//
// CONVENCIONES (leer antes de dibujar)
// · Una figura = tools/diagramas/<nombre>.mjs que termina en
//     guardar('<nombre>', 'aprender/img/<nombre>', () => lienzo({ ancho, alto, titulo }, cuerpo));
//   Escribe <destino>.svg (castellano) y <destino>.en.svg (inglés); destino es relativo a la raíz del repo.
// · Todo texto visible va con t('es', 'en'); en inglés, punto decimal (5,1 V → 5.1 V). guardar avisa si el .en salió
//   igual al .es o con tildes. Texto con & o <: &amp; y &lt;. Dentro de un texto: negrita('…'), resalta('…', color).
// · Mayúsculas, en es y en en: todo texto independiente (título, rótulo, nota, leyenda, eje, tramo, borne con nombre) arranca con mayúscula.
//   Quedan como están: unidades y valores («10 kΩ»), variables («h»), pines («GPIO21»), subtítulos entre paréntesis y la 2.ª línea de una frase.
// · Encabezado de un panel: la clave como oración y con dos puntos, y lo que sigue en minúscula («Tensión: las puntas
//   en paralelo»); con numeral («1.», «2.») sólo si son pasos. Pines y bornes, como su
//   serigrafía («5V», «VIN», «3V3»); el resto de las unidades, con espacio («5 V», «7-36 V») y × en las medidas («2×14»).
//   En inglés, comillas rectas "…" y apóstrofo ' (nada de “…” ni ’).
// · Leyenda (leyenda(), arriba a la derecha): primero el + de la alimentación (+5 V o +12/24 V), después 3V3, GND,
//   las señales, la carga y el resto. Que no pise el título en ninguno de los dos idiomas.
// · Fuentes del pie: «Documento › Sección; Documento §N; archivo.yaml.», con el título del documento (en inglés, el
//   del .en.md) y sin comillas. Lo que aclara la figura va después, como frase aparte («No a escala.»).
// · Colores: sólo C (tokens de web/sistema.css y web/src/estilo.html) y RED (un color por red: +5 V, 3V3, GND, y los
//   220 V: fase, neutro, tierra). Una red nueva se agrega a RED, acá, no en la figura. Nada de hex sueltos.
//   Rojo = positivo, sea 5 V o 12/24 V (RED.v5; la leyenda rotula cuál es), y pizarra = GND.
// · Fuera de esta familia: sitio/figuras (ilustraciones isométricas del sitio) y docs/img (banner y captura).
// · Px del viewBox, ancho 720-900 (07-modulo-reles llega a 1000). MARGEN (24) para título, leyenda y pie; el pie va
//   con pie() y el alto del lienzo es lo dibujado + pieAlto(notas).
// · Cada primitiva devuelve un string SVG; se concatenan. Las que reciben cables devuelven { svg, ...anclas }
//   (pin('GPIO16'), borne…, con x e y absolutos); bloque y bornera traen además fondo y frente: fondo antes de los
//   cables, frente después. Capas: paneles y bloques → cables → pines y bornes → rótulos y textos.
// · Un estilo por figura, de los dos que hay (la figura lo nombra en su primera línea):
//   B, esquema (redes y pines; ejemplo 07-modulo-reles.mjs): bloque, cable, punto, pin, rotulo, tierra, terminal,
//     bobina, inversor, leyenda.
//   C, ilustración plana (objetos reales; ejemplo 04-multimetro.mjs): panel, caja, fuente, bornera, multimetro,
//     devkit, moduloReles, planta, punta, ficha, cablePlano + curva, sombra, sombraCable, tornillo, led, preset,
//     ranuras, nota; y para anotar: flecha, puntaFlecha, cotaV, cotaH, llamada, llamadaTinta.
//   Comunes: lienzo, pie, pieAlto, texto, t, negrita, resalta, oscurecer.
// · Lo que se repite en dos o más figuras vive una sola vez, acá o en un módulo base que importa estilo.mjs (ninguno
//   es una figura: todos.mjs sólo corre los .mjs que llaman a guardar()):
//     piezas-esquema.mjs  estilo B: resistencia, resistenciaH/V, capacitor, npn, interruptor, reed, motor, alimentación.
//     graficos.mjs        valor contra tiempo: ejes, tiempo, umbral, guia, hito, marca, serie, franja, cota, corte.
//     pictogramas.mjs     íconos de trazo, tarjeta de equipo y enlace (mapa-del-sistema, sin-master, tailscale, 09-red-de-casa).
//   Una pieza que sólo usa una figura se queda en esa figura.
// · Verificar: node tools/diagramas/render.mjs <svg…> deja los PNG en %TEMP%\canopilot-diagramas y lista los
//   textos que se pisan, se salen o tocan la caja de la leyenda; mirá los dos idiomas. Todas las figuras:
//   node tools/diagramas/todos.mjs.
import { mkdirSync, writeFileSync } from 'node:fs';
import { dirname, relative, resolve } from 'node:path';
import { fileURLToPath } from 'node:url';

export const RAIZ = resolve(dirname(fileURLToPath(import.meta.url)), '..', '..');

// ------------------------------------------------------------------------------------------------ paleta y letra
export const C = {
  // web/sistema.css
  bg: '#F3F5F7', surf: '#FFFFFF', surf2: '#ECEFF2', ink: '#1C2126', muted: '#5B646D',
  claro: '#DDE2E6',   // --line de sistema.css: borde suave (1,3:1 sobre blanco)
  line: '#83898F',    // --line de web/src/estilo.html: línea que se ve (3,5:1)
  acc: '#0B7A56', accSoft: '#E3F2EC', danger: '#B3261E', dangerSoft: '#FBE9E7',
  warn: '#8A5A00', warnSoft: '#FAF0DC', info: '#1F5FBF', infoSoft: '#E6EEFA',
  // gráficos, web/src/estilo.html
  rojo: '#c8322b',    // --evento-0
  naranja: '#c96500', // --serie-3
  azul: '#1f5fbf',    // --serie-0
  celeste: '#1a8bc9', // el neutro de 220 V (IEC 60445: azul claro); no está en la web: se distingue del azul y da 3,7:1
  verde: '#11865a',   // --serie-2
  violeta: '#7b3fc4', // --serie-1
  gris: '#7a848d',    // --evento-luz
  borde: '#a9afba',   // --plot-borde
  pizarra: '#2a3340', // --plot-cambio
  dia: '#fff1d8',     // --plot-dia
  noche: '#dbe8f8',   // --plot-noche
};

// Color de cada red (+5 V rojo, 3V3 naranja, SDA azul, SCL verde, violeta; red de 220 V: fase, neutro y tierra).
export const RED = {
  v5: C.rojo, v3: C.naranja, gnd: C.pizarra, sig: C.azul, sda: C.azul, scl: C.verde, aux: C.violeta,
  carga: C.line,      // cables de la carga (lo que conmuta un relé)
  fase: C.warn, neutro: C.celeste, tierra: C.verde,
};

// Relleno y trazo de los bloques del estilo B.
export const TONO = {
  esp: [C.noche, C.azul], modulo: [C.dia, C.naranja], sensor: [C.accSoft, C.acc], neutro: [C.surf2, C.line],
};

export const F = "system-ui, -apple-system, 'Segoe UI', Roboto, 'Helvetica Neue', Arial, sans-serif";
export const FM = "ui-monospace, 'Cascadia Mono', 'Cascadia Code', Consolas, 'SF Mono', Menlo, monospace";
export const MARGEN = 24;
export const r1 = (n) => Math.round(n * 10) / 10;

// ------------------------------------------------------------------------------------------------ idioma
let IDIOMA = 'es';
let ids = 0;
export const idioma = () => IDIOMA;
export function t(es, en) {
  if (en === undefined) throw new Error(`t() sin inglés: ${es}`);
  return IDIOMA === 'en' ? en : es;
}
export const negrita = (s) => `<tspan class="k">${s}</tspan>`;
export const resalta = (s, col) => `<tspan font-weight="600" fill="${col}">${s}</tspan>`;

// guardar('04-multimetro', 'aprender/img/04-multimetro', () => svg): dibuja en los dos idiomas y escribe los dos.
export function guardar(nombre, destino, dibujar) {
  const svg = {};
  for (const l of ['es', 'en']) {
    IDIOMA = l;
    ids = 0;
    try { svg[l] = dibujar(l); } finally { IDIOMA = 'es'; }
  }
  if (svg.es === svg.en) console.warn(`! ${nombre}: el .en.svg salió igual al castellano (¿falta t()?)`);
  const textos = [...svg.en.matchAll(/<(text|title)\b[^>]*>([\s\S]*?)<\/\1>/g)].map((m) => m[2].replace(/<[^>]+>/g, ''));
  const tildes = textos.filter((s) => /[áéíóúñÁÉÍÓÚÑ¿¡]/.test(s));
  if (tildes.length) console.warn(`! ${nombre}: castellano en el .en.svg: ${tildes.slice(0, 6).join(' | ')}`);
  for (const [l, suf] of [['es', ''], ['en', '.en']]) {
    const ruta = resolve(RAIZ, `${destino}${suf}.svg`);
    mkdirSync(dirname(ruta), { recursive: true });
    writeFileSync(ruta, svg[l]);
    console.log(`${nombre} → ${relative(RAIZ, ruta).split('\\').join('/')} (${svg[l].length} B)`);
  }
}

// ------------------------------------------------------------------------------------------------ lienzo, pie, texto
const CLASES = `
.tit{font-size:20px;font-weight:700}
.blq{font-size:15px;font-weight:600;text-anchor:middle}
.sub{font-size:12.5px;fill:${C.muted};text-anchor:middle}
.pin{font-size:13px;font-weight:600;text-anchor:middle}
.red{font-size:12.5px;font-weight:600;text-anchor:middle}
.ley{font-size:12.5px;fill:${C.muted}}
.car{font-size:13px;fill:${C.muted}}
.nota{font-size:12.5px;fill:${C.muted}}
.fte{font-size:12px;fill:${C.muted}}
.k{font-weight:600;fill:${C.ink}}
`;
// sombra-cable lleva la región explícita (todo el lienzo, en px del viewBox) y no un porcentaje del bbox: un cable recto
// solo, horizontal o vertical, tiene bbox de ancho o alto 0, y con él el filtro lo recortaba entero.
const defs = (ancho, alto) => `
<filter id="sombra" x="-20%" y="-20%" width="140%" height="150%" color-interpolation-filters="sRGB"><feDropShadow dx="0" dy="2.5" stdDeviation="3" flood-color="${C.ink}" flood-opacity="0.18"/></filter>
<filter id="sombra-cable" filterUnits="userSpaceOnUse" x="0" y="0" width="${ancho}" height="${alto}" color-interpolation-filters="sRGB"><feDropShadow dx="0" dy="2" stdDeviation="1.6" flood-color="${C.ink}" flood-opacity="0.2"/></filter>
<linearGradient id="metal" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${C.surf2}"/><stop offset="1" stop-color="${C.borde}"/></linearGradient>
<linearGradient id="chapa" x1="0" y1="0" x2="0" y2="1"><stop offset="0" stop-color="${C.surf2}"/><stop offset="1" stop-color="${C.claro}"/></linearGradient>
`;

// Tarjeta blanca redondeada con el título arriba a la izquierda. alt: el <title> si tiene que decir otra cosa.
export function lienzo({ ancho, alto, titulo, alt }, cuerpo) {
  return `<svg xmlns="http://www.w3.org/2000/svg" width="${ancho}" height="${alto}" viewBox="0 0 ${ancho} ${alto}" role="img" aria-labelledby="t" font-family="${F}" font-size="13" fill="${C.ink}">
<title id="t">${alt ?? titulo}</title>
<style>${CLASES}</style>
<defs>${defs(ancho, alto)}</defs>
<!-- fondo propio: se lee igual en el modo oscuro de GitHub -->
<rect x=".5" y=".5" width="${ancho - 1}" height="${alto - 1}" rx="14" fill="${C.surf}" stroke="${C.claro}"/>
<text class="tit" x="${MARGEN}" y="40">${titulo}</text>
${cuerpo}
</svg>
`;
}

// Pie pegado abajo: notas (párrafos = listas de líneas, ya cortadas) sobre una raya y, al final, las fuentes.
export function pieAlto(notas = []) {
  const lineas = notas.flat().length;
  return lineas ? 26 + 19 * (lineas - notas.length) + 25 * (notas.length - 1) + 26 + 22 : 44;
}
export function pie({ ancho, alto, notas = [], fuentes }) {
  let y = alto - pieAlto(notas);
  let s = '';
  if (notas.length) {
    s += `<path d="M${MARGEN} ${y}H${ancho - MARGEN}" stroke="${C.claro}"/>\n`;
    y += 26;
    notas.forEach((par, i) => {
      if (i) y += 25 - 19;
      for (const l of par) { s += `<text class="nota" x="${MARGEN}" y="${y}">${l}</text>\n`; y += 19; }
    });
    y += 26 - 19;
  } else y += 22;
  return s + `<text class="fte" x="${MARGEN}" y="${y}"><tspan font-weight="600">${t('Fuentes:', 'Sources:')}</tspan> ${fuentes}</text>\n`;
}

// Texto suelto. Con clase (las del lienzo: car, nota, ley, sub…) o con tamaño, peso, color y ancla.
export function texto(x, y, s, { clase, tam = 13, peso, color = C.ink, ancla } = {}) {
  if (clase) return `<text class="${clase}" x="${x}" y="${y}">${s}</text>`;
  return `<text x="${x}" y="${y}"${ancla ? ` text-anchor="${ancla}"` : ''} font-size="${tam}"${peso ? ` font-weight="${peso}"` : ''} fill="${color}">${s}</text>`;
}

// Leyenda de redes arriba a la derecha: items = [[color, 'texto'], …], de a `cols` por fila. Un tercer valor true
// dibuja la muestra con raya (un enlace que no es cable, p. ej. los avisos de mapa-del-sistema).
export function leyenda(items, { ancho, x, y = 18, cols = 2, colW = 94, ultima = 70 }) {
  const filas = Math.ceil(items.length / cols);
  const w = 32 + (cols - 1) * colW + ultima, h = 35 + (filas - 1) * 19;
  x ??= ancho - MARGEN - w;
  let s = `<g class="leyenda"><rect x="${x}" y="${y}" width="${w}" height="${h}" rx="9" fill="${C.bg}"/>\n`;
  items.forEach(([col, txt, raya], i) => {
    const dx = (i % cols) * colW, dy = Math.floor(i / cols) * 19;
    s += (raya
      ? `<path d="M${x + 16 + dx} ${y + 18 + dy}h22" fill="none" stroke="${col}" stroke-width="3" stroke-linecap="round" stroke-dasharray="6 5"/>`
      : cable(`M${x + 16 + dx} ${y + 18 + dy}h22`, col, 3)) + '\n';
    s += `<text class="ley" x="${x + 46 + dx}" y="${y + 22.5 + dy}">${txt}</text>\n`;
  });
  return s + '</g>\n';
}

// Recuadro con barra de color a la izquierda. tipo 'info' (verde) o 'peligro' (rojo, con triángulo y 1.ª línea en negrita).
export function nota({ x, y, w, h, lineas, tipo = 'info' }) {
  const p = tipo === 'peligro';
  let s = p ? `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="10" fill="${C.dangerSoft}"/>`
    : `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="10" fill="${C.surf}" stroke="${C.claro}"/>`;
  s += `<rect x="${x}" y="${y}" width="5" height="${h}" rx="2.5" fill="${p ? C.danger : C.acc}"/>`;
  if (p) {
    s += `<path d="M${x + 26} ${y + 11} L${x + 37} ${y + 31} L${x + 15} ${y + 31} Z" fill="${C.danger}" stroke="${C.danger}" stroke-width="3" stroke-linejoin="round"/>`;
    s += `<rect x="${x + 25}" y="${y + 17}" width="2.4" height="7" rx="1.2" fill="${C.surf}"/><circle cx="${x + 26.2}" cy="${y + 27.2}" r="1.4" fill="${C.surf}"/>`;
  }
  lineas.forEach((l, i) => {
    s += `<text x="${x + (p ? 48 : 18)}" y="${y + 23 + 19 * i}" font-size="13"${p && !i ? ' font-weight="700"' : ''} fill="${p ? C.danger : C.ink}">${l}</text>`;
  });
  return s;
}

// =============================================================================================== B · esquema
export const PIN = { ancho: 52, largo: 64, alto: 24, margen: 12, margenV: 16 };
const anchoPin = (txt) => (txt.length > 4 ? PIN.largo : PIN.ancho);

export const cable = (d, col, sw = 2.2) =>
  `<path d="${d}" fill="none" stroke="${col}" stroke-width="${sw}" stroke-linecap="round" stroke-linejoin="round"/>`;
export const punto = (x, y, col, r = 3) => `<circle cx="${x}" cy="${y}" r="${r}" fill="${col}"/>`;
export const terminal = (x, y, col = RED.carga) =>
  `<circle cx="${x}" cy="${y}" r="4" fill="${C.surf}" stroke="${col}" stroke-width="1.6"/>`;
export const tierra = (x, y, col = RED.gnd) => cable(`M${x - 10} ${y}h20M${x - 6} ${y + 5.5}h12M${x - 2} ${y + 11}h4`, col);

// Etiqueta de pin: rectángulo blanco con el borde del color de su red.
export function pin(cx, cy, txt, col, w = anchoPin(txt)) {
  return `<rect x="${cx - w / 2}" y="${cy - PIN.alto / 2}" width="${w}" height="${PIN.alto}" rx="6" fill="${C.surf}" stroke="${col}" stroke-width="1.5"/>\n` +
    `<text class="pin" x="${cx}" y="${cy + 4.5}">${txt}</text>`;
}

// Rótulo de red (píldora): la red sigue en otro lado con el mismo nombre. ancla: 'der' (x = borde derecho), 'centro', 'izq'.
export function rotulo(x, cy, txt, col, w = Math.round(txt.length * 7.3 + 17), ancla = 'der') {
  const x0 = ancla === 'der' ? x - w : ancla === 'centro' ? x - w / 2 : x;
  return `<rect x="${x0}" y="${cy - 11}" width="${w}" height="22" rx="11" fill="${col}" fill-opacity=".09" stroke="${col}" stroke-opacity=".5"/>\n` +
    `<text class="red" x="${x0 + w / 2}" y="${cy + 4.5}" style="fill:${col}">${txt}</text>`;
}

// Bloque (placa o módulo) con encabezado y pines. izq/der: [[nombre, color, y, ancho?], …]; arriba/abajo: [[nombre,
// color, x, ancho?], …]. Devuelve { svg, fondo (la caja), frente (puntos y etiquetas), izq, der, arriba, abajo, pin(n) }:
// cada pin trae x, y (donde termina el cable: borde de afuera de la etiqueta) y borde (el del bloque).
export function bloque({ x, y, w, h, tono = 'neutro', titulo, sub, izq = [], der = [], arriba = [], abajo = [], id }) {
  const [fill, trazo] = TONO[tono] ?? tono;
  const HEAD = 54, cx = x + w / 2;
  id ??= `blq${++ids}`;
  let fondo = `<clipPath id="${id}"><rect x="${x}" y="${y}" width="${w}" height="${h}" rx="14"/></clipPath>\n`;
  fondo += `<g clip-path="url(#${id})"><rect x="${x}" y="${y}" width="${w}" height="${h}" fill="${fill}" fill-opacity=".5"/><rect x="${x}" y="${y}" width="${w}" height="${HEAD}" fill="${fill}"/></g>\n`;
  fondo += `<path d="M${x} ${y + HEAD}h${w}" stroke="${trazo}" stroke-opacity=".25"/>\n`;
  fondo += `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="14" fill="none" stroke="${trazo}" stroke-opacity=".45" stroke-width="1.5"/>\n`;
  fondo += `<text class="blq" x="${cx}" y="${y + 25}">${titulo}</text>\n`;
  if (sub) fondo += `<text class="sub" x="${cx}" y="${y + 43}">${sub}</text>\n`;
  const M = PIN.margen, MV = PIN.margenV, TH = PIN.alto;
  const lados = {
    izq: izq.map(([n, col, py, pw = anchoPin(n)]) => ({ n, col, pw, borde: x, x: x + M, y: py, cx: x + M + pw / 2, cy: py, px: x, py })),
    der: der.map(([n, col, py, pw = anchoPin(n)]) => ({ n, col, pw, borde: x + w, x: x + w - M, y: py, cx: x + w - M - pw / 2, cy: py, px: x + w, py })),
    arriba: arriba.map(([n, col, px, pw = anchoPin(n)]) => ({ n, col, pw, borde: y, x: px, y: y + MV, cx: px, cy: y + MV + TH / 2, px, py: y })),
    abajo: abajo.map(([n, col, px, pw = anchoPin(n)]) => ({ n, col, pw, borde: y + h, x: px, y: y + h - MV, cx: px, cy: y + h - MV - TH / 2, px, py: y + h })),
  };
  const todos = Object.values(lados).flat();
  let frente = todos.map((p) => punto(p.px, p.py, p.col)).join('\n') + '\n';
  frente += todos.map((p) => pin(p.cx, p.cy, p.n, p.col, p.pw)).join('\n') + '\n';
  const pinDe = (n, k = 1) => todos.filter((p) => p.n === n)[k - 1] ?? (() => { throw new Error(`bloque ${titulo}: no hay pin ${n}`); })();
  return { svg: fondo + frente, fondo, frente, ...lados, pin: pinDe };
}

// Bobina de relé vertical desde (x, y0), n vueltas de radio 7, con sus patas y el núcleo a la derecha.
export function bobina(x, y0, n = 5) {
  const L = 14 * n;
  return `<path d="M${x} ${y0}${'a7 7 0 0 1 0 14'.repeat(n)}" fill="none" stroke="${C.muted}" stroke-width="2.2" stroke-linecap="round"/>\n` +
    cable(`M${x} ${y0 - 9}v9M${x} ${y0 + L}v9`, C.muted, 2) + '\n' +
    cable(`M${x + 14} ${y0 - 2}v${L + 4}M${x + 19} ${y0 - 2}v${L + 4}`, C.line, 1.5);
}

// Contacto inversor dibujado suelto (relé apagado: la hoja toca NC). Los tres cables salen de x = desde, a la altura
// yCOM, yNA, yNC; la hoja gira en (px, py) y los contactos están en la columna kx. hoja(y): x de la hoja a esa altura.
export function inversor({ desde, yCOM, yNA, yNC, px, py, kx }) {
  let s = cable(`M${desde} ${yCOM}H${px}V${py}M${desde} ${yNA}H${kx}M${desde} ${yNC}H${kx}`, RED.carga, 1.8) + '\n';
  s += cable(`M${px} ${py}L${kx} ${yNC}`, C.muted, 2.6) + '\n';
  s += punto(px, py, C.muted, 3.8) + '\n';
  for (const y of [yNA, yNC]) s += `<circle cx="${kx}" cy="${y}" r="3.6" fill="${C.surf}" stroke="${C.muted}" stroke-width="1.8"/>\n`;
  return { svg: s, hoja: (y) => px + (y - py) * (kx - px) / (yNC - py) };
}

// =============================================================================================== C · plano
export const sombra = (s) => `<g filter="url(#sombra)">${s}</g>`;
export const sombraCable = (s) => `<g filter="url(#sombra-cable)">${s}</g>`;

export function oscurecer(hex, k) {
  const n = parseInt(hex.slice(1), 16);
  const c = [n >> 16, (n >> 8) & 255, n & 255].map((v) => Math.round(v * (1 - k)));
  return '#' + c.map((v) => v.toString(16).padStart(2, '0')).join('');
}
// Color de un cable o una punta: 'rojo', 'negro', otro nombre de C o un color de RED. d = borde oscuro, hl = brillo.
const LEAD = { [C.rojo]: { d: C.danger, hl: 0.28 }, [C.pizarra]: { d: C.ink, hl: 0.16 } };
function lead(k) {
  const c = k === 'negro' ? C.pizarra : C[k] ?? k;
  return { c, ...(LEAD[c] ?? { d: oscurecer(c, 0.25), hl: 0.22 }) };
}

// Curva que sale vertical de (x1, y1) y llega vertical a (x2, y2); c1 y c2: cuánto baja (o sube, si es negativo) cada tirador.
export const curva = (x1, y1, x2, y2, c1, c2) => `M${x1} ${y1} C${x1} ${y1 + c1} ${x2} ${y2 + c2} ${x2} ${y2}`;

// Cable con volumen: borde oscuro, color y un brillo. Agrupá los cables (y sus puntas y fichas) en sombraCable().
export function cablePlano(d, color = 'rojo', w = 5) {
  const L = lead(color);
  return `<path d="${d}" fill="none" stroke="${L.d}" stroke-width="${w + 1.6}" stroke-linecap="round"/>` +
    `<path d="${d}" fill="none" stroke="${L.c}" stroke-width="${w}" stroke-linecap="round"/>` +
    `<path d="${d}" fill="none" stroke="${C.surf}" stroke-opacity="${L.hl}" stroke-width="1.3" stroke-linecap="round"/>`;
}

// Punta de prueba vertical. dir=+1: la punta mira arriba y el mango baja; dir=-1: al revés. { svg, x, y: donde sale el cable }.
export function punta(x, tipY, dir, color) {
  const L = lead(color);
  const y = (s) => r1(tipY + dir * s);
  const top = (a, b) => Math.min(y(a), y(b));
  const h = (a, b) => Math.abs(y(b) - y(a));
  let s = '';
  s += `<path d="M${x - 0.7} ${y(0)} L${x + 0.7} ${y(0)} L${x + 1.9} ${y(17)} L${x - 1.9} ${y(17)} Z" fill="${C.surf2}" stroke="${C.gris}" stroke-width="0.9" stroke-linejoin="round"/>`;
  s += `<rect x="${x - 6}" y="${top(21, 80)}" width="12" height="${h(21, 80)}" rx="6" fill="${L.c}"/>`;
  s += `<rect x="${x - 3.6}" y="${top(26, 54)}" width="2.2" height="${h(26, 54)}" rx="1.1" fill="${C.surf}" fill-opacity="${L.hl + 0.06}"/>`;
  for (const g of [60, 65, 70, 75]) s += `<line x1="${x - 4.5}" y1="${y(g)}" x2="${x + 4.5}" y2="${y(g)}" stroke="${L.d}" stroke-width="1.6" stroke-linecap="round"/>`;
  s += `<rect x="${x - 9}" y="${top(17, 22)}" width="18" height="${h(17, 22)}" rx="2.5" fill="${L.d}"/>`;
  s += `<path d="M${x - 4.8} ${y(80)} L${x + 4.8} ${y(80)} L${x + 3} ${y(92)} L${x - 3} ${y(92)} Z" fill="${L.d}"/>`;
  return { svg: s, x, y: y(91) };
}

// Ficha banana enchufada en un borne de frente: cabeza redonda y bota que cae `largo`.
export function ficha(x, y, color, largo) {
  const L = lead(color);
  return `<path d="M${x - 6} ${y} L${x + 6} ${y} L${x + 4.5} ${y + largo} Q${x} ${y + largo + 3} ${x - 4.5} ${y + largo} Z" fill="${L.d}"/>` +
    `<circle cx="${x}" cy="${y}" r="10.5" fill="${L.c}" stroke="${L.d}" stroke-width="1.2"/>` +
    `<circle cx="${x}" cy="${y}" r="6" fill="none" stroke="${C.surf}" stroke-opacity="${L.hl + 0.1}" stroke-width="1.5"/>`;
}

export function tornillo(x, y, ang = 45) {
  return `<circle cx="${x}" cy="${y}" r="8" fill="url(#metal)" stroke="${C.gris}" stroke-width="1"/>` +
    `<line x1="${x - 4.6}" y1="${y}" x2="${x + 4.6}" y2="${y}" stroke="${C.muted}" stroke-width="2" stroke-linecap="round" transform="rotate(${ang} ${x} ${y})"/>`;
}

// Rejilla de ventilación.
export function ranuras(x, y, filas, cols, w = 13, gx = 5, gy = 7) {
  let s = '';
  for (let i = 0; i < filas; i++) for (let j = 0; j < cols; j++)
    s += `<rect x="${x + j * (w + gx)}" y="${y + i * gy}" width="${w}" height="3.4" rx="1.7" fill="${C.borde}"/>`;
  return s;
}

export function led(x, y, col = C.verde) {
  return `<circle cx="${x}" cy="${y}" r="6" fill="${col}" fill-opacity="0.18"/>` +
    `<circle cx="${x}" cy="${y}" r="3.2" fill="${col}"/>` +
    `<circle cx="${x - 1}" cy="${y - 1}" r="1" fill="${C.surf}" fill-opacity="0.7"/>`;
}

// Preset de ajuste de 14 × 14 con la esquina en (ax, ay): cuerpo azul y ranura girada.
export function preset(ax, ay, fondo = C.azul, cara = C.surf) {
  return `<rect x="${ax}" y="${ay}" width="14" height="14" rx="3" fill="${fondo}"/><circle cx="${ax + 7}" cy="${ay + 7}" r="4.2" fill="${cara}"/>` +
    `<line x1="${ax + 4.5}" y1="${ay + 7}" x2="${ax + 9.5}" y2="${ay + 7}" stroke="${fondo}" stroke-width="1.6" transform="rotate(-30 ${ax + 7} ${ay + 7})"/>`;
}

// ---- para anotar: puntas de flecha, cotas y líneas de llamada
// Punta de flecha chica en (x, y) mirando hacia ang (grados; 0 = derecha, 90 = abajo), centrada en el punto.
export const flecha = (x, y, ang, col) =>
  `<path d="M6 0L-5 -4.5L-5 4.5Z" fill="${col}" transform="translate(${x} ${y}) rotate(${ang})"/>`;
// Punta de flecha de largo k con la punta en (x, y) mirando hacia ang; para cotas y flujos.
export const puntaFlecha = (x, y, ang, col, k = 8) => {
  const a = (ang * Math.PI) / 180, b = 0.42;
  const p = (s) => `${r1(x - k * Math.cos(a + s))} ${r1(y - k * Math.sin(a + s))}`;
  return `<path d="M${r1(x)} ${r1(y)} L${p(b)} L${p(-b)} Z" fill="${col}"/>`;
};
// Cota vertical entre y1 (arriba) e y2, con rayitas de extensión de k px a cada lado y flechas de largo k.
export function cotaV(x, y1, y2, col = C.acc, k = 7) {
  return `<path d="M${x} ${y1 + 2}V${y2 - 2}M${x - k} ${y1}h${2 * k}M${x - k} ${y2}h${2 * k}" stroke="${col}" stroke-width="1.6"/>` +
    puntaFlecha(x, y1, -90, col, k) + puntaFlecha(x, y2, 90, col, k);
}
// Cota horizontal entre x1 (izquierda) y x2, igual que cotaV.
export function cotaH(x1, x2, y, col = C.acc, k = 7) {
  return `<path d="M${x1 + 2} ${y}H${x2 - 2}M${x1} ${y - k}v${2 * k}M${x2} ${y - k}v${2 * k}" stroke="${col}" stroke-width="1.6"/>` +
    puntaFlecha(x1, y, 180, col, k) + puntaFlecha(x2, y, 0, col, k);
}
// Línea de llamada fina de una pieza (el punto, en x1 y1) a su rótulo; y2 omitido = horizontal.
export const llamada = (x1, y1, x2, y2 = y1) =>
  `<path d="M${x1} ${y1}L${x2} ${y2}" stroke="${C.line}" stroke-width="1"/><circle cx="${x1}" cy="${y1}" r="2.2" fill="${C.line}"/>`;
// Llamada en tinta, más marcada: va del rótulo (x1 y1) a la pieza, y el punto cae en x2 y2.
export const llamadaTinta = (x1, y1, x2, y2) =>
  `<path d="M${x1} ${y1} L${x2} ${y2}" stroke="${C.ink}" stroke-width="1.1"/><circle cx="${x2}" cy="${y2}" r="2.6" fill="${C.ink}"/>`;

// Panel gris de una mitad de la figura, con encabezado «CLAVE: título» y una línea de subtítulo opcional.
export function panel({ x, y, w, h, clave, titulo, sub }) {
  let s = `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="14" fill="${C.bg}" stroke="${C.claro}"/>`;
  if (titulo) s += `<text x="${x + 20}" y="${y + 30}" font-size="14" font-weight="700" fill="${C.ink}">${clave ? `<tspan fill="${C.acc}">${clave}</tspan> ` : ''}${titulo}</text>`;
  if (sub) s += `<text x="${x + 20}" y="${y + 48}" font-size="13" fill="${C.ink}">${sub}</text>`;
  return s;
}

// Caja de un aparato (con sombra): relleno 'chapa' (gris metálico) o 'blanco'.
export function caja(x, y, w, h, relleno = 'chapa') {
  return sombra(`<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="10" fill="${relleno === 'chapa' ? 'url(#chapa)' : C.surf}" stroke="${C.borde}" stroke-width="1.2"/>`);
}

// Fuente de alimentación cerrada: caja de chapa, nombre, LED y rejilla. compacta: letra más chica y rejilla abajo.
// ajuste: el preset azul de la tensión, abajo a la derecha. La bornera va aparte, con bornera().
export function fuente(x, y, { w, h, titulo, compacta = false, ajuste = false }) {
  let s = caja(x, y, w, h);
  if (compacta) {
    s += `<text x="${x + 12}" y="${y + 24}" font-size="14" font-weight="700" fill="${C.ink}">${titulo}</text>`;
    s += led(x + 18, y + 42) + ranuras(x + 10, y + h - 38, 3, 3, 12, 4, 8);
  } else {
    s += `<text x="${x + 16}" y="${y + 30}" font-size="15" font-weight="700" fill="${C.ink}">${titulo}</text>`;
    s += led(x + 22, y + 48) + ranuras(x + w - 88, y + 18, 4, 4, 14, 5, 8);
  }
  if (ajuste) s += preset(x + w - 32, y + h - 26);
  return s;
}

// Planta de costado en su maceta (sombra, borde y tierra), del piso hasta `copa`, con n pares de hojas. Dos tamaños:
// PLANTA.chica (camara-altura) y PLANTA.grande (sensores-en-la-sala). alto/boca/fondo: la maceta; a, b, dl: dónde
// arrancan las hojas, hasta dónde suben y cuánto se achican; ry: la hoja de la punta.
export const PLANTA = {
  chica: { alto: 50, boca: 26, fondo: 20, n: 4, a: 16, b: 36, dl: 4, ry: 10 },
  grande: { alto: 56, boca: 28, fondo: 21, n: 5, a: 18, b: 40, dl: 3.5, ry: 11 },
};
export function planta(x, piso, copa, p) {
  const top = piso - p.alto, n = p.n;
  let s = sombra(`<path d="M${x - p.boca} ${top} L${x + p.boca} ${top} L${x + p.fondo} ${piso} L${x - p.fondo} ${piso} Z" fill="${C.pizarra}"/>`);
  s += `<rect x="${x - (p.boca + 2)}" y="${top - 4}" width="${2 * (p.boca + 2)}" height="8" rx="2" fill="${C.ink}"/><rect x="${x - (p.boca - 3)}" y="${top + 4}" width="${2 * (p.boca - 3)}" height="6" fill="${C.warn}"/>`;
  s += `<path d="M${x} ${top + 4} V${copa + 6}" stroke="${C.verde}" stroke-width="3"/>`;
  for (let i = 0; i < n; i++) {
    const y = r1(top - p.a - (i * (top - p.b - copa)) / (n - 1)), l = 30 - i * p.dl;
    for (const lado of [-1, 1]) {
      const ex = r1(x + lado * l * 0.5);
      s += `<ellipse cx="${ex}" cy="${y}" rx="${r1(l * 0.55)}" ry="6" fill="${(i + (lado > 0)) % 2 ? C.verde : C.acc}" transform="rotate(${lado * -22} ${ex} ${y})"/>`;
    }
  }
  return s + `<ellipse cx="${x}" cy="${copa + 8}" rx="8" ry="${p.ry}" fill="${C.acc}"/>`;
}

// Bornera de tornillos: n bornes desde el centro (x, y), cada `paso`, en fila ('h') o columna ('v').
// celda: [ancho, alto] de cada borne; trazos: color del borde de cada borne; etiquetas (sólo 'h'): [[texto, color], …]
// arriba de cada borne. color: base y bornes (pizarra/ink, o p. ej. C.azul). { svg, fondo, frente, borne: [{x, y}] }.
export function bornera({ x, y, n = 2, paso = 30, dir = 'h', celda = [22, 22], trazos = [], etiquetas = [], color = C.pizarra, celdaColor }) {
  const [cw, ch] = celda, h = dir === 'h';
  const largo = h ? cw : ch, ext = largo / 2 + Math.round(largo * 0.3);
  const borne = Array.from({ length: n }, (_, i) => (h ? { x: x + i * paso, y } : { x, y: y + i * paso }));
  celdaColor ??= color === C.pizarra ? C.ink : oscurecer(color, 0.3);
  let fondo = '';
  etiquetas.forEach(([txt, col], i) => {
    fondo += `<text x="${borne[i].x}" y="${y - 19}" text-anchor="middle" font-size="11" font-weight="700" fill="${col}">${txt}</text>`;
  });
  fondo += h ? `<rect x="${x - ext}" y="${y - ch / 2 - 2}" width="${(n - 1) * paso + 2 * ext}" height="${ch + 4}" rx="6" fill="${color}"/>`
    : `<rect x="${x - cw / 2 - 2}" y="${y - ext}" width="${cw + 4}" height="${(n - 1) * paso + 2 * ext}" rx="6" fill="${color}"/>`;
  let frente = '';
  borne.forEach((b, i) => {
    const tr = trazos[i] ? ` stroke="${trazos[i]}" stroke-width="1.5"` : '';
    frente += `<rect x="${b.x - cw / 2}" y="${b.y - ch / 2}" width="${cw}" height="${ch}" rx="4" fill="${celdaColor}"${tr}/>` + tornillo(b.x, b.y);
  });
  return { svg: fondo + frente, fondo, frente, borne };
}

// Multímetro de frente, 140 × 236. sel: posición de la perilla (0 OFF, 1 V~, 2 V⎓, 3 Ω, 4 A⎓).
// { svg, borne: {A, COM, V}, salida: y donde arranca el cable bajo la ficha, ficha(borne, color) }.
const MW = 140, MH = 236;
const POS = [['OFF', -80], ['V~', -40], ['V⎓', 0], ['Ω', 40], ['A⎓', 80]];
const BORNES = [['A', 'A / mA', 30, C.naranja], ['COM', 'COM', 70, C.muted], ['V', 'V Ω', 110, C.rojo]];
export function multimetro(x, y, { lcd = '', modo, sel }) {
  let s = sombra(`<rect x="${x}" y="${y}" width="${MW}" height="${MH}" rx="20" fill="${C.acc}"/>`);
  s += `<rect x="${x + 1}" y="${y + 1}" width="${MW - 2}" height="${MH - 2}" rx="19" fill="none" stroke="${C.surf}" stroke-opacity="0.22"/>`;
  s += `<rect x="${x + 8}" y="${y + 8}" width="${MW - 16}" height="${MH - 16}" rx="13" fill="${C.pizarra}"/>`;
  s += `<rect x="${x + 16}" y="${y + 16}" width="108" height="46" rx="7" fill="${C.ink}"/>`;
  s += `<rect x="${x + 21}" y="${y + 21}" width="98" height="36" rx="4" fill="${C.accSoft}"/>`;
  s += `<path d="M${x + 21} ${y + 25} Q${x + 21} ${y + 21} ${x + 25} ${y + 21} L${x + 62} ${y + 21} L${x + 44} ${y + 57} L${x + 25} ${y + 57} Q${x + 21} ${y + 57} ${x + 21} ${y + 53} Z" fill="${C.surf}" fill-opacity="0.35"/>`;
  if (lcd) s += `<text x="${x + 70}" y="${y + 46}" text-anchor="middle" font-size="19" font-weight="600" fill="${C.ink}">${lcd}</text>`;
  s += `<rect x="${x + 16}" y="${y + 69}" width="20" height="11" rx="5.5" fill="${C.muted}"/>`;
  s += `<rect x="${x + 104}" y="${y + 69}" width="20" height="11" rx="5.5" fill="${C.muted}"/>`;
  s += `<rect x="${x + 41}" y="${y + 66}" width="58" height="17" rx="8.5" fill="${C.acc}"/>`;
  s += `<text x="${x + 70}" y="${y + 78.5}" text-anchor="middle" font-size="10.5" font-weight="600" fill="${C.surf}">${modo}</text>`;
  const cx = x + 70, cy = y + 142;
  s += `<circle cx="${cx}" cy="${cy}" r="35" fill="${C.ink}" fill-opacity="0.45"/>`;
  POS.forEach(([txt, a], i) => {
    const rad = (a * Math.PI) / 180, on = i === sel;
    s += `<circle cx="${r1(cx + 30 * Math.sin(rad))}" cy="${r1(cy - 30 * Math.cos(rad))}" r="${on ? 2.4 : 1.6}" fill="${on ? C.surf : C.gris}"/>`;
    s += `<text x="${r1(cx + 47 * Math.sin(rad))}" y="${r1(cy - 47 * Math.cos(rad) + 3.2)}" text-anchor="middle" font-size="${on ? 9.5 : 8.5}" font-weight="${on ? 700 : 500}" fill="${on ? C.surf : C.borde}">${txt}</text>`;
  });
  s += `<circle cx="${cx}" cy="${cy}" r="24" fill="${C.ink}" stroke="${C.muted}" stroke-width="2"/>`;
  s += `<g transform="rotate(${POS[sel][1]} ${cx} ${cy})"><rect x="${cx - 7}" y="${cy - 22}" width="14" height="44" rx="7" fill="${C.pizarra}" stroke="${C.muted}" stroke-width="1"/>` +
    `<line x1="${cx}" y1="${cy - 9}" x2="${cx}" y2="${cy - 18}" stroke="${C.surf}" stroke-width="3" stroke-linecap="round"/></g>`;
  const borne = {};
  for (const [k, txt, dx, col] of BORNES) {
    s += `<text x="${x + dx}" y="${y + 190}" text-anchor="middle" font-size="9" font-weight="600" fill="${C.claro}">${txt}</text>`;
    s += `<circle cx="${x + dx}" cy="${y + 206}" r="9" fill="${col}"/><circle cx="${x + dx}" cy="${y + 206}" r="5" fill="${C.ink}"/>`;
    borne[k] = { x: x + dx, y: y + 206 };
  }
  const salida = y + MH + 10;
  return { svg: s, borne, salida, ancho: MW, alto: MH, ficha: (k, color) => ficha(borne[k].x, borne[k].y, color, salida - borne[k].y) };
}

// Giro de un objeto de w × h cuya esquina (después de girar) queda en (x, y). rot: 0, 90 (horario), 180 o 270.
function girar(x, y, w, h, rot = 0) {
  const r = ((rot % 360) + 360) % 360;
  const tr = { 0: `translate(${x} ${y})`, 90: `translate(${x + h} ${y}) rotate(90)`, 180: `translate(${x + w} ${y + h}) rotate(180)`, 270: `translate(${x} ${y + w}) rotate(-90)` }[r];
  if (!tr) throw new Error('rot: 0, 90, 180 o 270');
  const p = (px, py) => (r === 0 ? { x: x + px, y: y + py } : r === 90 ? { x: x + h - py, y: y + px }
    : r === 180 ? { x: x + w - px, y: y + h - py } : { x: x + py, y: y + w - px });
  return { tr, p, ancho: r % 180 ? h : w, alto: r % 180 ? w : h };
}
// Busca 'GND' (el primero), 'GND:2' (el segundo) o un alias en una lista de pines [{n, …}].
function buscarPin(lista, nombre, alias = {}, quien = '') {
  const [n0, k = '1'] = String(nombre).split(':');
  const n = alias[n0] ?? n0;
  const p = lista.filter((q) => q.n === n)[Number(k) - 1];
  if (!p) throw new Error(`${quien}: no hay pin ${nombre}`);
  return p;
}
const serigrafia = (x, y, s, ancla = 'start', extra = '') =>
  `<text x="${x}" y="${y}" text-anchor="${ancla}" font-size="7.5" font-weight="600" fill="${C.claro}"${extra}>${s}</text>`;
const pad = (x, y) => `<circle cx="${x}" cy="${y}" r="4.6" fill="url(#metal)" stroke="${C.gris}" stroke-width="0.8"/><circle cx="${x}" cy="${y}" r="1.7" fill="${C.ink}"/>`;
const postes = (x, y, n, paso = 14) => `<rect x="${x - 7}" y="${y - 7}" width="14" height="${n * paso}" rx="2" fill="${C.ink}"/>` +
  Array.from({ length: n }, (_, i) => `<rect x="${x - 2.5}" y="${y + i * paso - 2.5}" width="5" height="5" fill="url(#metal)"/>`).join('');

// Devkit ESP32 WROOM-32 de 30 pines (tipo DOIT DevKit V1, el de los PINOUT de Nodos/), visto de arriba: antena arriba,
// USB abajo. Pines por serigrafía (D23, TX2, VIN…), por GPIO (GPIO16 → RX2) o 'GND:2' (el de la derecha).
// marcar: { 'RX2': color, … } anilla esos pines. rot gira la placa entera (90: USB a la izquierda).
// { svg, ancho, alto, pin(n), usb, en, boot, puente (CP2102), regulador, modulo, antena }.
export const DEVKIT30 = {
  izq: ['EN', 'VP', 'VN', 'D34', 'D35', 'D32', 'D33', 'D25', 'D26', 'D27', 'D14', 'D12', 'D13', 'GND', 'VIN'],
  der: ['D23', 'D22', 'TX0', 'RX0', 'D21', 'D19', 'D18', 'D5', 'TX2', 'RX2', 'D4', 'D2', 'D15', 'GND', '3V3'],
};
const ALIAS_GPIO = { GPIO36: 'VP', GPIO39: 'VN', GPIO1: 'TX0', GPIO3: 'RX0', GPIO17: 'TX2', GPIO16: 'RX2', '5V': 'VIN' };
for (const n of [...DEVKIT30.izq, ...DEVKIT30.der]) if (/^D\d+$/.test(n)) ALIAS_GPIO['GPIO' + n.slice(1)] = n;
export function devkit(x, y, { rot = 0, marcar = {} } = {}) {
  const W = 168, H = 326, g = girar(x, y, W, H, rot);
  const pines = [
    ...DEVKIT30.izq.map((n, i) => ({ n, lx: 12, ly: 70 + 14 * i, lado: 'izq' })),
    ...DEVKIT30.der.map((n, i) => ({ n, lx: 156, ly: 70 + 14 * i, lado: 'der' })),
  ];
  const marcados = new Map(Object.entries(marcar).map(([k, col]) => [buscarPin(pines, k, ALIAS_GPIO, 'devkit'), col]));
  let s = `<rect x="0" y="0" width="${W}" height="${H - 4}" rx="9" fill="${C.pizarra}"/>`;
  s += `<rect x="1" y="1" width="${W - 2}" height="${H - 6}" rx="8" fill="none" stroke="${C.surf}" stroke-opacity="0.12"/>`;
  // módulo WROOM: placa con la antena arriba y la tapa de metal
  s += `<rect x="40" y="8" width="88" height="142" rx="3" fill="${C.ink}"/>`;
  s += `<path d="M50 34V16h8v18h8V16h8v18h8V16h8v18h8V16h8v18h6" fill="none" stroke="${C.borde}" stroke-width="1.6" stroke-opacity="0.7"/>`;
  s += `<rect x="43" y="42" width="82" height="104" rx="4" fill="url(#metal)" stroke="${C.borde}"/>`;
  s += `<text x="84" y="94" text-anchor="middle" font-size="12" font-weight="700" fill="${C.muted}">ESP32</text>`;
  s += `<text x="84" y="107" text-anchor="middle" font-size="8" font-weight="600" fill="${C.muted}">WROOM-32</text>`;
  // regulador, chip USB-serie y LEDs
  s += `<rect x="55" y="166" width="16" height="5" fill="${C.gris}"/><rect x="52" y="171" width="22" height="13" rx="1.5" fill="${C.ink}"/>`;
  s += `<rect x="72" y="214" width="24" height="24" rx="2" fill="${C.ink}"/><circle cx="76.5" cy="218.5" r="1.3" fill="${C.gris}"/>`;
  s += `<rect x="108" y="250" width="7" height="4.5" rx="1" fill="${C.rojo}"/><rect x="108" y="260" width="7" height="4.5" rx="1" fill="${C.azul}"/>`;
  // botones EN y BOOT, y el USB que asoma abajo
  for (const [bx, txt] of [[26, 'EN'], [124, 'BOOT']]) {
    s += `<rect x="${bx}" y="284" width="18" height="18" rx="2" fill="url(#metal)" stroke="${C.gris}" stroke-width="0.8"/><circle cx="${bx + 9}" cy="293" r="5" fill="${C.ink}"/>`;
    s += serigrafia(bx + 9, 313, txt, 'middle');
  }
  s += `<rect x="64" y="298" width="40" height="28" rx="3" fill="url(#metal)" stroke="${C.gris}"/><rect x="71" y="316" width="26" height="5" rx="1.5" fill="${C.muted}"/>`;
  // pines con su serigrafía
  for (const p of pines) {
    const col = marcados.get(p);
    s += pad(p.lx, p.ly);
    if (col) s += `<circle cx="${p.lx}" cy="${p.ly}" r="7.4" fill="none" stroke="${C.surf}" stroke-width="4"/><circle cx="${p.lx}" cy="${p.ly}" r="7.4" fill="none" stroke="${col}" stroke-width="2.2"/>`;
    const tx = p.lado === 'izq' ? p.lx + 9 + (col ? 2 : 0) : p.lx - 9 - (col ? 2 : 0);
    const st = col ? ` style="fill:${C.surf};font-size:8.5px"` : '';
    s += serigrafia(tx, p.ly + 2.7, p.n, p.lado === 'izq' ? 'start' : 'end', st);
  }
  const pt = (px, py) => g.p(px, py);
  return {
    svg: `<g transform="${g.tr}">${s}</g>`, ancho: g.ancho, alto: g.alto,
    pin: (n) => { const p = buscarPin(pines, n, ALIAS_GPIO, 'devkit'); return pt(p.lx, p.ly); },
    usb: pt(84, 318), en: pt(35, 293), boot: pt(133, 293), puente: pt(84, 226), regulador: pt(63, 177), modulo: pt(84, 94), antena: pt(84, 24),
  };
}

// Módulo de relés de disparo en bajo, con opto y jumper JD-VCC, visto de arriba. Un canal por fila; en el borde
// izquierdo la tira de entrada (GND, IN1…INn, VCC) y debajo la del jumper (JD-VCC, VCC, GND); a la derecha una bornera
// por canal (NC, COM, NA: el COM al medio, como en el módulo). jumper: true = puesto. pin('IN1'), pin('VCC:2') (el del jumper),
// borne('NA', 1). { svg, ancho, alto, pin(n), borne(n, canal), rele(canal) }.
export function moduloReles(x, y, { canales = 1, jumper = false, rot = 0 } = {}) {
  const W = 250, RH = 80, P = 14;
  const ent = ['GND', ...Array.from({ length: canales }, (_, i) => `IN${i + 1}`), 'VCC'].map((n, i) => ({ n, lx: 14, ly: 25 + i * P }));
  const yJ = ent.at(-1).ly + 2 * P;
  const jum = ['JD-VCC', 'VCC', 'GND'].map((n, i) => ({ n, lx: 14, ly: yJ + i * P }));
  const pines = [...ent, ...jum];
  const H = Math.max(16 + canales * RH + 16, jum.at(-1).ly + 7 + 18);
  const g = girar(x, y, W, H, rot);
  let s = `<rect x="0" y="0" width="${W}" height="${H}" rx="8" fill="${C.pizarra}"/>`;
  s += `<rect x="1" y="1" width="${W - 2}" height="${H - 2}" rx="7" fill="none" stroke="${C.surf}" stroke-opacity="0.12"/>`;
  s += postes(14, ent[0].ly, ent.length) + postes(14, jum[0].ly, jum.length);
  for (const p of pines) s += serigrafia(26, p.ly + 2.7, p.n);
  if (jumper) s += `<rect x="6" y="${jum[0].ly - 6}" width="16" height="${P + 12}" rx="2.5" fill="${C.ink}" stroke="${C.borde}" stroke-width="1.2"/><rect x="9" y="${jum[0].ly - 3}" width="3" height="${P + 6}" rx="1.5" fill="${C.surf}" fill-opacity="0.18"/>`;
  const bornes = [], reles = [];
  for (let c = 0; c < canales; c++) {
    const ry = 16 + c * RH;
    // opto, LED y relé
    s += `<rect x="62" y="${ry + 18}" width="16" height="20" rx="2" fill="${C.ink}"/>`;
    for (const dy of [4, 12]) s += `<rect x="58" y="${ry + 18 + dy}" width="4" height="2.5" fill="${C.borde}"/><rect x="78" y="${ry + 18 + dy}" width="4" height="2.5" fill="${C.borde}"/>`;
    s += `<rect x="64" y="${ry + 48}" width="8" height="5" rx="1" fill="${C.rojo}" fill-opacity="0.6"/>`;
    s += serigrafia(68, ry + 64, `IN${c + 1}`, 'middle');
    s += `<rect x="92" y="${ry + 10}" width="100" height="60" rx="5" fill="${C.azul}"/>`;
    s += `<rect x="96" y="${ry + 14}" width="92" height="52" rx="3" fill="none" stroke="${C.surf}" stroke-opacity="0.25"/>`;
    for (let k = 0; k < 3; k++) s += `<rect x="106" y="${ry + 28 + k * 9}" width="${[60, 46, 52][k]}" height="3" rx="1.5" fill="${C.surf}" fill-opacity="0.4"/>`;
    reles.push({ x: 142, y: ry + 40 });
    const b = bornera({ x: W - 16, y: ry + 18, n: 3, paso: 22, dir: 'v', celda: [22, 20], color: C.azul });
    s += b.svg;
    ['NC', 'COM', t('NA', 'NO')].forEach((txt, k) => { s += serigrafia(W - 32, b.borne[k].y + 2.7, txt, 'end'); });
    ['NC', 'COM', 'NA'].forEach((n, k) => bornes.push({ n, canal: c + 1, lx: b.borne[k].x, ly: b.borne[k].y }));
  }
  return {
    svg: `<g transform="${g.tr}">${s}</g>`, ancho: g.ancho, alto: g.alto,
    pin: (n) => { const p = buscarPin(pines, n, {}, 'moduloReles'); return g.p(p.lx, p.ly); },
    borne: (n, canal = 1) => { const b = bornes.find((q) => q.n === n && q.canal === canal); if (!b) throw new Error(`moduloReles: no hay borne ${n}${canal}`); return g.p(b.lx, b.ly); },
    rele: (canal = 1) => g.p(reles[canal - 1].x, reles[canal - 1].y),
  };
}
