// Canopilot · motor de las webs de nodo. tools/webs.py lo inserta en cada fuente, después de const NODO.
// La página trae sus datos en NODO y su prosa en <main id="guia">. El motor arma la barra, el índice, el panel de la
// placa y la vista de problemas; dibuja la placa en SVG, de frente o del lado de las soldaduras; expande {{clave}} a
// referencias de pin que siguen a la placa elegida, y guarda en este navegador lo tildado.
//
// NODO = {
//   id, nombre, placas: ['d38', 'c3', 'd30', 's3w', 's3w6'] (de la más común a la menos; la primera es la de fábrica),
//   noEntra: {placa: por qué}, tokens: {nombre: texto},
//   rasgos: ['usb', 'wifi', 'eth', 'master', '5v', 'devkit', 'reles', 'salidas'] (eligen los problemas comunes; puede
//           ir por placa, {d: […], ws: […]}),
//   redes: {clave: {n: nombre, c: color}}, con color rojo, naranja, gris, azul, violeta, turquesa, verde, rosa, ocre o cafe,
//   pines: {clave: {g: gpio | [gpios] | borne | {d30, d38, d, c3, cam, s3w, s3w6, ws: …}, p: '5v' | '3v3' | 'gnd' | 'vcc' | 'vin',
//                   r: red, corto, t, va, nota, falla, placas}}, en el orden en que los muestra la tabla de pines,
//   conex: [{id, t, r, fig, figOpc, cols, intro, filas: [[id, desde, va a, nota, claves]], pie, mas, placas}],
//   materiales: [{g, items: [[id, cantidad, texto, nota, opcional, placas]]}],
//   banco: [{id, t, hacer, bien, si, ver, placas}], grabar: [{t, p, cmd, bien, mas, placas}],
//   ajustes: [[clave, valor, para qué, placas]], tarjetas: [{ch, k, g, que, meta: [], suelto, placas}],
//   fallas: [[falla, qué hace, cómo se ve, claves, placas]], problemas: [{id, e, s, p, c: [[causa, arreglo]], mas, placas}],
//   pendiente: [[texto, estado, placas]]
// }
// placas (en cualquier lista o pin) = sólo con esas placas o familias (d, c3, ws). Un borne de una placa con relés es un
// texto ('k1.com', 'di1'…, ver BORNES), no un número: se muestra por su serigrafía y no tiene GPIO.
// Cualquier texto puede ser {d: …, c3: …, ws: …} si cambia con la placa, y llevar {{clave}} (pin), {{#clave}} (sólo el
// número) o {{@token}}. En la prosa, data-placa="c3", "d", "ws" o "s3w6" muestra un bloque sólo con esa placa o familia.
// Idiomas: castellano e inglés, y cambiar recarga la página. Un texto de NODO va como {es: …, en: …}, adentro o afuera
// del de la placa. En la prosa, el contenido de cada bloque va en <span lang="es"> y <span lang="en">, y el CSS
// muestra el del idioma de la página; alt, title y aria-label en inglés van en data-alt-en, data-title-en y
// data-aria-label-en, y la imagen en inglés en data-src-en (la pone tools/webs.py si hay un .en.svg). Los textos del
// motor van con L('…', '…'). tools/webs.py --check avisa si falta el inglés.
const CP = (() => {
'use strict';
const N = NODO, doc = document, raiz = doc.documentElement;
const $ = (s, r = doc) => r.querySelector(s);
const $$ = (s, r = doc) => Array.from(r.querySelectorAll(s));
const esc = s => String(s == null ? '' : s).replace(/[&<>"]/g, c => ({'&': '&amp;', '<': '&lt;', '>': '&gt;', '"': '&quot;'})[c]);
const sinTildes = s => String(s).normalize('NFD').replace(/[̀-ͯ]/g, '').toLowerCase();
const sinEtiquetas = s => String(s).replace(/<[^>]*>/g, ' ');
function h(tag, props, ...hijos) {
  const e = doc.createElement(tag);
  for (const [k, v] of Object.entries(props || {})) {
    if (v == null || v === false) continue;
    if (k === 'class') e.className = v;
    else if (k === 'html') e.innerHTML = v;
    else if (k === 'text') e.textContent = v;
    else if (k.startsWith('on')) e.addEventListener(k.slice(2), v);
    else e.setAttribute(k, v === true ? '' : v);
  }
  for (const c of hijos.flat(9)) if (c != null && c !== false) e.append(c);
  return e;
}

// ------------------------------------------------------------------------------------------------- almacenamiento
// Todo lo guardado vive en este navegador; sin almacenamiento (modo privado) la página anda igual.
const LS = {
  get(k, d) { try { const v = localStorage.getItem('cp-web:' + k); return v == null ? d : JSON.parse(v); } catch { return d; } },
  set(k, v) { try { localStorage.setItem('cp-web:' + k, JSON.stringify(v)); } catch { /* sin almacenamiento */ } },
  del(k) { try { localStorage.removeItem('cp-web:' + k); } catch { /* sin almacenamiento */ } },
};
const LN = {get: (k, d) => LS.get(N.id + ':' + k, d), set: (k, v) => LS.set(N.id + ':' + k, v), del: k => LS.del(N.id + ':' + k)};
// El idioma lo pone la cabecera de la página (tools/webs.py) antes de dibujar: lo elegido o, la primera vez, el del navegador.
const IDIOMA = raiz.lang === 'en' ? 'en' : 'es';
const L = (es, en) => IDIOMA === 'en' ? en : es;

// ---------------------------------------------------------------------------------------------------------- placas
// Pines de cada lado, de arriba hacia abajo, vistos de frente con la antena (o el USB del C3) arriba: [serigrafía, gpio
// o '5v' | '3v3' | 'gnd' | 'en' | 'vcc']. El orden cambia entre clones: la página lo dice al lado del dibujo.
const PLACAS = {
  d30: {n: {es: 'Devkit 30 pines', en: '30-pin devkit'}, fam: 'd', forma: 'devkit', chip: 'esp32', mod: ['ESP32', 'WROOM-32'], bot: ['EN', 'BOOT'],
    L: [['EN', 'en'], ['VP', 36], ['VN', 39], ['D34', 34], ['D35', 35], ['D32', 32], ['D33', 33], ['D25', 25], ['D26', 26],
      ['D27', 27], ['D14', 14], ['D12', 12], ['D13', 13], ['GND', 'gnd'], ['VIN', '5v']],
    R: [['D23', 23], ['D22', 22], ['TX0', 1], ['RX0', 3], ['D21', 21], ['D19', 19], ['D18', 18], ['D5', 5], ['TX2', 17],
      ['RX2', 16], ['D4', 4], ['D2', 2], ['D15', 15], ['GND', 'gnd'], ['3V3', '3v3']]},
  d38: {n: {es: 'DevKitC 38 pines', en: '38-pin DevKitC'}, fam: 'd', forma: 'devkit', chip: 'esp32', mod: ['ESP32', 'WROOM-32'], bot: ['EN', 'BOOT'],
    L: [['3V3', '3v3'], ['EN', 'en'], ['VP', 36], ['VN', 39], ['34', 34], ['35', 35], ['32', 32], ['33', 33], ['25', 25],
      ['26', 26], ['27', 27], ['14', 14], ['12', 12], ['GND', 'gnd'], ['13', 13], ['D2', 9], ['D3', 10], ['CMD', 11], ['5V', '5v']],
    R: [['GND', 'gnd'], ['23', 23], ['22', 22], ['TX', 1], ['RX', 3], ['21', 21], ['GND', 'gnd'], ['19', 19], ['18', 18], ['5', 5],
      ['17', 17], ['16', 16], ['4', 4], ['0', 0], ['2', 2], ['15', 15], ['D1', 8], ['D0', 7], ['CLK', 6]]},
  c3: {n: 'ESP32-C3 SuperMini', fam: 'c3', forma: 'c3', chip: 'c3', bot: ['BOOT', 'RST'],
    L: [['5V', '5v'], ['GND', 'gnd'], ['3V3', '3v3'], ['4', 4], ['3', 3], ['2', 2], ['1', 1], ['0', 0]],
    R: [['5', 5], ['6', 6], ['7', 7], ['8', 8], ['9', 9], ['10', 10], ['20', 20], ['21', 21]]},
  cam: {n: 'ESP32-CAM AI-Thinker', fam: 'cam', forma: 'cam', chip: 'cam',
    L: [['5V', '5v'], ['GND', 'gnd'], ['IO12', 12], ['IO13', 13], ['IO15', 15], ['IO14', 14], ['IO2', 2], ['IO4', 4]],
    R: [['3V3', '3v3'], ['IO16', 16], ['IO0', 0], ['GND', 'gnd'], ['VCC', 'vcc'], ['U0R', 3], ['U0T', 1], ['GND', 'gnd']]},
  // Waveshare (forma ws): placas con relés y borneras, dibujadas paradas, giradas 90° a la derecha: los relés del borde
  // de arriba quedan a la derecha y las borneras del borde de abajo, a la izquierda. Cada pin trae [serigrafía, valor, y,
  // tipo, distancia a su borde]; el tipo es borne (de tornillo), pin (de un conector) o rele (un canal: 3 bornes).
  // geo: [ancho, alto]; deco: [qué, x1, y1, x2, y2, texto, lado del rótulo ('izq' o a la derecha)], con x desde el borde
  // izquierdo (el de las borneras).
  s3w: {n: 'Waveshare ESP32-S3-ETH-8DI-8RO', fam: 'ws', forma: 'ws', chip: 's3', geo: [320, 542], orient: ['RJ45 · USB', 'RS485'],
    L: [['COM', 'dicom', 205, 'borne'], ['DGND', 'dgnd', 225.7, 'borne'], ['DI1', 'di1', 246.4, 'borne'], ['DI2', 'di2', 267.1, 'borne'],
      ['DI3', 'di3', 287.8, 'borne'], ['DI4', 'di4', 308.5, 'borne'], ['DI5', 'di5', 329.2, 'borne'], ['DI6', 'di6', 349.9, 'borne'],
      ['DI7', 'di7', 370.6, 'borne'], ['DI8', 'di8', 391.3, 'borne'], ['+ 7-36 V', 'vin', 412, 'borne'], ['− 7-36 V', 'gnd', 432.7, 'borne'],
      ['A+', 'a485', 457, 'borne'], ['B−', 'b485', 477.7, 'borne'], ['PE', 'pe', 498.4, 'borne'],
      ['G (pin 19)', 'gh', 244.1, 'pin', 62], ['GPIO1 (pin 23)', 1, 263.9, 'pin', 62]],
    R: [1, 2, 3, 4, 5, 6, 7, 8].map(n => ['CH' + n, 'k' + n, 79 + (n - 1) * 55.9, 'rele']),
    deco: [['modulo', 50, 16, 112, 80, 'ESP32-S3'], ['sma', -14, 54, 8, 68, 'ANT'], ['rj45', -10, 88, 52, 148, 'RJ45'],
      ['usb', -8, 156, 20, 172, 'USB'], ['boton', 132, 18, 148, 34, 'RESET'], ['boton', 26, 176, 42, 192, 'BOOT', 'izq'],
      ['header', 62, 155.4, 74, 9.86, 14], ['silk', 80, 150, 0, 0, '2×14'], ['zumbador', 125, 265, 13, 0, ''],
      ['reles', 0, 0, 0, 0, ''], ['silk', 150, 520, 0, 0, '8DI-8RO']],
    atras: [['tf', 20, 20, 80, 70, 'TF'], ['chip', 130, 240, 170, 280, 'W5500'], ['chip', 150, 300, 180, 330, 'TCA9554']]},
  s3w6: {n: 'Waveshare ESP32-S3-Relay-6CH', fam: 'ws', forma: 'ws', chip: 's3', geo: [334, 540], orient: [L('Antena', 'Antenna'), 'RS485'],
    L: [['+ 7-36 V', 'vin', 338, 'borne'], ['− 7-36 V', 'gnd', 362, 'borne'], ['A+', 'a485', 395, 'borne'], ['B−', 'b485', 414, 'borne'],
      ['G', 'pe', 433, 'borne'], ['3V3 (H1)', '3v3', 238.5, 'pin', 66], ['GND (H1)', 'gh', 259, 'pin', 66],
      ['IO5 (H1)', 5, 269.3, 'pin', 66], ['IO4 (H1)', 4, 279.5, 'pin', 66]],
    R: [1, 2, 3, 4, 5, 6].map(n => ['CH' + n, 'k' + n, 128.5 + (n - 1) * 55.8, 'rele']),
    deco: [['modulo', 66, 56, 136, 110, 'ESP32-S3'], ['sma', -14, 106, 8, 120, 'ANT'], ['boton', 30, 146, 46, 162, 'BOOT', 'izq'],
      ['boton', 30, 174, 46, 190, 'RESET', 'izq'], ['usb', -8, 240, 20, 258, 'USB'], ['header', 66, 136, 0, 10.25, 20],
      ['header', 119, 136, 0, 10.25, 20], ['silk', 92, 128, 0, 0, 'H1'], ['silk', 145, 128, 0, 0, 'H2'], ['reles', 0, 0, 0, 0, ''],
      ['silk', 167, 520, 0, 0, 'Relay-6CH']],
    atras: []},
};
const GEOM = {devkit: {paso: 24, ancho: 184, arriba: 64, abajo: 62, pad: 13}, c3: {paso: 27, ancho: 146, arriba: 76, abajo: 60, pad: 13},
  cam: {paso: 27, ancho: 178, arriba: 46, abajo: 46, pad: 13}, ws: {pad: 0}};
// Distancia del pad a su borde en la forma ws, por tipo, y lo que sobresale cada uno (para la línea guía).
const WS_DX = {borne: 12, pin: 62, rele: 12}, WS_R = {borne: 12, pin: 7, rele: 0, pad: 9.8};
// Pines que piden cuidado, por chip: [letra, por qué].
const ARRANQUE = L('pin de arranque: ', 'strapping pin: ');
const ESP32 = {0: ['A', ARRANQUE + L('a GND al encender entra en modo descarga (es el botón BOOT)', 'tied to GND at power-up it enters download mode (it is the BOOT button)')],
  2: ['A', ARRANQUE + L('tiene que quedar bajo o al aire para grabar', 'must stay low or floating to flash')],
  5: ['A', ARRANQUE + L('su nivel al encender cambia cómo arranca', 'its level at power-up changes how it boots')],
  12: ['A', ARRANQUE + L('decide el voltaje de la flash; en alto al encender, la placa no arranca', 'sets the flash voltage; high at power-up, the board does not boot')],
  15: ['A', ARRANQUE + L('en bajo al encender calla el log de arranque', 'low at power-up silences the boot log')],
  1: ['S', L('TX del puerto serie de la USB: lo usan el log y la grabación', 'TX of the USB serial port: used by the log and by flashing')],
  3: ['S', L('RX del puerto serie de la USB: lo usan el log y la grabación', 'RX of the USB serial port: used by the log and by flashing')],
  14: ['!', L('saca pulsos al arrancar: no sirve para un relé', 'pulses at boot: no good for a relay')],
  16: ['P', L('libre en un WROOM-32; en un WROVER es de la PSRAM', 'free on a WROOM-32; on a WROVER it belongs to the PSRAM')],
  17: ['P', L('libre en un WROOM-32; en un WROVER es de la PSRAM', 'free on a WROOM-32; on a WROVER it belongs to the PSRAM')]};
for (const g of [6, 7, 8, 9, 10, 11]) ESP32[g] = ['F', L('conectado a la flash interna: no se usa', 'wired to the internal flash: do not use')];
for (const g of [34, 35, 36, 39]) ESP32[g] = ['E', L('sólo entrada y sin pull-up interno', 'input only, no internal pull-up')];
const ESPECIALES = {esp32: ESP32,
  cam: Object.assign({}, ESP32, {16: ['P', L('lo usa la PSRAM de la placa', 'used by the board PSRAM')],
    4: ['!', L('también prende el LED de flash de la placa', 'also turns on the board flash LED')]}),
  c3: {2: ['A', ARRANQUE + L('nivel al encender', 'level at power-up')],
    8: ['A', ARRANQUE + L('en la SuperMini también maneja el LED azul', 'on the SuperMini it also drives the blue LED')],
    9: ['A', ARRANQUE + L('es el botón BOOT', 'it is the BOOT button')], 18: ['U', L('USB nativo (D−)', 'native USB (D−)')],
    19: ['U', L('USB nativo (D+)', 'native USB (D+)')], 20: ['S', L('RX del UART0', 'UART0 RX')], 21: ['S', L('TX del UART0', 'UART0 TX')]},
  s3: {0: ['A', ARRANQUE + L('es el botón BOOT', 'it is the BOOT button')], 3: ['A', ARRANQUE + L('nivel al encender', 'level at power-up')],
    45: ['A', ARRANQUE + L('nivel al encender', 'level at power-up')], 46: ['A', ARRANQUE + L('nivel al encender', 'level at power-up')],
    19: ['U', L('USB nativo (D−)', 'native USB (D−)')], 20: ['U', L('USB nativo (D+)', 'native USB (D+)')],
    43: ['S', L('TX del UART0', 'UART0 TX')], 44: ['S', L('RX del UART0', 'UART0 RX')]}};
const TIPO_PIN = {en: L('reset (EN): a GND reinicia la placa', 'reset (EN): to GND restarts the board'),
  vin: L('entrada de 7 a 36 V de la placa', '7 to 36 V board input'),
  vcc: L('salida de 3,3 o 5 V según un puente de la placa: no alimentar por acá', '3.3 or 5 V output set by a board jumper: do not power through it'),
  '5v': L('entrada de 5 V', '5 V input'), '3v3': L('salida de 3,3 V del regulador de la placa', '3.3 V output of the board regulator'), gnd: L('masa', 'ground'), gh: L('masa del conector', 'header ground')};

// ------------------------------------------------------------------------------------------------------------ estado
const placasNodo = (N.placas || ['d38']).filter(p => PLACAS[p]);
const S = {
  placa: [LN.get('placa'), LS.get('placa')].find(p => placasNodo.includes(p)) || placasNodo[0],
  lado: LS.get('lado') === 'atras' ? 'atras' : 'frente',
  rot: LS.get('rot') === 180 ? 180 : 0,
  tema: ['claro', 'oscuro'].includes(LS.get('tema')) ? LS.get('tema') : 'auto',
  esp: LS.get('esp') === true,
  sel: null, hover: null, vista: 'guia', etapa: 'todas', busca: '',
};
const LISTAS = {hecho: new Set(LN.get('hecho', [])), mat: new Set(LN.get('mat', [])), banco: new Set(LN.get('banco', []))};
const W = {};    // widgets: nombre -> función(elemento)
const montados = [];    // [elemento, renderizador] para volver a dibujar al cambiar de placa
function aplicarTema() {
  if (S.tema === 'auto') delete raiz.dataset.theme; else raiz.dataset.theme = S.tema === 'oscuro' ? 'dark' : 'light';
}
aplicarTema();

// ---------------------------------------------------------------------------------------------- texto y referencias
const pl = () => PLACAS[S.placa];
const T = v => {   // {es, en} elige idioma; {d, c3, …} elige placa; se pueden anidar
  while (v != null && typeof v === 'object' && !Array.isArray(v)) v = 'es' in v ? v[IDIOMA] ?? v.es : v[S.placa] ?? v[pl().fam] ?? v.d;
  return v ?? '';
};
// placas: lista de placas o familias; sin lista, vale para todas.
const valeEn = (placas, placa) => !placas || placas.includes(placa) || placas.includes(PLACAS[placa].fam);
const vale = placas => valeEn(placas, S.placa);
const rasgos = () => [].concat(T(N.rasgos) || []);
function gpio(k, placa = S.placa) {
  const p = N.pines[k];
  if (!p || p.g == null || !valeEn(p.placas, placa)) return null;
  return typeof p.g === 'object' && !Array.isArray(p.g) ? (p.g[placa] ?? p.g[PLACAS[placa].fam] ?? null) : p.g;
}
// Pines de la placa que corresponden a una clave: [[lado, índice, serigrafía]].
function fisicos(k, placa = S.placa) {
  const p = N.pines[k], P0 = PLACAS[placa];
  if (!p || !valeEn(p.placas, placa)) return [];
  const gs = [].concat(gpio(k, placa) ?? []), out = [];
  for (const lado of ['L', 'R']) P0[lado].forEach(([nm, v], i) => { if (p.p ? v === p.p : gs.includes(v)) out.push([lado, i, nm]); });
  return out;
}
// Un borne (texto) se nombra por su serigrafía; un GPIO, por su número.
const esBorne = g => [].concat(g ?? []).some(x => typeof x === 'string');
function nombre(k, placa = S.placa) {
  const p = N.pines[k];
  if (!p) return k;
  if (p.p) { const f = fisicos(k, placa)[0]; return f ? f[2] : p.p.toUpperCase(); }
  const g = gpio(k, placa);
  if (g == null) return '—';
  if (esBorne(g)) return [...new Set(fisicos(k, placa).map(f => f[2]))].join(' · ') || '—';
  return 'GPIO' + [].concat(g).join(', ');
}
function numero(k) { const g = gpio(k); return g == null || esBorne(g) ? nombre(k) : [].concat(g).join(', '); }
const colorDe = k => (N.redes[(N.pines[k] || {}).r] || {}).c || 'gris';
function claveFisica(v) {
  for (const [k, p] of Object.entries(N.pines)) {
    if (!vale(p.placas)) continue;
    if (p.p ? p.p === v : [].concat(gpio(k) ?? []).includes(v)) return k;
  }
  return null;
}
const TOK = /\{\{([#@]?)([\w-]+)\}\}/g;
function fmt(v) {
  return String(T(v)).replace(TOK, (m, t, k) => {
    if (t === '@') return N.tokens && k in N.tokens ? `<span data-tok="${k}">${T(N.tokens[k])}</span>` : m;
    if (!N.pines[k]) return m;
    return `<span class="ref" data-k="${k}" data-ref="${t}${k}" style="--c:var(--n-${colorDe(k)})">${esc(t === '#' ? numero(k) : nombre(k))}</span>`;
  });
}
function refrescar(r = doc) {
  for (const e of $$('[data-ref]', r)) { const x = e.dataset.ref; e.textContent = x[0] === '#' ? numero(x.slice(1)) : nombre(x); }
  for (const e of $$('[data-tok]', r)) e.innerHTML = T(N.tokens[e.dataset.tok]);
  for (const e of $$('[data-placa]', r)) e.hidden = !e.dataset.placa.split(/\s+/).some(p => p === S.placa || p === pl().fam);
}
// {{clave}} en la prosa de la página: cada texto que lo tenga pasa a HTML con referencias.
function expandir(r) {
  const tw = doc.createTreeWalker(r, NodeFilter.SHOW_TEXT, {acceptNode: n =>
    n.nodeValue.includes('{{') && !n.parentElement.closest('script,style,textarea') ? NodeFilter.FILTER_ACCEPT : NodeFilter.FILTER_SKIP});
  const nodos = [];
  while (tw.nextNode()) nodos.push(tw.currentNode);
  for (const n of nodos) { const t = doc.createElement('template'); t.innerHTML = fmt(esc(n.nodeValue)); n.replaceWith(t.content); }
}

// --------------------------------------------------------------------------------------------------------- íconos
const svgI = (d, w = 18) => `<svg width="${w}" height="${w}" viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round" aria-hidden="true">${d}</svg>`;
const ICO = {
  logo: '<svg width="26" height="26" viewBox="0 0 24 24" aria-hidden="true"><rect width="24" height="24" rx="7" fill="var(--accent)"/><g style="color:var(--on-accent)" fill="none" stroke="currentColor" stroke-linecap="round" stroke-linejoin="round" transform="translate(1.2 1.3) scale(.9)"><path d="M17.66 6.84A8 8 0 1 0 17.66 18.16" stroke-width="2.2"/><path d="M6.77 14.2a2.62 1.7 0 0 1 5.23 0a2.62 1.7 0 0 1 5.23 0A5.5 5.5 0 0 1 6.77 14.2Z" fill="currentColor" stroke="none"/><path d="M7.4 10.2h1.8l2.8 1.9 2.8-1.9h1.8" stroke-width="1.7"/><path d="M10.6 1.2h2.8L12 2.9Z" fill="currentColor" stroke="none"/></g></svg>',
  menu: svgI('<path d="M4 7h16M4 12h16M4 17h16"/>'),
  invertir: svgI('<path d="M12 3v18"/><path d="M8 7 4 12l4 5"/><path d="M16 7l4 5-4 5"/>'),
  girar: svgI('<path d="M20 12a8 8 0 1 1-2.34-5.66"/><path d="M20 4v5h-5"/>', 16),
  tema: svgI('<circle cx="12" cy="12" r="8"/><path d="M12 4a8 8 0 0 0 0 16Z" fill="currentColor"/>'),
  imprimir: svgI('<path d="M7 9V4h10v5"/><rect x="4" y="9" width="16" height="7" rx="2"/><path d="M7 14h10v6H7z"/>'),
  buscar: svgI('<circle cx="11" cy="11" r="6.5"/><path d="m20 20-4.2-4.2"/>', 19),
  placa: svgI('<rect x="6" y="3" width="12" height="18" rx="2"/><path d="M3 7h3M3 11h3M3 15h3M18 7h3M18 11h3M18 15h3"/>', 17),
  cerrar: svgI('<path d="M6 6l12 12M18 6 6 18"/>'),
  ajustes: svgI('<path d="M4 7h9M17 7h3M4 17h3M11 17h9"/><circle cx="15" cy="7" r="2"/><circle cx="9" cy="17" r="2"/>'),
};

// ------------------------------------------------------------------------------------------------- dibujo de la placa
// Los colores de las piezas son los de C en tools/diagramas/estilo.mjs (--c-* de base.css), sin hex sueltos.
const DEFS = `<defs>
<linearGradient id="cp-metal" x1="0" y1="0" x2="0" y2="1"><stop offset="0" style="stop-color:var(--c-surf2)"/><stop offset="1" style="stop-color:var(--c-borde)"/></linearGradient>
<radialGradient id="cp-sold" cx=".36" cy=".34" r=".72"><stop offset="0" style="stop-color:var(--c-surf)"/><stop offset=".55" style="stop-color:var(--c-borde)"/><stop offset="1" style="stop-color:var(--c-gris)"/></radialGradient>
</defs>`;
let lienzoTexto;
function anchoTexto(s) {
  try {
    lienzoTexto = lienzoTexto || doc.createElement('canvas').getContext('2d');
    lienzoTexto.font = `600 11.5px ${getComputedStyle(doc.body).fontFamily}`;
    return lienzoTexto.measureText(s).width;
  } catch { return s.length * 6.8; }
}
// Hecho = todas las filas de cableado de esa clave tildadas, sin contar los grupos opcionales si hay otros.
function hechoClave(k) {
  const fs = filasDe(k), obl = fs.filter(f => !f[1].op), ids = (obl.length ? obl : fs).map(f => f[0]);
  return ids.length > 0 && ids.every(id => LISTAS.hecho.has(id));
}
function svgPlaca(o = {}) {
  const placa = o.placa || S.placa, P0 = PLACAS[placa], G = GEOM[P0.forma], ws = P0.forma === 'ws';
  const atras = (o.lado || S.lado) === 'atras', rot = (o.rot ?? S.rot) === 180, esp = o.esp ?? S.esp;
  const n = Math.max(P0.L.length, P0.R.length), BW = ws ? P0.geo[0] : G.ancho, xp = BW / 2 - G.pad;
  const BH = ws ? P0.geo[1] : G.arriba + (n - 1) * G.paso + G.abajo;
  const tr = (x, y) => { if (atras) x = -x; if (rot) { x = -x; y = BH - y; } return [x, y]; };
  const r = (x1, y1, x2, y2, a) => {
    const [p, q] = tr(x1, y1), [u, v] = tr(x2, y2);
    return `<rect x="${Math.min(p, u)}" y="${Math.min(q, v)}" width="${Math.abs(u - p)}" height="${Math.abs(v - q)}" ${a}/>`;
  };
  const t = (x, y, s, a) => { const [p, q] = tr(x, y); return `<text x="${p}" y="${q}" ${a}>${esc(s)}</text>`; };
  // Rótulo centrado en el alto de (x, y), y rótulo al costado de una pieza (izq: del lado de x1). Con la placa espejada
  // (dorso o 180°) el costado cambia de anclaje, para no caer encima de la pieza.
  const tc = (x, y, s, a) => { const [p, q] = tr(x, y); return `<text x="${p}" y="${q + 3}" ${a}>${esc(s)}</text>`; };
  const tl = (x, y, s, izq = false) => tc(x, y, s, `class="silk-c"${izq !== (atras !== rot) ? ' text-anchor="end"' : ''}`);
  const c = (x, y, rr, a) => { const [p, q] = tr(x, y); return `<circle cx="${p}" cy="${q}" r="${rr}" ${a}/>`; };
  const camino = (pts, a) => `<path d="${pts.map(([x, y], i) => { const [p, q] = tr(x, y); return (i ? 'L' : 'M') + p.toFixed(1) + ' ' + q.toFixed(1); }).join(' ')}" ${a}/>`;
  const LBL = 136, M = 15, vx = -(BW / 2 + M + LBL), vw = BW + 2 * (M + LBL);
  let s = `<svg class="placa${o.clase ? ' ' + o.clase : ''}" viewBox="${vx} -36 ${vw} ${BH + 74}" role="img" aria-label="${esc(T(P0.n) + (atras ? L(', vista del lado de las soldaduras', ', solder side view') : L(', vista de frente', ', front view')))}">`;
  s += r(-BW / 2, 0, BW / 2, BH, `class="pcb${atras ? ' atras' : ''}" rx="8"`);
  const fan = (x1, y1, x2, y2, txt) => r(x1, y1, x2, y2, 'class="fantasma" rx="3"') + (txt ? tc((x1 + x2) / 2, (y1 + y2) / 2, txt, 'class="fantasma-t" text-anchor="middle"') : '');
  if (P0.forma === 'devkit') {
    const mt = 6, ma = 46, mb = G.arriba + 8.6 * G.paso, mx = 37, my = (ma + mb) / 2;
    if (!atras) {
      s += r(-mx, mt, mx, ma, 'class="antena" rx="3"');
      const pts = [[-29, ma - 9]];
      for (let x = -29, i = 0; x < 29; x += 5.8, i++) pts.push([x, i % 2 ? ma - 9 : mt + 9], [x + 5.8, i % 2 ? ma - 9 : mt + 9]);
      s += camino(pts, 'class="meandro"');
      s += r(-mx, ma, mx, mb, 'class="modulo" rx="2"');
      s += t(0, my - 6, P0.mod[0], 'class="mod-t" text-anchor="middle"') + t(0, my + 6, P0.mod[1], 'class="mod-t" text-anchor="middle"');
      s += t(0, my + 20, 'Espressif', 'class="mod-t chico" text-anchor="middle"');
      s += r(-34, BH - 156, -12, BH - 140, 'class="chip" rx="1.5"') + r(-12, BH - 128, 12, BH - 104, 'class="chip" rx="2"');
      s += r(-62, BH - 40, -46, BH - 26, 'class="boton-p" rx="2"') + c(-54, BH - 33, 3.6, 'class="boton-c"');
      s += r(46, BH - 40, 62, BH - 26, 'class="boton-p" rx="2"') + c(54, BH - 33, 3.6, 'class="boton-c"');
      s += t(-54, BH - 13, P0.bot[0], 'class="silk-c" text-anchor="middle"') + t(54, BH - 13, P0.bot[1], 'class="silk-c" text-anchor="middle"');
      s += r(-17, BH - 26, 17, BH + 6, 'class="usb" rx="2"');
    } else {
      s += r(-mx, mt, mx, mb, 'class="fantasma" rx="3"') + t(0, my - 5, L('Módulo', 'Module'), 'class="fantasma-t" text-anchor="middle"') + t(0, my + 8, L('Del otro lado', 'Other side'), 'class="fantasma-t" text-anchor="middle"');
      s += fan(-17, BH - 26, 17, BH + 6, '') + fan(-62, BH - 40, -46, BH - 26, '') + fan(46, BH - 40, 62, BH - 26, '');
      s += t(-54, BH - 13, P0.bot[0], 'class="fantasma-t" text-anchor="middle"') + t(54, BH - 13, P0.bot[1], 'class="fantasma-t" text-anchor="middle"');
    }
    s += t(0, -16, L('Antena', 'Antenna'), 'class="orient" text-anchor="middle"') + t(0, BH + 28, 'USB', 'class="orient" text-anchor="middle"');
  } else if (P0.forma === 'c3') {
    const cy = G.arriba + 3.5 * G.paso;
    if (!atras) {
      s += r(-19, -8, 19, 16, 'class="usb" rx="5"');
      s += r(-56, 24, -40, 38, 'class="boton-p" rx="2"') + c(-48, 31, 3.4, 'class="boton-c"') + t(-48, 52, P0.bot[0], 'class="silk-c" text-anchor="middle"');
      s += r(40, 24, 56, 38, 'class="boton-p" rx="2"') + c(48, 31, 3.4, 'class="boton-c"') + t(48, 52, P0.bot[1], 'class="silk-c" text-anchor="middle"');
      s += r(-19, cy - 19, 19, cy + 19, 'class="chip" rx="2"') + t(0, cy + 3, 'C3', 'class="silk-c" text-anchor="middle"');
      s += r(-24, BH - 34, 24, BH - 16, 'class="chip" rx="1"') + t(0, BH - 22, L('Antena', 'Antenna'), 'class="silk-c" text-anchor="middle"');
    } else {
      s += fan(-19, -8, 19, 16, '') + fan(-19, cy - 19, 19, cy + 19, 'Chip') + fan(-24, BH - 34, 24, BH - 16, '');
      s += t(-48, 52, P0.bot[0], 'class="fantasma-t" text-anchor="middle"') + t(48, 52, P0.bot[1], 'class="fantasma-t" text-anchor="middle"');
    }
    s += t(0, -20, 'USB-C', 'class="orient" text-anchor="middle"') + t(0, BH + 28, L('Antena', 'Antenna'), 'class="orient" text-anchor="middle"');
  } else if (P0.forma === 'cam') {
    if (!atras) {
      s += r(-35, 10, 35, BH - 12, 'class="modulo" rx="2"') + t(0, BH - 26, 'ESP32-S', 'class="mod-t" text-anchor="middle"');
      s += c(0, 118, 25, 'class="lente"') + c(0, 118, 11, 'class="lente2"') + t(0, 160, 'OV2640', 'class="mod-t chico" text-anchor="middle"');
    } else {
      s += r(-34, 26, 34, 118, 'class="modulo" rx="3"') + t(0, 76, 'microSD', 'class="mod-t" text-anchor="middle"');
      s += fan(-30, 140, 30, 200, L('Cámara · del otro lado', 'Camera · other side'));
    }
  } else if (ws) s += decoWs(P0, BW, atras, {r, t, c, fan, tc, tl});
  if (ws) s += t(0, -16, P0.orient[0], 'class="orient" text-anchor="middle"') + t(0, BH + 28, P0.orient[1], 'class="orient" text-anchor="middle"');
  // pines: dónde va cada pad y dónde su rótulo; en la forma ws los rótulos de un lado se separan si se pisan
  const pads = [];
  for (const lado of ['L', 'R']) P0[lado].forEach(([nm, v, y, tipo = 'pad', dx], i) => {
    const x = ws ? (lado === 'L' ? 1 : -1) * (dx ?? WS_DX[tipo]) + (lado === 'L' ? -BW / 2 : BW / 2) : lado === 'L' ? -xp : xp;
    const [X, Y] = tr(x, ws ? y : G.arriba + i * G.paso), k = claveFisica(v);
    pads.push({lado, i, nm, v, tipo, X, Y, Yl: Y, k});
  });
  for (const izq of [true, false]) {
    const con = pads.filter(q => q.k && (q.X < 0) === izq).sort((a, b) => a.Y - b.Y);
    for (let j = 1; j < con.length; j++) con[j].Yl = Math.max(con[j].Yl, con[j - 1].Yl + 23);
  }
  const alto = ws ? 19 : G.paso;
  for (const {lado, i, nm, v, tipo, X, Y, Yl, k} of pads) {
    const izq = X < 0, p = k && N.pines[k], col = k ? colorDe(k) : 'gris', sg = izq ? -1 : 1;
    const dk = k || `pin:${lado}${i}`, e = typeof v === 'number' ? (ESPECIALES[P0.chip] || {})[v] : null;
    const corto = p ? T(p.corto) || nombre(k) : '';
    const w = p ? Math.min(LBL, anchoTexto(corto) + 20) : 0, borde = izq ? -(BW / 2 + M) : BW / 2 + M;
    const x1 = izq ? (p ? borde - w - 6 : X - 13) : X - 50, x2 = izq ? X + 50 : (p ? borde + w + 6 : X + 13);
    s += `<g class="pin${p ? '' : ' libre'}${p && hechoClave(k) ? ' hecho' : ''}" data-k="${dk}" style="--c:var(--n-${col});--cb:var(--nb-${col})" tabindex="0" role="button" aria-label="${esc(nm + (p ? ': ' + sinEtiquetas(T(p.t)) : ''))}">`;
    s += `<rect class="hit" x="${x1}" y="${Y - alto / 2 + 1}" width="${x2 - x1}" height="${alto - 2}" rx="5"/>`;
    if (p) {
      const x0 = izq ? borde - w : borde, ra = tipo === 'rele' ? 13 : WS_R[tipo];
      if (Yl !== Y) s += `<rect class="hit" x="${izq ? x0 - 6 : x0}" y="${Yl - 10.5}" width="${w + 6}" height="21" rx="5"/>`;
      s += Yl === Y ? `<line class="guia" x1="${X + sg * ra}" y1="${Y}" x2="${borde}" y2="${Y}"/>`
        : `<path class="guia" fill="none" d="M${X + sg * ra} ${Y} H${borde - sg * 14} L${borde} ${Yl}"/>`;
      s += `<rect class="pill" x="${x0}" y="${Yl - 10.5}" width="${w}" height="21" rx="10.5"/>`;
      s += `<text class="pill-t" x="${x0 + w / 2}" y="${Yl + 4}" text-anchor="middle">${esc(corto)}</text>`;
      if (hechoClave(k)) s += `<text class="tilde" x="${izq ? x0 - 9 : x0 + w + 9}" y="${Yl + 4}" text-anchor="middle">✓</text>`;
      s += tipo === 'rele' ? `<rect class="anillo" x="${X - 13}" y="${Y - 31}" width="26" height="62" rx="6"/>`
        : `<circle class="anillo" cx="${X}" cy="${Y}" r="${WS_R[tipo]}"/>`;
    }
    if (tipo === 'pad') s += atras ? `<circle class="pad sold" cx="${X}" cy="${Y}" r="7"/><circle cx="${X}" cy="${Y}" r="1.8" style="fill:var(--c-muted)"/>`
      : `<circle class="pad" cx="${X}" cy="${Y}" r="6.6"/><circle class="agujero" cx="${X}" cy="${Y}" r="2.7"/>`;
    else if (tipo === 'pin') s += atras ? `<circle class="pad sold" cx="${X}" cy="${Y}" r="4.2"/>`
      : `<rect class="pad" x="${X - 4.2}" y="${Y - 4.2}" width="8.4" height="8.4" rx="1"/><circle class="agujero" cx="${X}" cy="${Y}" r="1.8"/>`;
    else for (const dy of tipo === 'rele' ? [-18.6, 0, 18.6] : [0]) s += borneWs(X, Y + dy, atras);
    if (tipo !== 'pin') {
      const sx = X - sg * (tipo === 'pad' ? 12.5 : 16);
      s += `<text class="silk" x="${sx}" y="${Y + 3.7}" text-anchor="${izq ? 'start' : 'end'}">${esc(nm)}</text>`;
    }
    if (esp && e) {
      const bx = izq ? -(BW / 2) - 7 : BW / 2 + 7;
      s += `<circle class="esp-m" cx="${bx}" cy="${Y}" r="6.2"/><text class="esp-t" x="${bx}" y="${Y + 3}" text-anchor="middle">${e[0]}</text>`;
    }
    s += '</g>';
  }
  return s + '</svg>';
}
// Un borne de tornillo; del lado de las soldaduras, sus dos patas.
function borneWs(X, Y, atras) {
  if (atras) return `<circle class="pad sold" cx="${X}" cy="${Y}" r="4.5"/>`;
  return `<rect class="borne" x="${X - 9}" y="${Y - 9}" width="18" height="18" rx="2"/><circle class="tornillo" cx="${X}" cy="${Y}" r="5.6"/>` +
    `<path class="ranura" d="M${X - 3.6} ${Y + 3.6}L${X + 3.6} ${Y - 3.6}"/>`;
}
// Lo que no es pin en una placa ws: módulo, conectores, botones, relés, conector de pines.
function decoWs(P0, BW, atras, {r, t, c, fan, tc, tl}) {
  const x = v => v - BW / 2;
  let s = '';
  if (atras) {
    for (const [, x1, y1, x2, y2, txt] of P0.deco.filter(d => ['modulo', 'rj45', 'usb', 'sma'].includes(d[0])))
      s += fan(x(x1), y1, x(x2), y2, txt);
    for (const [q, x1, y1, x2, y2, txt] of P0.atras) s += r(x(x1), y1, x(x2), y2, `class="${q === 'tf' ? 'usb' : 'chip'}" rx="2"`) +
      tc(x((x1 + x2) / 2), (y1 + y2) / 2, txt, `class="${q === 'tf' ? 'mod-t' : 'silk-c'}" text-anchor="middle"`);
    return s;
  }
  for (const [q, x1, y1, x2, y2, txt, lado] of P0.deco) {
    const ym = (y1 + y2) / 2;
    if (q === 'modulo') s += r(x(x1), y1, x(x2), y2, 'class="modulo" rx="2"') + tc(x((x1 + x2) / 2), ym, txt, 'class="mod-t" text-anchor="middle"');
    else if (q === 'sma') s += r(x(x1), y1, x(x2), y2, 'class="usb" rx="2"') + tl(x(x2) + 6, ym, txt);
    else if (q === 'rj45') s += r(x(x1), y1, x(x2), y2, 'class="usb" rx="2"') + r(x(x1 + 8), y1 + 12, x(x2 - 14), y2 - 12, 'class="chip" rx="1"') +
      tl(x(x2) + 4, ym, txt);
    else if (q === 'usb') s += r(x(x1), y1, x(x2), y2, 'class="usb" rx="3"') + tl(x(x2) + 4, ym, txt);
    else if (q === 'boton') s += r(x(x1), y1, x(x2), y2, 'class="boton-p" rx="2"') + c(x((x1 + x2) / 2), ym, 3.6, 'class="boton-c"') +
      (lado === 'izq' ? tl(x(x1) - 3, ym, txt, true) : tl(x(x2) + 4, ym, txt));
    else if (q === 'zumbador') s += c(x(x1), y1, x2, 'class="chip"') + c(x(x1), y1, 2.5, 'class="agujero"');   // x2: radio
    else if (q === 'silk') s += t(x(x1), y1, txt, 'class="silk-c" text-anchor="middle"');
    else if (q === 'header') {   // [x de la primera fila, y del pin 1, x de la segunda fila (0: una sola), paso, pines]
      for (const fx of [x1, x2].filter(Boolean)) for (let i = 0; i < txt; i++)
        s += r(x(fx) - 4.2, y1 + i * y2 - 4.2, x(fx) + 4.2, y1 + i * y2 + 4.2, 'class="pad hd" rx="1"');
    } else if (q === 'reles') for (const [, , y] of P0.R) s += r(x(BW - 120), y - 24, x(BW - 52), y + 24, 'class="rele" rx="3"') +
      tc(x(BW - 86), y, 'HLS8L', 'class="rele-t" text-anchor="middle"');
  }
  return s;
}

// ------------------------------------------------------------------------------------------- figuras de componentes
// Las que tienen patas se dan vuelta con la placa: vistas de abajo, quedan espejadas como en la perfboard.
const FIG = {};
const figLado = (l, frente) => l === 'atras' ? L('Visto de abajo · soldaduras', 'Seen from below · solder side')
  : frente ? L('Visto de frente', 'Seen from the front') : L('Visto de arriba', 'Seen from above');
function patita(k, extra = '') {
  if (!k) return `<g${extra}>`;
  return `<g data-k="${k}" style="--c:var(--n-${colorDe(k.split(/\s+/)[0])})"${extra}>`;
}
FIG.dip = (o, lado) => {   // o: {patas: 6 | 4, nombres: [...], claves: [...], titulo}
  const n = o.patas || 6, mitad = n / 2, paso = 28, bh = mitad * paso + 14, bw = 70, atr = lado === 'atras';
  const W0 = 330, H0 = bh + 64, cx = W0 / 2, top = 34;
  let s = `<svg class="comp" viewBox="0 0 ${W0} ${H0}" width="${W0}" role="img" aria-label="${esc((T(o.titulo) || 'DIP') + ' · ' + figLado(lado))}">`;
  s += `<rect class="cuerpo-c" x="${cx - bw / 2}" y="${top}" width="${bw}" height="${bh}" rx="5"/>`;
  s += `<path d="M${cx - 9} ${top} a9 9 0 0 0 18 0" style="fill:var(--c-pizarra)"/>`;
  s += `<text class="tn" x="${cx}" y="${top + bh / 2 + 4}" text-anchor="middle">${esc(T(o.titulo))}</text>`;
  for (let i = 0; i < n; i++) {
    const izqLog = i < mitad, fila = izqLog ? i : n - 1 - i;
    const izq = atr ? !izqLog : izqLog, y = top + 7 + paso / 2 + fila * paso;
    const xb = izq ? cx - bw / 2 : cx + bw / 2, xe = izq ? xb - 18 : xb + 18;
    s += patita(o.claves && o.claves[i]);
    s += `<line class="pata" x1="${xb}" y1="${y}" x2="${xe}" y2="${y}"/><rect class="pad-c${atr ? ' sold' : ''}" x="${xe - 5}" y="${y - 5}" width="10" height="10" rx="${atr ? 5 : 2}"/>`;
    s += `<text class="tn" x="${izq ? xb + 9 : xb - 9}" y="${y + 3.5}" text-anchor="${izq ? 'start' : 'end'}">${i + 1}</text>`;
    s += `<text class="tl" x="${izq ? xe - 10 : xe + 10}" y="${y + 4}" text-anchor="${izq ? 'end' : 'start'}">${esc(T(o.nombres[i]))}</text></g>`;
    if (i === 0) s += `<circle cx="${izq ? xb + 11 : xb - 11}" cy="${top + 10}" r="3" style="fill:var(--c-claro)"/>`;
  }
  return s + `<text class="tm" x="${cx}" y="${H0 - 8}" text-anchor="middle">${L('Muesca y punto = pata 1', 'Notch and dot = pin 1')}</text></svg>`;
};
FIG.dht = (o, lado) => {   // DHT de 4 patas: mirando la rejilla con las patas abajo, 1 VCC, 2 DATA, 3 NC, 4 GND
  const atr = lado === 'atras', nombres = ['VCC', 'DATA', 'NC', 'GND'], W0 = 230, cx = W0 / 2, bw = 120, bh = 92, top = 12, paso = 36;
  let s = `<svg class="comp" viewBox="0 0 ${W0} ${top + bh + 86}" width="${W0}" role="img" aria-label="DHT · ${figLado(lado, true)}">`;
  s += `<rect x="${cx - bw / 2}" y="${top}" width="${bw}" height="${bh}" rx="6" style="fill:var(${atr ? '--c-surf2' : '--c-surf'});stroke:var(--c-borde)"/>`;
  if (!atr) for (let r = 0; r < 5; r++) for (let q = 0; q < 6; q++) s += `<rect x="${cx - 46 + q * 16}" y="${top + 10 + r * 14}" width="10" height="8" rx="2" style="fill:var(--c-claro)"/>`;
  else s += `<text x="${cx}" y="${top + bh / 2 + 4}" text-anchor="middle" class="tm" style="fill:var(--c-muted)">${L('Dorso', 'Back')}</text>`;
  for (let i = 0; i < 4; i++) {
    const pos = atr ? 3 - i : i, x = cx - 1.5 * paso + pos * paso;
    s += patita(o.claves && o.claves[i]);
    s += `<line class="pata" x1="${x}" y1="${top + bh}" x2="${x}" y2="${top + bh + 30}"/>`;
    s += `<text class="tm" x="${x}" y="${top + bh + 46}" text-anchor="middle">${i + 1}</text><text class="tl" x="${x}" y="${top + bh + 62}" text-anchor="middle">${nombres[i]}</text></g>`;
  }
  return s + '</svg>';
};
FIG.bss138 = (o, lado) => {   // módulo BSS138 de 4 canales, el diseño más común: HV arriba, LV abajo
  const atr = lado === 'atras', arriba = ['HV1', 'HV2', 'HV', 'GND', 'HV3', 'HV4'], abajo = ['LV1', 'LV2', 'LV', 'GND', 'LV3', 'LV4'];
  const W0 = 280, cx = W0 / 2, paso = 34, bw = 6 * paso + 8, top = 30, bh = 92;
  let s = `<svg class="comp" viewBox="0 0 ${W0} ${top + bh + 40}" width="${W0}" role="img" aria-label="${L('Módulo BSS138', 'BSS138 module')} · ${figLado(lado)}">`;
  s += `<rect x="${cx - bw / 2}" y="${top}" width="${bw}" height="${bh}" rx="6" style="fill:var(--c-pizarra)"/>`;
  s += `<text class="tn" x="${cx}" y="${top + bh / 2 + 4}" text-anchor="middle">BSS138 ×4</text>`;
  const fila = (nombres, y, ty) => nombres.forEach((nm, i) => {
    const pos = atr ? 5 - i : i, x = cx - 2.5 * paso + pos * paso;
    s += patita(o.claves && o.claves[nm]);
    s += `<circle class="pad-c${atr ? ' sold' : ''}" cx="${x}" cy="${y}" r="7"/><circle cx="${x}" cy="${y}" r="2.6" style="fill:var(--c-ink)"/>`;
    s += `<text class="tl" x="${x}" y="${ty}" text-anchor="middle">${nm}</text></g>`;
  });
  fila(arriba, top + 16, top - 8);
  fila(abajo, top + bh - 16, top + bh + 20);
  return s + '</svg>';
};
FIG.reles = o => {   // esquema de alimentación del módulo de relés de disparo en bajo: jumper JD-VCC afuera
  const W0 = 380, n = o.n || 8, k = o.claves || {};
  let s = `<svg class="comp" viewBox="0 0 ${W0} 236" width="${W0}" role="img" aria-label="${L(`Módulo de ${n} relés: alimentación y jumper JD-VCC`, `${n}-relay module: power and JD-VCC jumper`)}">`;
  s += `<rect x="150" y="16" width="214" height="204" rx="8" style="fill:var(--c-pizarra)"/>`;
  s += `<text class="tn" x="257" y="36" text-anchor="middle">${L(`Módulo de ${n} relés`, `${n}-relay module`)}</text>`;
  const pin = (y, nm, desde, kk, color) => {
    s += patita(kk);
    s += `<line x1="96" y1="${y}" x2="150" y2="${y}" stroke="${color}" stroke-width="2.4"/><circle class="pad-c" cx="164" cy="${y}" r="6"/>`;
    s += `<text class="tn" x="176" y="${y + 4}">${nm}</text><text class="tl" x="90" y="${y + 4}" text-anchor="end">${desde}</text></g>`;
  };
  pin(64, 'VCC', '3V3', k.vcc, 'var(--n-naranja)');
  pin(90, 'IN1…IN' + n, 'GPIO', k.in, 'var(--n-verde)');
  pin(116, 'GND', 'GND', k.gnd, 'var(--n-gris)');
  pin(170, 'JD-VCC', L('5 V central', 'central 5 V'), k.jd, 'var(--n-rojo)');
  s += `<rect x="232" y="146" width="20" height="38" rx="4" fill="none" style="stroke:var(--c-dia)" stroke-width="1.6" stroke-dasharray="4 3"/>`;
  s += `<path d="M234 150l16 30M250 150l-16 30" stroke="var(--danger)" stroke-width="2.6"/>`;
  s += `<text class="tn" x="262" y="160">Jumper</text><text class="tn" x="262" y="174">JD-VCC</text><text class="tn" x="262" y="188" style="fill:var(--c-dia)">${L('Sacado', 'Removed')}</text>`;
  // contacto en reposo: la lámina de COM apoyada en NC
  s += `<path d="M318 54v20M318 74l17 36M336 113v14M300 113v14" style="stroke:var(--c-claro)" stroke-width="2" fill="none" stroke-linecap="round"/>`;
  s += `<circle cx="318" cy="54" r="3" style="fill:var(--c-claro)"/><circle cx="318" cy="74" r="2.4" style="fill:var(--c-claro)"/><circle cx="336" cy="112" r="2.6" fill="none" style="stroke:var(--c-claro)" stroke-width="1.6"/><circle cx="300" cy="112" r="2.6" fill="none" style="stroke:var(--c-claro)" stroke-width="1.6"/>`;
  s += `<text class="tn" x="326" y="58">COM</text><text class="tn" x="300" y="142" text-anchor="middle">${L('NA', 'NO')}</text><text class="tn" x="336" y="142" text-anchor="middle">NC</text>`;
  return s + '</svg>';
};
FIG.divisor = o => {   // divisor del riel de 5 V: R1 arriba, R2 abajo, punto medio al ADC
  const r1 = T(o.r1), r2 = T(o.r2), k = o.clave;
  let s = `<svg class="comp" viewBox="0 0 260 210" width="260" role="img" aria-label="${L('Divisor del riel', 'Rail divider')}">`;
  const res = (y, txt) => `<rect x="70" y="${y}" width="20" height="44" rx="3" style="fill:var(--c-surf);stroke:var(--c-ink)" stroke-width="1.6"/><text class="tl" x="100" y="${y + 26}">${esc(txt)}</text>`;
  s += `<text class="tl" x="80" y="16" text-anchor="middle" style="fill:var(--n-rojo);font-weight:700">+5 V (${esc(T(o.v5 || 'VIN'))})</text>`;
  s += `<line x1="80" y1="22" x2="80" y2="40" stroke="var(--n-rojo)" stroke-width="2"/>` + res(40, r1);
  s += `<line x1="80" y1="84" x2="80" y2="120" stroke="var(--n-turquesa)" stroke-width="2"/><circle cx="80" cy="102" r="3.5" fill="var(--n-turquesa)"/>`;
  s += patita(k) + `<line x1="80" y1="102" x2="160" y2="102" stroke="var(--n-turquesa)" stroke-width="2"/><text class="tl" x="166" y="106" style="font-weight:700">${esc(T(o.adc))}</text></g>`;
  s += res(120, r2) + `<line x1="80" y1="164" x2="80" y2="182" stroke="var(--n-gris)" stroke-width="2"/><path d="M66 182h28M71 188h18M76 194h8" stroke="var(--n-gris)" stroke-width="2"/>`;
  return s + `<text class="tm" x="166" y="122">${esc(T(o.ve))}</text></svg>`;
};
const FIG_GIRA = new Set(['dip', 'dht', 'bss138']);
function figura(id, opc = {}) {
  const f = h('figure', {class: 'fig', 'data-fig': id});
  f._opc = opc;
  dibujarFigura(f);
  return f;
}
function dibujarFigura(f) {
  const id = f.dataset.fig;
  if (!FIG[id]) return;
  if (!f._opc) { f.classList.add('fig'); try { f._opc = JSON.parse(f.dataset.opc || '{}'); } catch { f._opc = {}; } }
  const o = f._opc;
  f.innerHTML = (FIG_GIRA.has(id) ? `<span class="lado">${figLado(S.lado, id === 'dht')}</span>` : '') + FIG[id](o, S.lado) + (o.pie ? `<figcaption>${fmt(o.pie)}</figcaption>` : '');
}

// -------------------------------------------------------------------------------------------------- renderizadores
const R = {};
function filasDe(k) {
  const out = [];
  for (const g of gruposConex()) for (const f of g.filas) if ((f[4] || '').split(/\s+/).includes(k)) out.push([f[0], g, f]);
  return out;
}
function casilla(lista, id, etiqueta) {
  const i = h('input', {type: 'checkbox', 'data-lista': lista, 'data-id': id, 'aria-label': etiqueta || L('Hecho', 'Done')});
  i.checked = LISTAS[lista].has(id);
  return i;
}
function barraProgreso(lista, total, texto) {
  return h('div', {class: 'progreso', 'data-barra': lista, 'data-total': total, 'data-texto': texto},
    h('span', {class: 'barrita'}, h('i')), h('span', {class: 'cuenta'}),
    h('button', {type: 'button', text: L('Destildar todo', 'Untick all'), onclick: () => {
      if (!confirm(L('¿Destildar toda esta lista? Se borra sólo en este navegador.', 'Untick this whole list? It is cleared only in this browser.'))) return;
      LISTAS[lista].clear(); LN.set(lista, []); sincronizar(); progreso();
    }}));
}
const itemsMat = g => g.items.filter(it => vale(it[5]));
const gruposConex = () => (N.conex || []).filter(g => vale(g.placas));
// Lo de NODO que vale para la placa elegida: en los objetos, su campo placas; en las filas, la columna i.
const dePlaca = (xs, i) => (xs || []).filter(x => vale(i == null ? x.placas : x[i]));
R.materiales = el => {
  el.append(barraProgreso('mat', 0, L('conseguidos', 'in hand')));
  for (const g of N.materiales || []) {
    const box = h('div', {class: 'mat-grupo'}, g.g ? h('h4', {html: fmt(g.g)}) : null);
    for (const [id, cant, txt, nota, op] of itemsMat(g)) {
      box.append(h('label', {class: 'mat' + (LISTAS.mat.has(id) ? ' tengo' : ''), 'data-item': 'mat:' + id},
        casilla('mat', id, L('Lo tengo', 'Got it')), h('span', {class: 'cant', html: fmt(cant || '')}),
        h('span', {class: 't', html: fmt(txt) + (op ? ` <span class="op">${L('opcional', 'optional')}</span>` : '') + (nota ? `<span class="nota">${fmt(nota)}</span>` : '')})));
    }
    el.append(box);
  }
};
R.pines = el => {   // los pines que usa el nodo, en el orden de NODO.pines (CH1, CH2…): se cablea siguiendo la tabla
  const enPlaca = new Set();
  for (const lado of ['L', 'R']) for (const [, v] of pl()[lado]) { const k = claveFisica(v); if (k) enPlaca.add(k); }
  const orden = Object.keys(N.pines).filter(k => enPlaca.has(k) || N.pines[k].lista);
  const filas = orden.map(k => {
    const p = N.pines[k], f = fisicos(k), cuenta = {};
    for (const [, , nm] of f) cuenta[nm] = (cuenta[nm] || 0) + 1;
    const en = Object.entries(cuenta).map(([nm, c]) => c > 1 ? `${nm} ×${c}` : nm).join(', ') || '—';
    return `<tr data-k="${k}" style="--c:var(--n-${colorDe(k)})"><td class="pin"><span class="punto"></span>${esc(en)}</td><td class="mono">${esc(p.p || esBorne(gpio(k)) ? '—' : nombre(k).replace('GPIO', ''))}</td><td><b>${fmt(p.t)}</b></td><td>${fmt(p.va || '')}</td></tr>`;
  }).join('');
  el.innerHTML = `<div class="marco-tabla"><table class="tabla"><thead><tr><th>${L('En la placa', 'On the board')}</th><th>GPIO</th><th>${L('Qué es', 'What it is')}</th><th>${L('Va a', 'Goes to')}</th></tr></thead><tbody>${filas}</tbody></table></div>`;
};
R.otras = el => {   // equivalencias de pines entre las placas del nodo, desde los datos
  const cols = [placasNodo.find(p => PLACAS[p].fam === 'd'), ...placasNodo.filter(p => PLACAS[p].fam !== 'd')].filter(Boolean);
  const ks = Object.keys(N.pines).filter(k => { const g = N.pines[k].g; return g && typeof g === 'object' && !Array.isArray(g); });
  if (!ks.length || cols.length < 2) return;
  const titulo = p => PLACAS[p].fam === 'd' ? L('Devkit 38 o 30', 'Devkit 38 or 30') : T(PLACAS[p].n).replace('Waveshare ESP32-S3-', '');
  const celda = (k, p) => { const nm = nombre(k, p); return nm === '—' ? '—' : nm.replace(/^GPIO(?=\d)/, ''); };
  const filas = ks.map(k => `<tr data-k="${k}" style="--c:var(--n-${colorDe(k)})"><td><span class="punto"></span>${fmt(N.pines[k].t)}</td>${cols.map(p => `<td class="mono">${esc(celda(k, p))}</td>`).join('')}</tr>`).join('');
  el.innerHTML = `<div class="marco-tabla"><table class="tabla"><thead><tr><th>${L('Función', 'Function')}</th>${cols.map(p => `<th>${esc(titulo(p))}</th>`).join('')}</tr></thead><tbody>${filas}</tbody></table></div>`;
};
function grupoConex(g) {
  const col = (N.redes[g.r] || {}).c || 'gris';
  const art = h('article', {class: 'grupo' + (g.op ? ' opcional' : ''), id: 'cx-' + g.id, style: `--c:var(--n-${col})`});
  art.append(h('header', null, h('span', {class: 'barrita'}), h('h3', {html: fmt(g.t) + (g.op ? ` <span class="op">${L('opcional', 'optional')}</span>` : '')}), h('span', {class: 'prog', 'data-prog-grupo': g.id})));
  if (g.intro) art.append(h('p', {class: 'intro', html: fmt(g.intro)}));
  const cuerpo = h('div', {class: 'cuerpo'});
  const cols = (g.cols || [L('Desde', 'From'), L('Va a', 'Goes to'), L('Nota', 'Note')]).map(T), conNota = g.filas.some(f => T(f[3]));
  const tb = g.filas.map(([id, de, va, nota, ks]) => {
    const kk = (ks || '').trim(), c = kk ? colorDe(kk.split(/\s+/)[0]) : null;
    return `<tr id="f-${id}" data-item="hecho:${id}"${kk ? ` data-k="${kk}" style="--c:var(--n-${c})"` : ''}${LISTAS.hecho.has(id) ? ' class="hecho"' : ''}>` +
      `<td class="ck"><input type="checkbox" data-lista="hecho" data-id="${id}" aria-label="${L('Hecho', 'Done')}"${LISTAS.hecho.has(id) ? ' checked' : ''}></td>` +
      `<td><b>${fmt(de)}</b></td><td>${fmt(va)}</td>${conNota ? `<td class="muted">${fmt(nota || '')}</td>` : ''}</tr>`;
  }).join('');
  const marco = h('div', {class: 'marco-int'});
  marco.innerHTML = `<table class="tabla"><thead><tr><th class="ck"><span class="vh">${L('Hecho', 'Done')}</span></th><th>${esc(cols[0])}</th><th>${esc(cols[1])}</th>${conNota ? `<th>${esc(cols[2])}</th>` : ''}</tr></thead><tbody>${tb}</tbody></table>`;
  cuerpo.append(marco);
  art.append(cuerpo);
  if (g.fig) art.append(h('div', {class: 'figs'}, [].concat(g.fig).map((f, i) => figura(f, [].concat(g.figOpc || {})[i] || {}))));
  if (g.pie) art.append(h('p', {class: 'pie', html: fmt(g.pie)}));
  if (g.mas) art.append(h('details', {class: 'mas'}, h('summary', {text: T(g.masT) || L('Más info', 'More info')}), h('div', {class: 'dentro', html: fmt(g.mas)})));
  return art;
}
R.conex = el => {
  const ids = (el.dataset.grupos || '').split(/\s+/).filter(Boolean);
  for (const g of gruposConex()) if (!ids.length || ids.includes(g.id)) el.append(grupoConex(g));
};
R.tarjetas = el => {
  el.classList.add('tarjetas');
  for (const t of (N.tarjetas || []).filter(t => vale(t.placas))) {
    const k = t.k.split(/\s+/)[0];
    el.append(h('div', {class: 'tarjeta', 'data-k': t.k, style: `--c:var(--n-${colorDe(k)})`, tabindex: '0'},
      h('div', {class: 'arriba'}, h('span', {class: 'ch', html: fmt(t.ch)}), h('span', {class: 'g', html: t.g ? fmt(t.g) : esc(t.k.split(/\s+/).map(numero).join(' · '))})),
      h('div', {class: 'que', html: fmt(t.que)}),
      t.meta && h('div', {class: 'meta', html: t.meta.map(T).map(m => `<span class="${/^NC/.test(m) ? 'nc' : /220/.test(m) ? 'hv' : ''}">${esc(m)}</span>`).join('')}),
      t.suelto && h('div', {class: 'suelto', html: `<b>${T(t.sueltoT) || (rasgos().includes('5v') ? L('Suelto o sin 5 V:', 'Loose or without 5 V:') : L('Suelto o sin alimentación:', 'Released or unpowered:'))}</b> ` + fmt(t.suelto)})));
  }
};
R.banco = el => {   // cada prueba con su nota; «Copiar resultados» arma el Markdown para las pruebas del nodo
  const notas = LN.get('banco-notas', {});
  const barra = barraProgreso('banco', dePlaca(N.banco).length, L('pruebas hechas', 'tests done'));
  const bc = h('button', {type: 'button', class: 'boton chico', text: L('Copiar resultados', 'Copy results'),
    title: L('Copia lo tildado, con la placa, la fecha y las notas, como Markdown para pegar en las pruebas del nodo',
      'Copies what is ticked, with the board, the date and the notes, as Markdown to paste into the node tests')});
  bc.addEventListener('click', () => copiar(resultadosBanco(), bc));
  barra.append(bc);
  el.append(barra);
  const box = h('div', {class: 'banco'});
  for (const b of dePlaca(N.banco)) {
    const nota = h('input', {type: 'text', class: 'nota-prueba', placeholder: L('Nota: lo que mediste o viste', 'Note: what you measured or saw'), 'aria-label': L('Nota de la prueba ', 'Note for test ') + b.id});
    nota.value = notas[b.id] || '';
    nota.addEventListener('input', () => {
      const n = LN.get('banco-notas', {});
      if (nota.value.trim()) n[b.id] = nota.value; else delete n[b.id];
      LN.set('banco-notas', n);
    });
    box.append(h('div', {class: 'prueba' + (LISTAS.banco.has(b.id) ? ' hecho' : ''), 'data-item': 'banco:' + b.id},
      h('label', {class: 'prueba-l'}, casilla('banco', b.id, L('Prueba hecha', 'Test done')), h('span', {class: 'id', text: b.id}),
        h('span', {class: 'txt'}, h('h4', {html: fmt(b.t)}), b.hacer && h('span', {class: 'p', html: fmt(b.hacer)}),
          b.bien && h('span', {class: 'bien', html: `<b>${L('Bien:', 'Good:')}</b> ` + fmt(b.bien)}),
          b.si && h('span', {class: 'si', html: `<b>${L('Qué revisar:', 'What to check:')}</b> ` + fmt(b.si) + verEnlace(b.ver)}))), nota));
  }
  el.append(box);
};
// «Qué revisar» de una prueba lleva a un problema de esta guía (#p-<id>) o, si ninguno encaja, a una de sus secciones.
function verEnlace(id) {
  id = T(id);
  if (!id) return '';
  const p = problemasDelNodo().find(x => x.id === id);
  if (p) return ` <a class="ver" href="#p-${id}">${L('Ver: ', 'See: ')}${fmt(p.s)} →</a>`;
  const t = doc.querySelector(`section#${id} > h2`);
  const nombre = t ? (t.querySelector(`[lang="${L('es', 'en')}"]`) || t).textContent.trim() : id;
  return ` <a class="ver" href="#${id}">${L('Ver «', 'See «')}${esc(nombre)}» →</a>`;
}
function plano(v) { const t = doc.createElement('div'); t.innerHTML = fmt(v); return t.textContent.replace(/\s+/g, ' ').trim(); }
function resultadosBanco() {
  const notas = LN.get('banco-notas', {}), d = new Date(), bs = dePlaca(N.banco);
  const fecha = `${d.getFullYear()}-${String(d.getMonth() + 1).padStart(2, '0')}-${String(d.getDate()).padStart(2, '0')}`;
  const hechas = bs.filter(b => LISTAS.banco.has(b.id)).length;
  return [`### ${L('Banco · Nodo ' + T(N.nombre), 'Bench · ' + T(N.nombre) + ' node')} · ${T(pl().n)} · ${fecha}`, '',
    L(`${hechas} de ${bs.length} pruebas hechas.`, `${hechas} of ${bs.length} tests done.`), '',
    ...bs.map(b => `- [${LISTAS.banco.has(b.id) ? 'x' : ' '}] **${b.id}. ${plano(b.t)}.**${notas[b.id] ? ' ' + notas[b.id].trim() : ''}`), ''].join('\n');
}
R.fallas = el => {
  const filas = dePlaca(N.fallas, 4).map(([f, hace, ve, ks]) =>
    `<tr${ks ? ` data-k="${ks}" style="--c:var(--n-${colorDe(ks.split(/\s+/)[0])})"` : ''}><td><b>${fmt(f)}</b></td><td>${fmt(hace)}</td><td class="muted">${fmt(ve || '')}</td></tr>`).join('');
  el.innerHTML = `<div class="marco-tabla"><table class="tabla"><thead><tr><th>${L('Si pasa esto', 'If this happens')}</th><th>${L('El nodo hace', 'The node does')}</th><th>${L('Cómo te das cuenta', 'How you notice')}</th></tr></thead><tbody>${filas}</tbody></table></div>`;
};
R.pendiente = el => {
  el.innerHTML = '<ul class="pendiente">' + dePlaca(N.pendiente, 2).map(([t, e]) => `<li><span>${fmt(t)}</span>${e ? `<span class="sin">${esc(T(e))}</span>` : ''}</li>`).join('') + '</ul>';
};
R.ajustes = el => {
  const filas = dePlaca(N.ajustes, 3).map(([k, v, para]) => `<tr><td class="mono">${esc(k)}</td><td class="mono" data-ajuste="${esc(k)}">${esc(T(v))}</td><td>${fmt(para)}</td></tr>`).join('');
  el.innerHTML = `<div class="marco-tabla"><table class="tabla"><thead><tr><th>${L('Clave', 'Key')}</th><th>${L('Valor', 'Value')}</th><th>${L('Para qué', 'What for')}</th></tr></thead><tbody>${filas}</tbody></table></div>`;
  ajustePolaridad();
};
function bloqueCmd(c) {
  const pre = h('pre');
  pre.innerHTML = esc(c).replace(/\{COM\}/g, '<span class="var" data-var="com"></span>').replace(/\{IP\}/g, '<span class="var" data-var="ip"></span>');
  const b = h('button', {type: 'button', text: L('Copiar', 'Copy')});
  b.addEventListener('click', () => copiar(pre.textContent, b));
  return h('div', {class: 'cmd'}, pre, b);
}
R.grabar = el => {
  const usaIp = rasgos().includes('wifi') || rasgos().includes('eth');
  const com = h('input', {id: 'cp-com', placeholder: 'COMn', autocomplete: 'off', spellcheck: 'false', 'aria-describedby': 'cp-com-ayuda'});
  com.value = LN.get('com', '');
  const ip = usaIp ? h('input', {id: 'cp-ip', placeholder: L('IP del nodo', 'Node IP'), autocomplete: 'off', spellcheck: 'false'}) : null;
  if (ip) ip.value = LN.get('ip', '');
  el.append(h('div', {class: 'mi-placa'}, h('label', null, L('Puerto de tu placa', 'Your board port'), com), ip && h('label', null, L('IP del nodo, para OTA', 'Node IP, for OTA'), ip),
    h('p', {class: 'ayuda', id: 'cp-com-ayuda', html: L('Se completan solos en los comandos de abajo y quedan guardados en este navegador. ¿Cuál es tu puerto? Enchufá la placa y corré en PowerShell <code>[System.IO.Ports.SerialPort]::GetPortNames()</code>: es el que aparece nuevo.',
      'They fill in the commands below and stay saved in this browser. Which is your port? Plug in the board and run <code>[System.IO.Ports.SerialPort]::GetPortNames()</code> in PowerShell: it is the one that shows up new.')})));
  const ol = h('ol', {class: 'pasos'});
  for (const p of dePlaca(N.grabar)) {
    const li = h('li', null, h('h3', {html: fmt(p.t)}));
    if (p.p) li.append(h('div', {class: 'txt-paso', html: fmt(p.p)}));
    for (const c of [].concat(T(p.cmd) || [])) li.append(bloqueCmd(c));
    if (p.bien) li.append(h('p', {class: 'bien', html: `<b>${L('Bien:', 'Good:')}</b> ` + fmt(p.bien)}));
    if (p.widget) li.append(h('div', {'data-widget': p.widget}));
    if (p.mas) li.append(h('details', {class: 'mas suelto'}, h('summary', {text: T(p.masT) || L('Más info', 'More info')}), h('div', {class: 'dentro', html: fmt(p.mas)})));
    ol.append(li);
  }
  el.append(ol);
  const actualizar = () => {
    const vc = com.value.trim().toUpperCase(), okc = /^COM\d{1,3}$/.test(vc), vi = ip ? ip.value.trim() : '', oki = /^[\w.:-]+$/.test(vi);
    LN.set('com', com.value.trim());
    if (ip) LN.set('ip', vi);
    for (const v of $$('.var[data-var=com]')) { v.textContent = okc ? vc : 'COMn'; v.classList.toggle('lleno', okc); }
    for (const v of $$('.var[data-var=ip]')) { v.textContent = oki ? vi : L('<IP del nodo>', '<node IP>'); v.classList.toggle('lleno', oki); }
  };
  com.addEventListener('input', actualizar);
  if (ip) ip.addEventListener('input', actualizar);
  queueMicrotask(actualizar);
};
async function copiar(texto, boton) {
  const antes = boton.dataset.texto || (boton.dataset.texto = boton.textContent);
  let ok = false;
  try { await navigator.clipboard.writeText(texto); ok = true; } catch {
    const ta = h('textarea', {style: 'position:fixed;opacity:0'}, texto);
    doc.body.append(ta); ta.select();
    try { ok = doc.execCommand('copy'); } catch { ok = false; }
    ta.remove();
  }
  boton.textContent = ok ? L('Copiado', 'Copied') : L('Copialo a mano', 'Copy it by hand');
  boton.classList.toggle('ok', ok);
  setTimeout(() => { boton.textContent = antes; boton.classList.remove('ok'); }, 1800);
}

// ------------------------------------------------------------------------------------------------------ widgets
function ajustePolaridad() {
  const v = LN.get('polaridad', null);
  for (const e of $$('[data-ajuste=reles_invertidos]')) {
    e.textContent = v === 'alto' ? '"false"' : '"true"';
    e.style.color = v === 'alto' ? 'var(--warn)' : '';
  }
}
W.polaridad = el => {
  el.classList.add('calc');
  el.innerHTML = L(`<h4>¿Dispara en bajo o en alto?</h4>
<p>Sin energía en el ESP32, tester en continuidad entre COM y NA de un canal. Puente de IN a GND del módulo y energizá sólo el módulo. ¿Ese canal cerró (pitido y el LED del canal prendido)?</p>
<div class="segmento" role="group"><button type="button" data-v="bajo">Sí, cerró</button><button type="button" data-v="alto">No cerró</button></div>`,
  `<h4>Active low or active high?</h4>
<p>With the ESP32 unpowered, put a multimeter in continuity mode between COM and NO of one channel. Jumper IN to the module GND and power only the module. Did that channel close (beep and the channel LED on)?</p>
<div class="segmento" role="group"><button type="button" data-v="bajo">Yes, it closed</button><button type="button" data-v="alto">It did not close</button></div>`)
    + '<p class="veredicto" data-r="ver"></p>';
  const pintar = () => {
    const v = LN.get('polaridad', null);
    for (const b of $$('button', el)) b.setAttribute('aria-pressed', String(b.dataset.v === v));
    $('[data-r=ver]', el).innerHTML = v === 'bajo' ? L('Dispara en bajo: <code>reles_invertidos: "true"</code>, que es lo que trae la receta. No cambies nada.',
      'Active low: <code>reles_invertidos: "true"</code>, which is what the recipe has. Change nothing.')
      : v === 'alto' ? L('<b>Dispara en alto:</b> poné <code>reles_invertidos: "false"</code> en la receta antes de grabar. Con el valor equivocado, cada relé queda prendido desde el arranque y el nodo no lo sabe.',
        '<b>Active high:</b> set <code>reles_invertidos: "false"</code> in the recipe before flashing. With the wrong value, every relay stays on from boot and the node does not know it.')
        : L('Tocá la respuesta: el valor de la receta se ajusta en la tabla de abajo.', 'Tap the answer: the recipe value updates in the table below.');
    ajustePolaridad();
  };
  el.addEventListener('click', e => { const b = e.target.closest('button[data-v]'); if (b) { LN.set('polaridad', b.dataset.v); pintar(); } });
  pintar();
};

// ------------------------------------------------------------------------------------------------- lupa de esquemas
function lupa(img) {
  const im = h('img', {alt: img.alt});
  im.src = img.src;
  const lienzo = h('div', {class: 'lienzo'}, im);
  const st = {s: 1, x: 0, y: 0};
  const poner = () => { im.style.transform = `translate(${st.x}px,${st.y}px) scale(${st.s})`; };
  const ajustar = () => {
    const W0 = lienzo.clientWidth, H0 = lienzo.clientHeight, iw = im.naturalWidth || 1200, ih = im.naturalHeight || 800;
    st.s = Math.min(W0 / iw, H0 / ih) * 0.96; st.x = (W0 - iw * st.s) / 2; st.y = (H0 - ih * st.s) / 2; poner();
  };
  const zoom = (f, cx, cy) => {
    const ns = Math.min(8, Math.max(0.1, st.s * f));
    st.x = cx - (cx - st.x) * ns / st.s; st.y = cy - (cy - st.y) * ns / st.s; st.s = ns; poner();
  };
  const centro = () => [lienzo.clientWidth / 2, lienzo.clientHeight / 2];
  const cerrar = () => { ov.remove(); doc.removeEventListener('keydown', tecla); img.focus(); };
  const tecla = e => {
    if (e.key === 'Escape') cerrar();
    else if (e.key === '+' || e.key === '=') zoom(1.25, ...centro());
    else if (e.key === '-') zoom(0.8, ...centro());
    else if (e.key === '0') ajustar();
  };
  const ov = h('div', {class: 'lupa', role: 'dialog', 'aria-modal': 'true', 'aria-label': img.alt},
    h('header', null, h('span', {text: img.alt, style: 'flex:1;min-width:0;overflow:hidden;text-overflow:ellipsis;white-space:nowrap'}),
      h('span', {class: 'solo-ancho', style: 'opacity:.7;font-size:13px', text: L('rueda: zoom · arrastrá: mover · doble clic: ajustar', 'wheel: zoom · drag: move · double click: fit')}),
      h('button', {class: 'boton chico', type: 'button', text: '−', 'aria-label': L('Alejar', 'Zoom out'), onclick: () => zoom(0.8, ...centro())}),
      h('button', {class: 'boton chico', type: 'button', text: '+', 'aria-label': L('Acercar', 'Zoom in'), onclick: () => zoom(1.25, ...centro())}),
      h('button', {class: 'boton chico', type: 'button', text: L('Ajustar', 'Fit'), onclick: ajustar}),
      h('button', {class: 'boton chico cerrar', type: 'button', html: ICO.cerrar, 'aria-label': L('Cerrar', 'Close'), onclick: cerrar})),
    lienzo);
  lienzo.addEventListener('wheel', e => { e.preventDefault(); const b = lienzo.getBoundingClientRect(); zoom(e.deltaY < 0 ? 1.15 : 0.87, e.clientX - b.left, e.clientY - b.top); }, {passive: false});
  let arr = null;
  lienzo.addEventListener('pointerdown', e => { arr = [e.clientX - st.x, e.clientY - st.y]; lienzo.setPointerCapture(e.pointerId); lienzo.classList.add('arrastrando'); });
  lienzo.addEventListener('pointermove', e => { if (arr) { st.x = e.clientX - arr[0]; st.y = e.clientY - arr[1]; poner(); } });
  lienzo.addEventListener('pointerup', () => { arr = null; lienzo.classList.remove('arrastrando'); });
  lienzo.addEventListener('dblclick', ajustar);
  doc.body.append(ov);
  doc.addEventListener('keydown', tecla);
  if (im.complete) ajustar(); else im.addEventListener('load', ajustar);
  $('button.cerrar', ov).focus();
}

// -------------------------------------------------------------------------------------------- problemas comunes
// si: rasgos que tiene que tener el nodo (NODO.rasgos). Los del nodo van primero dentro de cada etapa.
const ETAPAS = ['Grabar', 'Arranque', 'Red', 'Master', 'Alimentación', 'Sensores', 'Salidas', 'Montaje'];
const ETAPA_EN = {Grabar: 'Flashing', Arranque: 'Boot', Red: 'Network', Master: 'Master', 'Alimentación': 'Power',
  Sensores: 'Sensors', Salidas: 'Outputs', Montaje: 'Mounting', todas: 'All'};
const etapa = e => e === 'todas' ? L('Todas', 'All') : L(e, ETAPA_EN[e] || e);
const PROB = [
  {id: 'puerto', e: 'Grabar', si: ['usb'], s: {es: 'Windows no muestra un puerto COM nuevo al enchufar la placa', en: 'Windows does not show a new COM port when you plug in the board'},
    p: {es: 'Administrador de dispositivos → Puertos (COM y LPT), antes y después de enchufar. O en PowerShell: <code>[System.IO.Ports.SerialPort]::GetPortNames()</code>.', en: 'Device Manager → Ports (COM & LPT), before and after plugging in. Or in PowerShell: <code>[System.IO.Ports.SerialPort]::GetPortNames()</code>.'},
    c: [[{es: 'Cable USB de sólo carga, sin datos', en: 'Charge-only USB cable, no data'}, {es: 'es lo más común: probá con un cable que sepas que pasa datos.', en: 'it is the most common cause: try a cable you know carries data.'}],
      [{d: {es: 'Falta el driver del chip USB de la placa (CP2102 o CH340)', en: 'The driver for the board USB chip (CP2102 or CH340) is missing'},
        c3: {es: 'El USB es el del propio chip y no aparece hasta que el programa lo levanta', en: 'The USB is the chip\'s own and does not show up until the firmware brings it up'}},
        {d: {es: 'Windows Update suele instalarlo solo; si aparece un «dispositivo desconocido», instalá el driver del fabricante del chip (Silicon Labs para el CP2102, WCH para el CH340).', en: 'Windows Update usually installs it by itself; if an «unknown device» shows up, install the chip maker\'s driver (Silicon Labs for the CP2102, WCH for the CH340).'},
          c3: {es: 'no lleva driver: entrá en modo descarga (mantené BOOT, tocá RST, soltá BOOT) y el puerto aparece.', en: 'it needs no driver: enter download mode (hold BOOT, tap RST, release BOOT) and the port shows up.'},
          ws: {es: 'no lleva driver: entrá en modo descarga (mantené BOOT, tocá RESET, soltá BOOT) y el puerto aparece.', en: 'it needs no driver: enter download mode (hold BOOT, tap RESET, release BOOT) and the port shows up.'}}],
      [{es: 'Puerto o hub USB flojo', en: 'Loose USB port or hub'}, {es: 'probá otro puerto de la PC, sin hub.', en: 'try another PC port, without a hub.'}]]},
  {id: 'boot', e: 'Grabar', si: ['devkit'], s: {es: 'esptool no conecta: queda en «Connecting...» o dice «Wrong boot mode detected (0x13)»', en: 'esptool does not connect: it hangs on «Connecting...» or says «Wrong boot mode detected (0x13)»'},
    p: {d: {es: 'Mantené <span class="boot">BOOT</span> apretado mientras dice <code>Connecting...</code> y soltalo cuando empieza a escribir.', en: 'Hold <span class="boot">BOOT</span> while it says <code>Connecting...</code> and release it when it starts writing.'},
      c3: {es: 'Mantené <span class="boot">BOOT</span>, tocá <span class="boot">RST</span> (o enchufá el USB) y soltá BOOT. Después grabá.', en: 'Hold <span class="boot">BOOT</span>, tap <span class="boot">RST</span> (or plug in the USB) and release BOOT. Then flash.'}},
    c: [[{es: 'La placa no entra sola en modo descarga: les pasó a las placas de la instalación de referencia', en: 'The board does not enter download mode by itself: it happened with the reference installation boards'}, {es: 'BOOT apretado cada vez que grabás por USB; las siguientes van por OTA. Arreglo fijo: un capacitor de 10 µF entre EN y GND.', en: 'BOOT held every time you flash over USB; the next ones go over OTA. Permanent fix: a 10 µF capacitor between EN and GND.'}],
      [{es: 'La fuente de 5 V sigue conectada y alimenta el nodo junto con el USB', en: 'The 5 V supply is still connected and powers the node together with the USB'}, {es: 'desconectala para grabar por USB.', en: 'disconnect it to flash over USB.'}],
      [{es: 'Algo cableado a un pin de arranque lo fuerza a un nivel', en: 'Something wired to a strapping pin forces it to a level'}, {es: 'desconectá lo que haya en esos pines (en el panel, «pines especiales» los marca con A) y probá de nuevo.', en: 'disconnect whatever is on those pins (in the panel, «special pins» marks them with A) and try again.'}]]},
  {id: 'boot-s3', e: 'Grabar', si: ['s3'], s: {es: 'esptool no conecta con la placa: queda en «Connecting...» o no encuentra el puerto', en: 'esptool does not connect to the board: it hangs on «Connecting...» or cannot find the port'},
    p: {es: 'Modo descarga a mano: mantené <span class="boot">BOOT</span>, tocá <span class="boot">RESET</span> y soltá BOOT. El puerto COM puede cambiar de número: buscalo de nuevo y grabá.', en: 'Download mode by hand: hold <span class="boot">BOOT</span>, tap <span class="boot">RESET</span> and release BOOT. The COM port may change number: look for it again and flash.'},
    c: [[{es: 'La placa no entra sola en modo descarga', en: 'The board does not enter download mode by itself'}, {es: 'modo descarga a mano; las siguientes van por la red.', en: 'download mode by hand; the next ones go over the network.'}],
      [{es: 'Cable USB de sólo carga', en: 'Charge-only USB cable'}, {es: 'probá con un cable que sepas que pasa datos.', en: 'try a cable you know carries data.'}]]},
  {id: 'ocupado', e: 'Grabar', si: ['usb'], s: {es: 'El puerto está ocupado o da «Access is denied»', en: 'The port is busy or says «Access is denied»'},
    p: {es: 'Cerrá cualquier otra ventana que esté mirando ese puerto (los logs de ESPHome, Arduino, PuTTY) y probá de nuevo.', en: 'Close any other window watching that port (ESPHome logs, Arduino, PuTTY) and try again.'},
    c: [[{es: 'Otra ventana tiene el puerto abierto', en: 'Another window has the port open'}, {es: 'un puerto COM lo usa un solo programa a la vez: cerrala.', en: 'a COM port is used by one program at a time: close it.'}],
      [{es: 'El número de puerto cambió al cambiar de USB', en: 'The port number changed when switching USB'}, {es: 'buscalo de nuevo, antes y después de enchufar.', en: 'look for it again, before and after plugging in.'}]]},
  {id: 'ota', e: 'Grabar', si: ['wifi|eth'], s: {d: {es: 'La actualización por WiFi (OTA) falla', en: 'The WiFi update (OTA) fails'},
    s3w: {es: 'La actualización por la red (OTA) falla', en: 'The network update (OTA) fails'}},
    p: {es: 'Abrí <code>http://&lt;IP del nodo&gt;/</code> en el navegador: si la web del nodo no abre, el nodo no está en la red.', en: 'Open <code>http://&lt;node IP&gt;/</code> in the browser: if the node web does not open, the node is not on the network.'},
    c: [[{es: 'La clave OTA del binario no coincide: cambiaste <code>ota_password</code> en <code>recipes/secrets.yaml</code> después de grabar', en: 'The binary OTA password does not match: you changed <code>ota_password</code> in <code>recipes/secrets.yaml</code> after flashing'}, {es: 'grabá una vez por USB con la clave nueva.', en: 'flash once over USB with the new password.'}],
      [{es: 'La IP cambió', en: 'The IP changed'}, {es: 'reservá la IP del nodo en el router, o usá su nombre <code>.local</code>.', en: 'reserve the node IP on the router, or use its <code>.local</code> name.'}],
      [{d: {es: 'Señal débil durante la carga', en: 'Weak signal during the upload'}, s3w: {es: 'Cable de red o puerto del switch flojo', en: 'Loose network cable or switch port'}},
        {d: {es: 'acercá el nodo o el router y reintentá.', en: 'move the node or the router closer and retry.'}, s3w: {es: 'mirá las luces del RJ45 y probá otro puerto o cable.', en: 'check the RJ45 lights and try another port or cable.'}}]]},
  {id: 'reinicia', e: 'Arranque', si: ['devkit'], s: {es: 'Graba bien pero no arranca, o se reinicia una y otra vez', en: 'It flashes fine but does not boot, or restarts over and over'},
    p: {es: 'Mirá el log por USB: la última línea antes del reinicio suele decir la causa.', en: 'Check the log over USB: the last line before the restart usually says the cause.'},
    c: [[{es: '«Brownout detector was triggered»: la tensión cae', en: '«Brownout detector was triggered»: the voltage drops'}, {es: 'cable USB largo o fino, un hub o una fuente floja.', en: 'a long or thin USB cable, a hub or a weak supply.'}],
      [{es: 'Algo en GPIO12 en alto al encender', en: 'Something holding GPIO12 high at power-up'}, {es: 'GPIO12 decide el voltaje de la flash: en alto, la placa no arranca. Ninguna receta lo usa: si cableaste algo ahí, sacalo.', en: 'GPIO12 sets the flash voltage: high, the board does not boot. No recipe uses it: if you wired something there, remove it.'}],
      [{es: 'Una carga tira de un pin de arranque (0, 2, 5 o 15)', en: 'A load pulls a strapping pin (0, 2, 5 or 15)'}, {es: 'desconectala; si arranca, ese cable va en otro pin.', en: 'disconnect it; if it boots, that wire goes on another pin.'}]]},
  {id: 'wifi', e: 'Red', si: ['wifi'], s: {es: 'El nodo no se conecta a la WiFi', en: 'The node does not connect to WiFi'},
    p: {es: 'Mirá el log: dice si no encuentra la red o si la clave falla.', en: 'Check the log: it says whether it cannot find the network or the password fails.'},
    c: [[{es: 'La red es de 5 GHz', en: 'The network is 5 GHz'}, {es: 'los ESP32 sólo ven 2,4 GHz: usá una red de 2,4 GHz o separá las bandas en el router.', en: 'ESP32s only see 2.4 GHz: use a 2.4 GHz network or split the bands on the router.'}],
      [{es: '<code>wifi_ssid</code> o <code>wifi_password</code> mal escritos en <code>recipes/secrets.yaml</code>', en: '<code>wifi_ssid</code> or <code>wifi_password</code> mistyped in <code>recipes/secrets.yaml</code>'}, {es: 'corregilos y volvé a grabar por USB: la clave va dentro del binario.', en: 'fix them and flash again over USB: the password goes inside the binary.'}],
      [{es: 'Poca señal: la antena contra metal o dentro de una caja metálica', en: 'Weak signal: the antenna against metal or inside a metal box'}, {es: 'la antena lejos del metal; probá con el nodo cerca del router.', en: 'the antenna away from metal; try with the node near the router.'}]],
    mas: {es: 'Si a los 10 minutos no conecta, el nodo levanta su propia red (el AP de rescate, con el nombre del nodo y la clave <code>fallback_password</code>) con un portal para cargar otra WiFi. Según el código de ESPHome, el AP se apaga solo cuando vuelve a conectar <span class="sin">sin probar en placa</span>.', en: 'If it does not connect within 10 minutes, the node brings up its own network (the rescue AP, with the node name and the password <code>fallback_password</code>) with a portal to load another WiFi. According to the ESPHome code, the AP turns off by itself when it reconnects <span class="sin">untested on a board</span>.'}},
  {id: 'eth', e: 'Red', si: ['eth'], s: {es: 'El nodo no aparece en la red por cable', en: 'The node does not show up on the wired network'},
    p: {es: 'Mirá las luces del RJ45 con el cable puesto y el log por USB: dice si tiene enlace y qué IP le dio el router.', en: 'Check the RJ45 lights with the cable plugged in, and the log over USB: it says whether it has a link and which IP the router gave it.'},
    c: [[{es: 'Cable o puerto del switch: el RJ45 sin luces', en: 'Cable or switch port: the RJ45 without lights'}, {es: 'otro cable u otro puerto; el switch tiene que estar en la misma red que el master.', en: 'another cable or another port; the switch must be on the same network as the master.'}],
      [{es: 'El router no le da IP', en: 'The router does not give it an IP'}, {es: 'mirá la lista de clientes del router; reservale una IP.', en: 'check the router client list; reserve it an IP.'}]]},
  {id: 'ap', e: 'Red', si: ['wifi'], s: {es: 'Aparece una red WiFi con el nombre del nodo', en: 'A WiFi network with the node name shows up'},
    p: {es: 'Es el AP de rescate: el nodo no pudo conectarse a tu WiFi durante 10 minutos.', en: 'It is the rescue AP: the node could not connect to your WiFi for 10 minutes.'},
    c: [[{es: 'Cambió la clave o el nombre de tu WiFi', en: 'Your WiFi password or name changed'}, {es: 'conectate a esa red con la clave <code>fallback_password</code>: se abre un portal para cargar la WiFi nueva. Si no se abre solo, entrá a cualquier página desde el navegador.', en: 'connect to that network with the password <code>fallback_password</code>: a portal opens to load the new WiFi. If it does not open by itself, go to any page from the browser.'}],
      [{es: 'Tu router estuvo apagado o lejos', en: 'Your router was off or far away'}, {es: 'cuando vuelva, el nodo se conecta solo.', en: 'when it comes back, the node connects by itself.'}]]},
  {id: 'master', e: 'Master', si: ['master'], s: {es: 'El master no muestra el nodo en Equipos', en: 'The master does not show the node in Equipos'},
    p: {es: 'Abrí <code>http://&lt;IP del nodo&gt;/</code> desde la PC del master: si la web del nodo abre, el nodo está en la red.', en: 'Open <code>http://&lt;node IP&gt;/</code> from the master PC: if the node web opens, the node is on the network.'},
    c: [[{es: 'El master lo busca por mDNS y tu red no lo deja pasar (otra subred, un router que lo filtra)', en: 'The master looks for it over mDNS and your network does not let it through (another subnet, a router that filters it)'}, {es: 'en Equipos, «Agregar por IP», con Tipo ESPHome, la IP y un nombre.', en: 'in Equipos, «Agregar por IP», with Tipo ESPHome, the IP and a name.'}],
      [{es: 'El nodo no está en la red', en: 'The node is not on the network'}, {d: {es: 'mirá «El nodo no se conecta a la WiFi».', en: 'see «The node does not connect to WiFi».'},
        s3w: {es: 'mirá «El nodo no se conecta a la WiFi» o, si va por cable, «El nodo no aparece en la red por cable».', en: 'see «The node does not connect to WiFi» or, if it is wired, «The node does not show up on the wired network».'}}]]},
  {id: 'hora', e: 'Master', si: ['master'], s: {es: 'La hora del nodo está corrida', en: 'The node clock is off'},
    p: {es: 'Fijate que <code>master_ip</code> en <code>recipes/secrets.yaml</code> sea la IP actual de la PC del master.', en: 'Check that <code>master_ip</code> in <code>recipes/secrets.yaml</code> is the current IP of the master PC.'},
    c: [[{es: 'La PC del master cambió de IP', en: 'The master PC changed its IP'}, {es: 'reservá su IP en el router. Los nodos la usan como servidor de hora; si no la encuentran, usan pool.ntp.org.', en: 'reserve its IP on the router. The nodes use it as their time server; if they cannot find it, they use pool.ntp.org.'}]]},
  {id: 'riel', e: 'Alimentación', si: ['5v'], s: {es: 'Se reinicia cuando transmite por WiFi, o la tensión en el nodo baja de ~4,5 V', en: 'It restarts when transmitting over WiFi, or the voltage at the node drops below ~4.5 V'},
    p: {es: 'Medí los 5 V en el propio nodo, entre {{v5}} y {{gnd}}, con la WiFi andando; no en la fuente.', en: 'Measure the 5 V at the node itself, between {{v5}} and {{gnd}}, with WiFi running; not at the supply.'},
    c: [[{es: 'La fuente no da la corriente de los picos de WiFi, o está baja', en: 'The supply cannot deliver the WiFi peaks, or it is low'}, {es: 'una fuente de 5 V con margen; si se ajusta, ponela en 5,1-5,2 V.', en: 'a 5 V supply with headroom; if it is adjustable, set it to 5.1-5.2 V.'}],
      [{es: 'Cable largo o fino entre la fuente y el nodo', en: 'Long or thin cable between the supply and the node'}, {es: 'en los picos, la caída del cable deja al regulador sin margen (necesita ~4,3 V): cable más corto o más grueso.', en: 'at the peaks, the cable drop leaves the regulator without headroom (it needs ~4.3 V): a shorter or thicker cable.'}],
      [{es: 'Falta el capacitor de 1000 µF en el nodo, o está al revés', en: 'The 1000 µF capacitor at the node is missing, or it is the wrong way round'}, {es: 'ponelo entre {{v5}} y {{gnd}} respetando la polaridad.', en: 'fit it between {{v5}} and {{gnd}} minding the polarity.'}]]},
  {id: 'vin', e: 'Alimentación', si: ['vin'], s: {es: 'La placa no prende: el LED PWR queda apagado', en: 'The board does not power up: the PWR LED stays off'},
    p: {es: 'Medí con el tester en la bornera de 7 a 36 V, entre + y −, con la fuente prendida.', en: 'Measure with the multimeter at the 7-36 V terminal, between + and −, with the supply on.'},
    c: [[{es: 'Fuente al revés en la bornera', en: 'Supply reversed at the terminal'}, {es: 'el + de la fuente al +; el tester tiene que marcar positivo con la punta roja en +.', en: 'supply + to +; the multimeter must read positive with the red probe on +.'}],
      [{es: 'Fuente fuera de 7 a 36 V (una de 5 V no alcanza)', en: 'Supply outside 7 to 36 V (a 5 V one is not enough)'}, {es: 'una de 12 o 24 V.', en: 'a 12 or 24 V one.'}],
      [{es: 'Cable flojo en el tornillo', en: 'Loose wire in the screw'}, {es: 'tirá suave de cada cable: no se tiene que salir.', en: 'pull each wire gently: it must not come out.'}]]},
  {id: 'pol', e: 'Salidas', si: ['reles'], s: {es: 'Un relé queda prendido desde que arranca, o todos hacen lo contrario de lo que mandás', en: 'A relay stays on from boot, or all of them do the opposite of what you command'},
    p: {es: 'Hacé la prueba de polaridad del paso «Polaridad del módulo» de Grabar.', en: 'Do the polarity test from the «Module polarity» step in Flash.'},
    c: [[{es: '<code>reles_invertidos</code> no coincide con el módulo', en: '<code>reles_invertidos</code> does not match the module'}, {es: 'disparo en bajo → <code>"true"</code> (lo que trae la receta); disparo en alto → <code>"false"</code>. Volvé a grabar.', en: 'active low → <code>"true"</code> (what the recipe has); active high → <code>"false"</code>. Flash again.'}]]},
  {id: 'jdvcc', e: 'Salidas', si: ['reles'], s: {es: 'Un relé no suelta aunque la salida esté apagada', en: 'A relay does not release even though the output is off'},
    p: {es: 'Mirá el jumper JD-VCC del módulo.', en: 'Check the JD-VCC jumper on the module.'},
    c: [[{es: 'Jumper JD-VCC puesto y VCC a 5 V: los 3,3 V del ESP32 no alcanzan para apagar el opto del módulo', en: 'JD-VCC jumper fitted and VCC at 5 V: the ESP32 3.3 V is not enough to turn off the module opto'}, {es: 'sacá el jumper; VCC del módulo a 3V3 y JD-VCC a los 5 V centrales.', en: 'remove the jumper; module VCC to 3V3 and JD-VCC to the central 5 V.'}],
      [{es: 'Módulo de disparo en alto con la receta en <code>"true"</code>', en: 'Active-high module with the recipe at <code>"true"</code>'}, {es: 'hacé la prueba de polaridad.', en: 'do the polarity test.'}]]},
  {id: 'clic', e: 'Salidas', si: ['reles'], s: {es: 'Los relés hacen clic al enchufar o al reiniciar', en: 'The relays click when plugging in or restarting'},
    p: {es: 'Medí con osciloscopio los pines de los relés durante el arranque: un tester no ve un pulso de milisegundos.', en: 'Measure the relay pins with an oscilloscope during boot: a multimeter cannot see a millisecond pulse.'},
    c: [[{es: 'Un pin baja antes de que arranque ESPHome: hasta ahí manda el chip', en: 'A pin drops before ESPHome starts: until then the chip is in charge'}, {es: 'pull-up de 10 kΩ de IN a 3V3, sólo en módulos de disparo en bajo revisados (algunos ya lo traen).', en: 'a 10 kΩ pull-up from IN to 3V3, only on checked active-low modules (some already have it).'}]]},
  {id: 'carga', e: 'Salidas', si: ['reles|bornes'], s: {es: 'El relé hace clic pero la carga no prende', en: 'The relay clicks but the load does not turn on'},
    p: {es: 'Con todo sin tensión, tester en continuidad entre COM y el borne que usás, con el relé prendido y apagado.', en: 'With everything unpowered, multimeter in continuity mode between COM and the terminal you use, with the relay on and off.'},
    c: [[{es: 'Cableada en el borne equivocado', en: 'Wired to the wrong terminal'}, {es: 'COM–NA prende cuando el relé cierra; COM–NC prende con el relé suelto.', en: 'COM–NO turns on when the relay closes; COM–NC turns on with the relay released.'}],
      [{es: 'Fusible o térmica abiertos', en: 'Blown fuse or tripped breaker'}, {es: 'revisalos con todo sin tensión.', en: 'check them with everything unpowered.'}]]},
];
function problemasDelNodo() {   // si: rasgos que tiene que tener el nodo con esta placa; «a|b» = cualquiera de los dos
  const tiene = r => r.split('|').some(x => rasgos().includes(x));
  const todos = (N.problemas || []).filter(p => vale(p.placas)).concat(PROB.filter(p => !p.si || p.si.every(tiene)));
  return todos.map((p, i) => [p, i]).sort((a, b) => (ETAPAS.indexOf(a[0].e) - ETAPAS.indexOf(b[0].e)) || a[1] - b[1]).map(x => x[0]);
}
function tarjetaProblema(p) {
  const d = h('details', {class: 'problema', id: 'p-' + p.id, 'data-e': p.e});
  d.append(h('summary', null, h('span', {class: 'etapa', text: etapa(p.e)}), h('span', {class: 's', html: fmt(p.s)}), h('span', {class: 'flecha', 'aria-hidden': 'true'})));
  const dentro = h('div', {class: 'dentro'});
  if (p.p) dentro.append(h('div', {class: 'primero', html: `<b>${L('Probá primero', 'Try first')}</b>` + fmt(p.p)}));
  if (p.c && p.c.length) {
    const ol = h('ol', {class: 'causas'});
    for (const [causa, arreglo] of p.c) ol.append(h('li', null, h('span', {class: 'causa', html: fmt(causa)}), arreglo ? h('span', {class: 'arreglo', html: fmt(arreglo)}) : null));
    dentro.append(ol);
  }
  if (p.mas) dentro.append(h('div', {class: 'mas-p', html: fmt(p.mas)}));
  d.append(dentro);
  d._texto = sinTildes(sinEtiquetas([T(p.s), T(p.p), ...(p.c || []).flat().map(T), T(p.mas)].join(' ')));
  return d;
}

// ---------------------------------------------------------------------------------------------------------- cáscara
let observador = null;
function armarCascara() {
  const guia = $('#guia');
  guia.id = 'vista-guia';
  guia.setAttribute('aria-label', L('Guía de armado', 'Build guide'));
  const app = h('div', {class: 'app'});
  guia.replaceWith(app);
  const indice = h('nav', {class: 'indice', id: 'cp-indice', 'aria-label': L('Secciones', 'Sections')});
  const probs = h('main', {id: 'vista-problemas', hidden: true, 'aria-label': L('Problemas', 'Problems')});
  const panel = h('aside', {class: 'panel', id: 'cp-panel', 'aria-label': L('Placa', 'Board')});
  app.append(indice, guia, probs, panel);
  doc.body.insertAdjacentHTML('afterbegin', `<svg aria-hidden="true" style="position:absolute;width:0;height:0;overflow:hidden">${DEFS}</svg>`);
  // barra
  const sel = h('select', {id: 'cp-placa', 'aria-label': L('Placa', 'Board')});
  for (const p of placasNodo) sel.append(h('option', {value: p, text: T(PLACAS[p].n)}));
  for (const [p, por] of Object.entries(N.noEntra || {})) sel.append(h('option', {value: p, disabled: true, text: `${PLACAS[p] ? T(PLACAS[p].n) : p}: ${T(por)}`}));
  sel.value = S.placa;
  sel.addEventListener('change', () => cambiarPlaca(sel.value));
  const nProb = problemasDelNodo().length;
  const barra = h('header', {class: 'barra'},
    h('button', {id: 'menu', class: 'boton icono', type: 'button', html: ICO.menu, 'aria-label': L('Secciones', 'Sections'), onclick: () => doc.body.classList.toggle('indice-abierto')}),
    h('a', {class: 'marca', href: '#', onclick: e => { e.preventDefault(); verVista('guia'); scrollTo({top: 0, behavior: 'smooth'}); }},
      h('span', {html: ICO.logo}), h('span', {class: 'cp', text: 'Canopilot'}), h('span', {class: 'sep'}),
      h('span', {class: 'nodo', text: L('Nodo ' + T(N.nombre), T(N.nombre) + ' node')})),
    h('div', {class: 'vistas', role: 'group', 'aria-label': L('Vista', 'View')},
      h('button', {type: 'button', 'data-vista': 'guia', 'aria-pressed': 'true', onclick: () => irA('guia')},
        h('span', {class: 'largo', text: L('Guía de armado', 'Build guide')}), h('span', {class: 'corto', text: L('Guía', 'Guide')})),
      h('button', {type: 'button', 'data-vista': 'problemas', 'aria-pressed': 'false', onclick: () => irA('problemas')}, L('Problemas', 'Problems'), h('span', {class: 'cuenta', text: nProb}))),
    h('button', {id: 'cp-mas', class: 'boton icono', type: 'button', html: ICO.ajustes, 'aria-label': L('Placa y opciones', 'Board and options'), onclick: e => { e.stopPropagation(); doc.body.classList.toggle('ajustes-abiertos'); }}),
    h('div', {class: 'der'},
      placasNodo.length > 1 || Object.keys(N.noEntra || {}).length ? h('label', {class: 'control'}, h('span', {class: 'solo-ancho', text: L('Placa', 'Board')}), sel) : null,
      h('button', {class: 'boton', type: 'button', id: 'cp-invertir', 'aria-pressed': String(S.lado === 'atras'),
        title: L('Ver la placa del lado de las soldaduras (tecla F)', 'Show the solder side of the board (F key)'), onclick: () => cambiarLado()},
        h('span', {html: ICO.invertir}), h('span', {class: 'solo-ancho', text: L('Invertir placa', 'Flip board')})),
      h('button', {class: 'boton icono', type: 'button', id: 'cp-idioma', title: L('Read this guide in English', 'Leer esta guía en castellano'),
        'aria-label': L('English', 'Castellano'), onclick: cambiarIdioma},
        h('span', {class: 'idioma', text: L('EN', 'ES')}), h('span', {class: 'solo-menu', text: L('English', 'Castellano')})),
      h('button', {class: 'boton icono', type: 'button', id: 'cp-tema', onclick: cambiarTema}, h('span', {html: ICO.tema}), h('span', {class: 'solo-menu', id: 'cp-tema-t'})),
      h('button', {class: 'boton icono', type: 'button', title: L('Imprimir la guía y los problemas', 'Print the guide and the problems'), 'aria-label': L('Imprimir', 'Print'), onclick: () => print()},
        h('span', {html: ICO.imprimir}), h('span', {class: 'solo-menu', text: L('Imprimir', 'Print')}))));
  doc.body.prepend(barra);
  tituloTema();
  // panel de la placa
  panel.innerHTML = `<div class="panel-placa"><div class="panel-cab"><span class="vista" id="cp-vista"></span>
<button class="boton chico" type="button" id="cp-esp" aria-pressed="${S.esp}" title="${L('Marca los pines de arranque (A), de la flash (F), de sólo entrada (E) y del puerto serie (S)', 'Marks the strapping (A), flash (F), input-only (E) and serial port (S) pins')}">${L('especiales', 'special')}</button>
<button class="boton chico" type="button" id="cp-girar" title="${L('Girar la placa 180°', 'Rotate the board 180°')}">${ICO.girar}<span>180°</span></button></div>
<div class="panel-svg" id="cp-svg"></div><div class="panel-ley" id="cp-ley"></div></div>
<div class="detalle" id="cp-detalle" aria-live="polite"></div>`;
  $('#cp-girar').addEventListener('click', () => { S.rot = S.rot ? 0 : 180; LS.set('rot', S.rot); dibujarPanel(); });
  armarLeyenda();
  $('#cp-esp').addEventListener('click', () => { S.esp = !S.esp; LS.set('esp', S.esp); $('#cp-esp').setAttribute('aria-pressed', String(S.esp)); dibujarPanel(); });
  // botón flotante y velo para pantallas angostas
  doc.body.append(h('button', {class: 'fab', type: 'button', id: 'cp-fab', onclick: () => doc.body.classList.toggle('panel-abierto')},
    h('span', {html: ICO.placa}), L('Placa', 'Board'), h('span', {class: 'que', id: 'cp-fab-que'})));
  doc.body.append(h('div', {class: 'velo', onclick: () => doc.body.classList.remove('panel-abierto', 'indice-abierto')}));
  armarIndice();
  armarProblemas();
}
function armarIndice() {
  const ind = $('#cp-indice');
  const ol = h('ol');
  $$('#vista-guia > section').forEach((sec, i) => {
    sec.classList.add('sec');
    const h2 = $(':scope > h2', sec), num = String(i + 1).padStart(2, '0');
    const titulo = sec.dataset.t || (h2 ? visible(h2) : sec.id);
    if (h2) h2.prepend(h('span', {class: 'num', text: num}));
    const lista = sec.dataset.progreso;
    if (h2 && lista) h2.append(h('span', {class: 'prog', 'data-prog': lista}));
    ol.append(h('li', null, h('a', {href: '#' + sec.id, 'data-sec': sec.id, onclick: () => doc.body.classList.remove('indice-abierto')},
      h('span', {class: 'n', text: num}), h('span', {class: 't', text: titulo}), lista ? h('span', {class: 'b', 'data-prog': lista}) : null)));
  });
  ind.append(h('div', {class: 'titulo-ind', text: L('En esta guía', 'In this guide')}), ol,
    h('div', {class: 'pie-ind', html: L('Lo que tildás queda guardado en este navegador. <kbd>F</kbd> invierte la placa; <kbd>Esc</kbd> suelta la selección.',
      'What you tick stays saved in this browser. <kbd>F</kbd> flips the board; <kbd>Esc</kbd> clears the selection.')}));
  ind.append(h('div', {class: 'ind-prob', hidden: true}));
  observador = new IntersectionObserver(ents => {
    for (const en of ents) if (en.isIntersecting) {
      for (const a of $$('a[data-sec]', ind)) a.classList.toggle('activo', a.dataset.sec === en.target.id);
    }
  }, {rootMargin: '-30% 0px -65% 0px'});
  for (const sec of $$('#vista-guia > section')) observador.observe(sec);
}
function armarProblemas() {
  const v = $('#vista-problemas');
  const lista = problemasDelNodo();
  const cuenta = e => lista.filter(p => e === 'todas' || p.e === e).length;
  const etapas = ['todas', ...ETAPAS.filter(e => lista.some(p => p.e === e))];
  const busca = h('input', {type: 'search', placeholder: L('Buscá un síntoma: «no conecta», «relé», «NA», «0x13»…', 'Search a symptom: “no connect”, “relay”, “NO”, “0x13”…'),
    'aria-label': L('Buscar problemas', 'Search problems')});
  const filtros = h('div', {class: 'filtros', role: 'group', 'aria-label': L('Etapa', 'Stage')},
    etapas.map(e => h('button', {type: 'button', 'data-etapa': e, 'aria-pressed': String(e === 'todas')}, etapa(e), h('span', {class: 'c', text: cuenta(e)}))));
  const cont = h('div', {id: 'cp-probs'});
  for (const p of lista) cont.append(tarjetaProblema(p));
  const vacio = h('p', {class: 'sin-res', hidden: true, text: L('Nada coincide. Probá con otra palabra o mirá todas las etapas.', 'Nothing matches. Try another word or look at all stages.')});
  v.append(h('div', {class: 'prob-cab'}, h('span', {class: 'ceja', text: L('Canopilot · nodo ' + T(N.nombre), 'Canopilot · ' + T(N.nombre) + ' node')}),
    h('h1', {text: L('Problemas', 'Problems')}),
    h('p', {class: 'lead', html: L('Síntoma, qué probar primero (lo más chico que separa las causas) y las causas de la más probable a la menos. Si tocás un pin, se ilumina en la placa.',
      'Symptom, what to try first (the smallest test that tells the causes apart) and the causes from most to least likely. Touch a pin and it lights up on the board.')})),
  h('div', {class: 'buscador'}, h('span', {html: ICO.buscar}), busca), filtros, cont, vacio);
  const filtrar = () => {
    const q = sinTildes(busca.value.trim());
    let n = 0;
    for (const d of $$('.problema', cont)) {
      const ve = (S.etapa === 'todas' || d.dataset.e === S.etapa) && (!q || q.split(/\s+/).every(w => d._texto.includes(w)));
      d.hidden = !ve; if (ve) n++;
    }
    vacio.hidden = n > 0;
  };
  busca.addEventListener('input', filtrar);
  filtros.addEventListener('click', e => {
    const b = e.target.closest('button[data-etapa]');
    if (!b) return;
    S.etapa = b.dataset.etapa;
    for (const x of $$('button', filtros)) x.setAttribute('aria-pressed', String(x === b));
    for (const x of $$('[data-etapa]', $('#cp-indice'))) x.classList.toggle('activo', x.dataset.etapa === S.etapa);
    filtrar();
  });
  // en el índice, las etapas como filtros
  const ip = $('.ind-prob');
  ip.append(h('div', {class: 'titulo-ind', text: L('Etapas', 'Stages')}), h('ol', null, etapas.map(e => h('li', null,
    h('a', {href: '#problemas', 'data-etapa': e, class: e === 'todas' ? 'activo' : '', onclick: ev => { ev.preventDefault(); $(`button[data-etapa="${e}"]`, filtros).click(); doc.body.classList.remove('indice-abierto'); }},
      h('span', {class: 't', text: etapa(e)}), h('span', {class: 'b', text: cuenta(e)}))))),
  h('div', {class: 'pie-ind', html: `<a href="#">${L('← Volver a la guía', '← Back to the guide')}</a>`}));
  $('.pie-ind a', ip).addEventListener('click', e => { e.preventDefault(); irA('guia'); });
}

// ------------------------------------------------------------------------------------------------- interacciones
function dibujarPanel() {
  $('#cp-svg').innerHTML = svgPlaca();
  const P0 = pl();
  $('#cp-vista').innerHTML = `${esc(T(P0.n))} · <b>${S.lado === 'atras' ? L('soldaduras', 'solder side') : L('frente', 'front')}</b>${S.rot ? ' · 180°' : ''}`;
  $('#cp-invertir').setAttribute('aria-pressed', String(S.lado === 'atras'));
  for (const f of $$('.impresion-placas')) dibujarImpresion(f);
  indexar();
  aplicar();
}
function dibujarImpresion(f) {
  f.innerHTML = `<figure>${svgPlaca({lado: 'frente', rot: 0, esp: false, clase: 'imp'})}<figcaption>${L('Frente', 'Front')}</figcaption></figure>` +
    `<figure>${svgPlaca({lado: 'atras', rot: 0, esp: false, clase: 'imp'})}<figcaption>${L('Lado de las soldaduras', 'Solder side')}</figcaption></figure>`;
}
let kEls = [];
function indexar() { kEls = $$('[data-k]').map(e => [e, e.dataset.k.split(/\s+/)]); }
function aplicar() {
  const act = S.hover || S.sel;
  for (const [e, ks] of kEls) {
    e.classList.toggle('on', !!act && ks.some(k => act.has(k)));
    e.classList.toggle('fijo', !!S.sel && ks.some(k => S.sel.has(k)));
  }
  for (const svg of $$('svg.placa')) svg.classList.toggle('foco', !!act);
  detalle(act);
  const fq = $('#cp-fab-que');
  if (fq) { const k = act && [...act][0]; fq.textContent = k && N.pines[k] ? nombre(k) : ''; }
}
const mismo = (a, b) => (!a && !b) || (a && b && a.size === b.size && [...a].every(x => b.has(x)));
function detalle(act) {
  const box = $('#cp-detalle');
  if (!box) return;
  if (!act || !act.size) {
    box.innerHTML = `<p class="vacio">${L('<b>Pasá el mouse por un pin</b>, una fila de cableado o un nombre de pin del texto: se ilumina todo lo que va conectado ahí. Clic para dejarlo fijo; otro clic o <kbd>Esc</kbd> lo suelta.',
      '<b>Hover over a pin</b>, a wiring row or a pin name in the text: everything connected there lights up. Click to pin it; another click or <kbd>Esc</kbd> releases it.')}</p>`;
    return;
  }
  const ks = [...act], k = ks[0], fijo = S.sel && mismo(act, S.sel) ? `<span class="fijo">${L('fijo', 'pinned')}</span>` : '';
  if (k.startsWith('pin:')) {
    const [nm, v] = pl()[k[4]][+k.slice(5)], e = typeof v === 'number' ? (ESPECIALES[pl().chip] || {})[v] : null;
    box.innerHTML = `<div class="det-cab" style="--c:var(--n-gris)"><span class="dot"></span><h3>${esc(nm)}</h3>${fijo}</div>
<div class="det-gp">${typeof v === 'number' ? 'GPIO' + v : esc(TIPO_PIN[v] || v)}${e ? ` · <span class="esp">${esc(e[1])}</span>` : ''}</div>
<p class="det-pie">${L('Este nodo no lo usa.', 'This node does not use it.')}</p>`;
    return;
  }
  if (ks.length > 1 && ks.every(x => N.pines[x])) {
    const red = N.redes[N.pines[k].r], todos = ks.every(x => N.pines[x].r === N.pines[k].r);
    box.innerHTML = `<div class="det-cab" style="--c:var(--n-${colorDe(k)})"><span class="dot"></span><h3>${todos && red ? esc(T(red.n)) : L('Varios pines', 'Several pins')}</h3>${fijo}</div>
<dl>${ks.map(x => `<dt>${esc(nombre(x))}</dt><dd>${fmt(N.pines[x].t)}</dd>`).join('')}</dl>`;
    return;
  }
  const p = N.pines[k];
  if (!p) { box.innerHTML = ''; return; }
  const fis = fisicos(k), nombres = [...new Set(fis.map(f => f[2]))];
  const esps = [...new Set([].concat(gpio(k) ?? []).map(g => (ESPECIALES[pl().chip] || {})[g]).filter(Boolean).map(e => e[1]))];
  const filas = filasDe(k);
  box.innerHTML = `<div class="det-cab" style="--c:var(--n-${colorDe(k)})"><span class="dot"></span><h3>${fmt(p.t)}</h3>${fijo}</div>
<div class="det-gp">${esc(nombre(k))}${!p.p && nombres.length ? ` · ${L('en la placa', 'on the board')}: ${esc(nombres.join(', '))}` : ''}${esps.length ? ` · <span class="esp">${esc(esps.join('; '))}</span>` : ''}</div>
<dl>${p.va ? `<dt>${L('Va a', 'Goes to')}</dt><dd>${fmt(p.va)}</dd>` : ''}${p.nota ? `<dt>${L('Nota', 'Note')}</dt><dd>${fmt(p.nota)}</dd>` : ''}${p.falla ? `<dt>${L('Si falla', 'If it fails')}</dt><dd>${fmt(p.falla)}</dd>` : ''}</dl>
${filas.length ? `<div class="det-cx"><h4>${L(`Cables (${filas.filter(f => LISTAS.hecho.has(f[0])).length} de ${filas.length} hechos)`, `Wires (${filas.filter(f => LISTAS.hecho.has(f[0])).length} of ${filas.length} done)`)}</h4><ul>${filas.map(([id, g, f]) =>
    `<li class="${LISTAS.hecho.has(id) ? 'hecho' : ''}"><input type="checkbox" data-lista="hecho" data-id="${id}" aria-label="${L('Hecho', 'Done')}"${LISTAS.hecho.has(id) ? ' checked' : ''}><a href="#f-${id}">${sinEtiquetas(fmt(g.t)).trim()}: ${sinEtiquetas(fmt(f[1]))} → ${sinEtiquetas(fmt(f[2]))}</a></li>`).join('')}</ul></div>` : ''}`;
  // las referencias de adentro del detalle no necesitan su propio resaltado
}
function sincronizar() {
  for (const i of $$('input[data-lista]')) {
    const v = LISTAS[i.dataset.lista].has(i.dataset.id);
    i.checked = v;
    const it = i.closest('[data-item]');
    if (it) it.classList.toggle(i.dataset.lista === 'mat' ? 'tengo' : 'hecho', v);
    const li = i.closest('li');
    if (li && li.closest('.det-cx')) li.classList.toggle('hecho', v);
  }
}
function progreso() {   // los grupos opcionales y los materiales opcionales no cuentan para el total
  const obl = gruposConex().filter(g => !g.op), mats = (N.materiales || []).flatMap(itemsMat).filter(it => !it[4]);
  const totales = {hecho: obl.reduce((a, g) => a + g.filas.length, 0), mat: mats.length, banco: dePlaca(N.banco).length};
  const cuenta = l => l === 'hecho' ? obl.reduce((a, g) => a + g.filas.filter(f => LISTAS.hecho.has(f[0])).length, 0)
    : l === 'mat' ? mats.filter(it => LISTAS.mat.has(it[0])).length
      : dePlaca(N.banco).filter(b => LISTAS.banco.has(b.id)).length;
  for (const e of $$('[data-prog]')) {
    const l = e.dataset.prog, c = cuenta(l), t = totales[l];
    e.textContent = `${c}/${t}`;
    e.classList.toggle('lleno', t > 0 && c === t);
  }
  for (const e of $$('[data-barra]')) {
    const l = e.dataset.barra, c = cuenta(l), t = totales[l] || 0;
    $('i', e).style.width = (t ? 100 * c / t : 0) + '%';
    $('.cuenta', e).textContent = `${c} ${L('de', 'of')} ${t} ${e.dataset.texto}`;
  }
  for (const g of N.conex || []) for (const e of $$(`[data-prog-grupo="${g.id}"]`)) {
    const c = g.filas.filter(f => LISTAS.hecho.has(f[0])).length;
    e.textContent = `${c}/${g.filas.length}`;
    e.classList.toggle('lleno', c === g.filas.length);
  }
}
function marcar(lista, id, v) {
  const st = LISTAS[lista];
  if (v) st.add(id); else st.delete(id);
  LN.set(lista, [...st]);
  sincronizar();
  progreso();
  if (lista === 'hecho') {   // las tildes de la placa
    const svg = $('#cp-svg');
    if (svg) { svg.innerHTML = svgPlaca(); indexar(); aplicar(); }
  }
}
function montarTodo() {
  for (const el of $$('[data-render]')) {
    const r = R[el.dataset.render];
    if (!r) continue;
    montados.push([el, r]);
    r(el);
  }
}
function redibujar() {
  for (const [el, r] of montados) { el.innerHTML = ''; r(el); }
  for (const el of $$('[data-widget]')) if (!el._montado && W[el.dataset.widget]) { el._montado = true; W[el.dataset.widget](el); }
  for (const f of $$('figure[data-fig]')) dibujarFigura(f);
  refrescar();
  progreso();
}
// La leyenda lista sólo las redes con algún pin en la placa elegida.
function armarLeyenda() {
  const ley = $('#cp-ley');
  ley.replaceChildren();
  for (const [id, red] of Object.entries(N.redes)) {
    const ks = Object.keys(N.pines).filter(k => N.pines[k].r === id && fisicos(k).length).join(' ');
    if (ks) ley.append(h('button', {type: 'button', class: 'ley', 'data-k': ks, style: `--c:var(--n-${red.c})`, text: T(red.n)}));
  }
}
function cambiarPlaca(p) {
  if (!placasNodo.includes(p)) return;
  S.placa = p; LN.set('placa', p); LS.set('placa', p);
  S.sel = null; S.hover = null;
  redibujar();
  dibujarPanel();
  armarLeyenda();
  $('#vista-problemas').replaceChildren(); $('.ind-prob').replaceChildren(); armarProblemas();
  doc.dispatchEvent(new CustomEvent('cp:placa', {detail: p}));
}
function cambiarLado() {
  S.lado = S.lado === 'atras' ? 'frente' : 'atras';
  LS.set('lado', S.lado);
  for (const f of $$('figure[data-fig]')) if (FIG_GIRA.has(f.dataset.fig)) dibujarFigura(f);
  dibujarPanel();
  doc.dispatchEvent(new CustomEvent('cp:lado', {detail: S.lado}));
}
function cambiarTema() {
  S.tema = {auto: 'claro', claro: 'oscuro', oscuro: 'auto'}[S.tema];
  LS.set('tema', S.tema);
  aplicarTema();
  tituloTema();
}
function tituloTema() {
  const b = $('#cp-tema'), t = {auto: L('automático (el del sistema)', 'automatic (the system one)'), claro: L('claro', 'light'), oscuro: L('oscuro', 'dark')}[S.tema];
  b.title = L('Tema: ' + t + '. Tocá para cambiarlo.', 'Theme: ' + t + '. Tap to change it.');
  b.setAttribute('aria-label', L('Tema ', 'Theme ') + t);
  $('#cp-tema-t').textContent = L('Tema ', 'Theme ') + {auto: L('automático', 'automatic'), claro: L('claro', 'light'), oscuro: L('oscuro', 'dark')}[S.tema];
}
function cambiarIdioma() {   // recarga en el otro idioma y vuelve a la sección que se estaba leyendo
  LS.set('idioma', L('en', 'es'));
  const sec = $('#cp-indice a.activo');
  try { sessionStorage.setItem('cp-web:volver', S.vista === 'guia' && sec ? sec.dataset.sec : ''); } catch { /* sin almacenamiento */ }
  history.scrollRestoration = 'manual';   // si no, el navegador repone el scroll de antes, que en el otro idioma cae en otro lado
  location.reload();
}
// El texto que se ve de un elemento con su contenido en los dos idiomas.
function visible(e) { return ($(`:scope > [lang="${IDIOMA}"]`, e) || e).textContent.trim(); }
function verVista(v) {
  S.vista = v;
  $('#vista-guia').hidden = v !== 'guia';
  $('#vista-problemas').hidden = v !== 'problemas';
  for (const b of $$('.vistas button')) b.setAttribute('aria-pressed', String(b.dataset.vista === v));
  $('#cp-indice > ol').hidden = v !== 'guia';
  for (const e of $$('#cp-indice > .titulo-ind, #cp-indice > .pie-ind')) e.hidden = v !== 'guia';
  $('.ind-prob').hidden = v !== 'problemas';
}
function irA(v) {
  if (v === 'problemas') { if (location.hash !== '#problemas') location.hash = 'problemas'; else verVista(v); }
  else { history.pushState(null, '', location.pathname + location.search); verVista('guia'); scrollTo({top: 0}); }
}
function ruta() {
  const hs = decodeURIComponent(location.hash.slice(1));
  if (hs === 'problemas' || hs.startsWith('p-')) {
    verVista('problemas');
    if (hs.startsWith('p-')) {
      const d = doc.getElementById(hs);
      if (d) {
        d.open = true; d.hidden = false;
        for (const x of $$('.problema.destacado')) x.classList.remove('destacado');
        d.classList.add('destacado');
        requestAnimationFrame(() => d.scrollIntoView({block: 'start'}));
      }
    } else scrollTo({top: 0});
  } else {
    if (S.vista !== 'guia') verVista('guia');
    if (hs) irAncla(hs);
  }
}
// Un grupo de conexiones que no es de la placa elegida no se dibuja: cx-pwr con una Waveshare va a su variante
// (cx-pwr-ws) o al cableado. Abre los <details> que lo envuelven y lo vuelve a ubicar cuando terminan de cargar los
// esquemas, que corren lo de abajo.
function irAncla(id) {
  const el = doc.getElementById(id) || (/^cx-[\w-]+$/.test(id) && ($(`[id^="${id}-"]`) || doc.getElementById('cableado')));
  if (!el) return;
  for (let d = el.closest('details'); d; d = d.parentElement.closest('details')) d.open = true;
  const ir = () => requestAnimationFrame(() => el.scrollIntoView());
  ir();
  Promise.all($$('img').map(i => i.decode().catch(() => {}))).then(ir);
}
function eventos() {
  doc.addEventListener('pointerover', e => {
    const el = e.target.closest && e.target.closest('[data-k]');
    const ks = el ? new Set(el.dataset.k.split(/\s+/)) : null;
    if (!mismo(ks, S.hover)) { S.hover = ks; aplicar(); }
  });
  raiz.addEventListener('pointerleave', () => { if (S.hover) { S.hover = null; aplicar(); } });
  doc.addEventListener('click', e => {   // también las leyendas: fijan la red entera
    if (e.target.closest('input, button:not(.ley), a, select, label, summary, textarea')) return;
    const el = e.target.closest('[data-k]');
    if (!el) return;
    const ks = new Set(el.dataset.k.split(/\s+/));
    S.sel = mismo(ks, S.sel) ? null : ks;
    aplicar();
  });
  doc.addEventListener('click', e => {   // el menú de opciones de pantallas angostas se cierra al tocar afuera
    if (doc.body.classList.contains('ajustes-abiertos') && !e.target.closest('.barra .der, #cp-mas')) doc.body.classList.remove('ajustes-abiertos');
  });
  doc.addEventListener('change', e => {
    const i = e.target;
    if (i.matches && i.matches('input[data-lista]')) marcar(i.dataset.lista, i.dataset.id, i.checked);
  });
  doc.addEventListener('focusin', e => {
    const el = e.target.closest && e.target.closest('svg.placa [data-k], .tarjeta[data-k]');
    if (el) { S.hover = new Set(el.dataset.k.split(/\s+/)); aplicar(); }
  });
  doc.addEventListener('keydown', e => {
    const escribiendo = e.target.closest && e.target.closest('input, select, textarea');
    if (e.key === 'Escape') {
      const cl = doc.body.classList;
      if (cl.contains('panel-abierto') || cl.contains('indice-abierto') || cl.contains('ajustes-abiertos')) cl.remove('panel-abierto', 'indice-abierto', 'ajustes-abiertos');
      else if (S.sel) { S.sel = null; aplicar(); }
      return;
    }
    if (escribiendo || e.ctrlKey || e.metaKey || e.altKey) return;
    if ((e.key === 'Enter' || e.key === ' ') && e.target.closest('svg.placa [data-k], .tarjeta[data-k]')) {
      e.preventDefault();
      const ks = new Set(e.target.closest('[data-k]').dataset.k.split(/\s+/));
      S.sel = mismo(ks, S.sel) ? null : ks; aplicar();
    } else if (e.key === 'f' || e.key === 'F') cambiarLado();
    else if (e.key === '/' && S.vista === 'problemas') { e.preventDefault(); $('#vista-problemas input[type=search]').focus(); }
  });
  doc.addEventListener('click', e => {
    const img = e.target.closest('.esquema img');
    if (img) lupa(img);
  });
  doc.addEventListener('keydown', e => {
    if ((e.key === 'Enter' || e.key === ' ') && e.target.matches && e.target.matches('.esquema img')) { e.preventDefault(); lupa(e.target); }
  });
  addEventListener('hashchange', ruta);
  addEventListener('popstate', ruta);
  const abiertos = [];
  addEventListener('beforeprint', () => {
    for (const d of $$('details:not([open])')) { d.open = true; abiertos.push(d); }
    for (const d of $$('.problema')) d.hidden = false;
  });
  addEventListener('afterprint', () => { while (abiertos.length) abiertos.pop().open = false; });
}
function iniciar() {
  armarCascara();
  montarTodo();
  if (IDIOMA === 'en') {
    doc.title = T(N.nombre) + ' node · Canopilot';
    for (const a of ['alt', 'title', 'aria-label', 'src']) for (const e of $$(`[data-${a}-en]`)) e.setAttribute(a, e.getAttribute(`data-${a}-en`));
  }
  for (const img of $$('.esquema img')) { img.tabIndex = 0; img.setAttribute('role', 'button'); img.title = L('Ampliar', 'Enlarge'); }
  for (const el of $$('[data-widget]')) if (W[el.dataset.widget]) { el._montado = true; W[el.dataset.widget](el); }
  for (const f of $$('figure[data-fig]')) if (!f._opc) dibujarFigura(f);
  const secPlaca = $('#placa');
  if (secPlaca) secPlaca.append(h('div', {class: 'impresion-placas solo-impresion'}));
  expandir($('#vista-guia'));
  refrescar();
  dibujarPanel();
  sincronizar();
  progreso();
  eventos();
  ruta();
  try {
    const v = sessionStorage.getItem('cp-web:volver');
    sessionStorage.removeItem('cp-web:volver');
    if (v && !location.hash) irAncla(v);
  } catch { /* sin almacenamiento */ }
  doc.dispatchEvent(new CustomEvent('cp:listo'));
}
if (doc.readyState === 'loading') doc.addEventListener('DOMContentLoaded', iniciar); else setTimeout(iniciar);

return {h, esc, fmt, T, L, LN, LS, S, nombre, numero, gpio, colorDe, figura, refrescar, copiar, indexar: () => { indexar(); aplicar(); },
  widget: (n, f) => { W[n] = f; }};
})();
