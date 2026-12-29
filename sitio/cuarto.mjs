// El hero de la portada: una sala oscura con una carpa de cultivo en corte.
// Unidades: centímetros. x a la derecha-abajo, y a la izquierda-abajo, z arriba. Las paredes de la carpa en x = ANCHO
// e y = FONDO están cortadas para ver adentro.
// Lo usa tools/sitio.mjs: figura (el SVG en su <div>), css y js van a los marcadores <!--CUARTO-->, /*CUARTO_CSS*/ y
// /*CUARTO_JS*/ de sitio/inicio.html. El kit de dibujo es tools/anatomy (MIT).
import * as k from "../tools/anatomy/iso-kit.mjs";
import * as G from "../tools/anatomy/lathe.mjs";
import { tubePieces, tubeSvg } from "../tools/anatomy/tube.mjs";

// ── Medidas ──────────────────────────────────────────────
const ANCHO = 150, FONDO = 120, ALTO = 200;           // carpa
const CUARTO = { x0: -22, x1: 224, y0: -28, y1: 150, alto: 232 };
const MACETAS = [[36, 42], [84, 40], [38, 88], [86, 86]];
const R_MACETA = 13.5, H_MACETA = 22;
const LAMPARA = { x: 16, y: 22, w: 88, d: 86, z: 172, h: 3 };
const BARRAS_Y = [25, 41, 57, 73, 89, 105];
const FILTRO = { x: 26, y: 11, r: 9, z0: 128, z1: 164 };
const EXTRACTOR = { r: 7.2, z0: 166, z1: 181 };
const DESHU = { x: 114, y: 6, w: 32, d: 24, h: 54 };
const VENTI = { poste: [ANCHO, 0], z: 124, c: [141, 9, 128], r: 9.5 };
const CLIMA = { x: 61, y: 73, z0: 84, z1: 108, r: 2.4 };
const POTENCIA = { x: 172, y: CUARTO.y0, w: 34, d: 10, z: 104, h: 44 };
const GARRAFA = { x: 196, y: 26, r: 10, h: 82 };

const P = k.fitProjection(
  [[CUARTO.x0, CUARTO.y1, 0], [CUARTO.x1, CUARTO.y0, 0], [CUARTO.x0, CUARTO.y0, ALTO + 6], [CUARTO.x1, CUARTO.y1, 0], [ANCHO, FONDO, 0]],
  760, 700, { pad: 6, azimuth: 45, elevation: 32 },
);
const at = (p) => k.iso(p, P);
const fx = (n) => +n.toFixed(1);
const poly = (pts) => "M" + pts.map((p) => at(p).map(fx).join(" ")).join("L") + "Z";
const linea = (pts) => "M" + pts.map((p) => at(p).map(fx).join(" ")).join("L");
const S = (paths, style) => k.solidSvg(paths, style);
const L = (d, style) => k.lineSvg(d, style);
const D = (pts, style) => k.dotsSvg(pts.map(at), style);
const prof = (p) => k.depthOf(p, P);

// Generador determinista para que el dibujo no cambie entre builds.
let semilla = 7;
const azar = () => ((semilla = (semilla * 16807) % 2147483647) - 1) / 2147483646;

// ── La sala ────────────────────────────────────────────
function cuarto() {
  const { x0, x1, y0, y1, alto } = CUARTO;
  const out = [];
  out.push(`<path class="c-pared c-pared-a" d="${poly([[x0, y0, 0], [x1, y0, 0], [x1, y0, alto], [x0, y0, alto]])}"/>`);
  out.push(`<path class="c-pared c-pared-b" d="${poly([[x0, y0, 0], [x0, y1, 0], [x0, y1, alto], [x0, y0, alto]])}"/>`);
  out.push(`<path class="c-piso" d="${poly([[x0, y0, 0], [x1, y0, 0], [x1, y1, 0], [x0, y1, 0]])}"/>`);
  // zócalos
  out.push(S(k.slabOf({ x: x0, y: y0, w: x1 - x0, d: 1.4, r: 0 }, 0, 8, P, 1), { tone: "lo", crease: "none", className: "c-zocalo" }));
  out.push(S(k.slabOf({ x: x0, y: y0, w: 1.4, d: y1 - y0, r: 0 }, 0, 8, P, 1), { tone: "lo", crease: "none", className: "c-zocalo" }));
  // tablas del piso
  const tablas = [];
  for (let x = x0 + 22; x < x1; x += 22) tablas.push(linea([[x, y0 + 1.4, 0], [x, y1, 0]]));
  out.push(L(tablas.join(""), { tone: "faint", className: "c-tabla" }));
  // enchufe y caja de luz en la pared del fondo
  out.push(S(k.slabOf({ x: 214, y: y0, w: 8, d: 0.8, r: 0.6 }, 30, 12, P, 2), { tone: "lo", crease: "none" }));
  out.push(D([[217, y0 + 0.9, 37], [219, y0 + 0.9, 37]], { size: 0.6, tone: "mid" }));
  return out.join("");
}

// La luz que sale por el corte de la carpa y cae al piso de la sala.
function derrame() {
  return `<path class="c-derrame" fill="url(#derrame)" d="${poly([[0, FONDO, 0.2], [ANCHO, FONDO, 0.2], [ANCHO, 0, 0.2], [ANCHO + 60, 0, 0.2], [ANCHO + 60, FONDO + 30, 0.2], [0, CUARTO.y1, 0.2]])}"/>`;
}

// ── La Potencia en la pared y la garrafa de CO₂ ─────────
function potencia() {
  const B = POTENCIA, out = [];
  const plan = { x: B.x, y: B.y, w: B.w, d: B.d, r: 1.6 };
  out.push(S(k.slabOf(plan, B.z, B.h, P, 4, 0.6), { tone: "mid", className: "c-caja" }));
  // tapa con sus cuatro tornillos y el canal del burlete
  const frente = B.y + B.d;
  out.push(L(linea([[B.x + 2, frente, B.z + 2], [B.x + B.w - 2, frente, B.z + 2], [B.x + B.w - 2, frente, B.z + B.h - 2], [B.x + 2, frente, B.z + B.h - 2], [B.x + 2, frente, B.z + 2]]), { tone: "lo" }));
  out.push(D([[B.x + 3.5, frente, B.z + 3.5], [B.x + B.w - 3.5, frente, B.z + 3.5], [B.x + 3.5, frente, B.z + B.h - 3.5], [B.x + B.w - 3.5, frente, B.z + B.h - 3.5]], { size: 0.7, tone: "mid" }));
  // placa de rótulo y cuatro LEDs de relé (luz, extractor, deshu, CO₂)
  out.push(L(linea([[B.x + 6, frente, B.z + B.h - 9], [B.x + 20, frente, B.z + B.h - 9]]) + linea([[B.x + 6, frente, B.z + B.h - 12], [B.x + 16, frente, B.z + B.h - 12]]), { tone: "mid" }));
  ["luz", "ext", "deshu", "co2"].forEach((id, i) => {
    const p = at([B.x + 7 + i * 6.6, frente + 0.1, B.z + 14]);
    out.push(`<circle class="c-led" data-rele="${id}" cx="${fx(p[0])}" cy="${fx(p[1])}" r="2.1"/>`);
  });
  // prensacables abajo
  for (let i = 0; i < 4; i++) {
    const x = B.x + 6 + i * 7.4;
    out.push(S(k.cylinder(x, B.y + B.d / 2, 1.9, B.z - 3.5, 3.5, P, 18), { tone: "mid", crease: "none", className: "c-caja" }));
  }
  // cables que bajan por la pared y van hacia la carpa
  const cables = [];
  for (let i = 0; i < 4; i++) {
    const x = B.x + 6 + i * 7.4, y = B.y + 1.2 + i * 0.9;
    cables.push([[x, B.y + B.d / 2, B.z - 3.5], [x, y, B.z - 16], [x, y, 6 + i * 1.3], [ANCHO - 6, y, 6 + i * 1.3]]);
  }
  for (const ruta of cables) {
    const r = G.fillet(ruta, 4, 8, { P, tube: 0.7 });
    for (const pieza of tubePieces(r, 0.7, P, { maxLength: 40, spacing: 0.8 })) out.push(tubeSvg(pieza, { tone: "lo" }));
  }
  // la Potencia lee la puerta: un switch de microondas en el marco de la carpa, con su cable
  return out.join("");
}

function garrafa() {
  const { x, y, r, h } = GARRAFA, out = [];
  const F = G.frameAlong([x, y, 0], [0, 0, 1]);
  const perfil = [];
  for (let i = 0; i <= 8; i++) { const a = (i / 8) * Math.PI / 2; perfil.push([h - r + Math.sin(a) * r * 0.82, r * Math.cos(a) * 0.98 + 0.02 * r]); }
  out.push(S(G.solidOf([[0, r * 0.96], [1.2, r], ...perfil.filter(([s]) => s > 1.2), [h + 1.2, 2.4]], F, P), { tone: "mid", className: "c-garrafa" }));
  // banda y etiqueta
  out.push(L(k.sideArc(x, y, r, 12, P, 32) + k.sideArc(x, y, r, 54, P, 32), { tone: "lo" }));
  // válvula, regulador con dos manómetros y la electroválvula
  const top = h + 1;
  out.push(S(k.cylinder(x, y, 2.2, top, 6, P, 20), { tone: "mid", className: "c-metal" }));
  out.push(S(k.slabOf({ x: x - 3, y: y - 3, w: 6, d: 6, r: 1 }, top + 6, 6, P, 3, 0.4), { tone: "mid", className: "c-metal" }));
  for (const [dx, dz] of [[-6, 9], [6, 9]]) {
    const c = [x + dx, y + 3, top + dz];
    const ring = Array.from({ length: 28 }, (_, i) => { const a = (i / 28) * Math.PI * 2; return [c[0] + Math.cos(a) * 3, c[1], c[2] + Math.sin(a) * 3]; });
    out.push(`<path class="c-manometro" d="${poly(ring)}"/>`);
    out.push(L(linea([[c[0], c[1], c[2]], [c[0] + 1.6, c[1], c[2] + 1.6]]), { tone: "hi" }));
    out.push(L(linea([[x + dx * 0.5, y + 1, top + 9], [c[0] - Math.sign(dx) * 3, c[1], c[2]]]), { tone: "mid" }));
  }
  out.push(S(k.slabOf({ x: x - 2.6, y: y - 2.6 - 7, w: 5.2, d: 5.2, r: 0.8 }, top + 6.5, 8, P, 3, 0.4), { tone: "mid", className: "c-solenoide" }));
  const led = at([x + 2.7, y - 7, top + 12]);
  out.push(`<circle class="c-led" data-rele="co2" cx="${fx(led[0])}" cy="${fx(led[1])}" r="1.6"/>`);
  // cadena a la pared
  out.push(L(k.sideArc(x, y, r + 0.4, 60, P, 32), { tone: "mid", dotted: true }));
  return out.join("");
}

// La manguera de CO₂: de la electroválvula, por arriba del marco, a la difusión sobre las plantas.
function manguera() {
  const { x, y, h } = GARRAFA;
  const ruta = G.fillet([[x, y - 9.5, h + 10.5], [x, y - 9.5, 150], [ANCHO + 2, 22, ALTO + 2], [118, 22, ALTO + 2], [118, 22, 150]], 8, 10, { P, tube: 0.9 });
  const out = [];
  for (const pieza of tubePieces(ruta, 0.9, P, { maxLength: 30, spacing: 0.8 })) out.push(tubeSvg(pieza, { tone: "mid" }));
  out.push(`<path class="c-flujo" d="${linea(G.resample(ruta, 3))}"/>`);
  // difusor perforado al final
  out.push(S(k.cylinder(118, 22, 1.8, 140, 10, P, 18), { tone: "mid", className: "c-metal" }));
  out.push(D([[118, 23.8, 143], [118, 23.8, 146], [118, 23.8, 149]], { size: 0.5, tone: "hi" }));
  return out.join("");
}

// ── La carpa ─────────────────────────────────────────────
function carpaFondo() {
  const out = [];
  // piso de la carpa (bandeja estanca) y las dos paredes del fondo, forradas de mylar por dentro
  out.push(`<path class="c-sombra" d="${poly([[-6, -6, 0], [ANCHO + 10, -6, 0], [ANCHO + 14, FONDO + 14, 0], [-6, FONDO + 10, 0]])}"/>`);
  out.push(`<path class="t-pared t-pared-a" d="${poly([[0, 0, 0], [ANCHO, 0, 0], [ANCHO, 0, ALTO], [0, 0, ALTO]])}"/>`);
  out.push(`<path class="t-pared t-pared-b" d="${poly([[0, 0, 0], [0, FONDO, 0], [0, FONDO, ALTO], [0, 0, ALTO]])}"/>`);
  out.push(`<path class="t-piso" d="${poly([[0, 0, 0], [ANCHO, 0, 0], [ANCHO, FONDO, 0], [0, FONDO, 0]])}"/>`);
  // costuras verticales y el pliegue de la bandeja
  const cost = [];
  for (const f of [1 / 3, 2 / 3]) { cost.push(linea([[ANCHO * f, 0.2, 14], [ANCHO * f, 0.2, ALTO]])); cost.push(linea([[0.2, FONDO * f, 14], [0.2, FONDO * f, ALTO]])); }
  cost.push(linea([[0.2, FONDO, 14], [0.2, 0.2, 14], [ANCHO, 0.2, 14]]));
  out.push(L(cost.join(""), { tone: "lo", className: "t-costura" }));
  // arrugas del mylar: pocas, finas, que nacen y mueren en las costuras
  const arr = [];
  for (let i = 0; i < 9; i++) {
    const x = 8 + azar() * (ANCHO - 16), z0 = 30 + azar() * 80;
    arr.push(linea([[x, 0.2, z0], [x + 3 * (azar() - 0.5), 0.2, z0 + 30 + azar() * 40]]));
  }
  for (let i = 0; i < 7; i++) {
    const y = 8 + azar() * (FONDO - 16), z0 = 30 + azar() * 80;
    arr.push(linea([[0.2, y, z0], [0.2, y + 3 * (azar() - 0.5), z0 + 30 + azar() * 40]]));
  }
  out.push(L(arr.join(""), { tone: "faint", className: "t-arruga" }));
  // ventana de ventilación pasiva con malla, abajo en la pared izquierda
  const v = { y: 70, z: 22, w: 30, h: 16 };
  out.push(`<path class="t-malla" d="${poly([[0.3, v.y, v.z], [0.3, v.y + v.w, v.z], [0.3, v.y + v.w, v.z + v.h], [0.3, v.y, v.z + v.h]])}"/>`);
  const malla = [];
  for (let y = v.y + 2; y < v.y + v.w; y += 2) malla.push(linea([[0.3, y, v.z], [0.3, y, v.z + v.h]]));
  for (let z = v.z + 2; z < v.z + v.h; z += 2) malla.push(linea([[0.3, v.y, z], [0.3, v.y + v.w, z]]));
  out.push(L(malla.join(""), { tone: "faint" }));
  out.push(L(linea([[0.3, v.y - 3, v.z - 3], [0.3, v.y + v.w + 3, v.z - 3], [0.3, v.y + v.w + 3, v.z + v.h + 3], [0.3, v.y - 3, v.z + v.h + 3], [0.3, v.y - 3, v.z - 3]]), { tone: "lo", className: "t-costura" }));
  // boca para el ducto del extractor y boca para cables, en la pared del fondo
  const boca = (cx, cz, r) => Array.from({ length: 32 }, (_, i) => { const a = (i / 32) * Math.PI * 2; return [cx + Math.cos(a) * r, 0.3, cz + Math.sin(a) * r]; });
  out.push(`<path class="t-boca" d="${poly(boca(FILTRO.x, 190, 8.6))}"/>`);
  out.push(L(linea([...boca(FILTRO.x, 190, 10.6), boca(FILTRO.x, 190, 10.6)[0]]), { tone: "lo", className: "t-costura" }));
  out.push(`<path class="t-boca" d="${poly(boca(ANCHO - 12, 12, 4))}"/>`);
  out.push(L(linea([...boca(ANCHO - 12, 12, 6), boca(ANCHO - 12, 12, 6)[0]]), { tone: "lo", className: "t-costura" }));
  return out.join("");
}

const caño = (a, b, r = 1.3) => {
  const ruta = [a, b];
  return tubePieces(ruta, r, P, { maxLength: 400, spacing: 4 }).map((p) => tubeSvg(p, { tone: "mid" })).join("");
};
const esquinero = (x, y, z) => S(k.slabOf({ x: x - 2.2, y: y - 2.2, w: 4.4, d: 4.4, r: 0.8 }, z - 2.2, 4.4, P, 3, 0.4), { tone: "mid", className: "t-esquinero" });

function marcoFondo() {
  return [
    caño([0, 0, 0], [0, 0, ALTO]), caño([ANCHO, 0, 0], [ANCHO, 0, ALTO]), caño([0, FONDO, 0], [0, FONDO, ALTO]),
    caño([0, 0, ALTO], [ANCHO, 0, ALTO]), caño([0, 0, ALTO], [0, FONDO, ALTO]),
    esquinero(0, 0, ALTO), esquinero(ANCHO, 0, ALTO), esquinero(0, FONDO, ALTO),
    // barras transversales de carga, de las que cuelga la lámpara
    caño([0, LAMPARA.y, ALTO - 1], [ANCHO, LAMPARA.y, ALTO - 1], 1), caño([0, LAMPARA.y + LAMPARA.d, ALTO - 1], [ANCHO, LAMPARA.y + LAMPARA.d, ALTO - 1], 1),
  ].join("");
}
function marcoFrente() {
  return [
    caño([ANCHO, 0, ALTO], [ANCHO, FONDO, ALTO]), caño([0, FONDO, ALTO], [ANCHO, FONDO, ALTO]), caño([ANCHO, FONDO, 0], [ANCHO, FONDO, ALTO]),
    esquinero(ANCHO, FONDO, ALTO),
    // el corte de la tela: una franja angosta que queda en los bordes
    `<path class="t-corte" d="${poly([[ANCHO, 0, 0], [ANCHO, FONDO, 0], [ANCHO, FONDO, 9], [ANCHO, 0, 9]])}"/>`,
    `<path class="t-corte" d="${poly([[0, FONDO, 0], [ANCHO, FONDO, 0], [ANCHO, FONDO, 9], [0, FONDO, 9]])}"/>`,
    L(linea([[ANCHO, 0, 9], [ANCHO, FONDO, 9], [0, FONDO, 9]]), { tone: "mid" }),
  ].join("");
}

// ── Filtro de carbón, extractor y ducto ─────────────────
function extraccion() {
  const { x, y, r, z0, z1 } = FILTRO, out = [];
  // correas que lo cuelgan de la barra del fondo
  out.push(L(linea([[x - 6, y - 4, z1 + 2], [x - 6, 0.6, ALTO - 1]]) + linea([[x + 6, y - 4, z1 + 2], [x + 6, 0.6, ALTO - 1]]), { tone: "mid" }));
  out.push(S(k.cylinder(x, y, r, z0, z1 - z0, P, 40, 0.5), { tone: "mid", className: "c-filtro" }));
  // malla perforada: puntos por anillos, más densos al frente
  const pts = [];
  for (let z = z0 + 3; z < z1 - 2; z += 2.4) for (let i = 0; i < 26; i++) { const a = (i / 26) * Math.PI * 2; pts.push([x + Math.cos(a) * r, y + Math.sin(a) * r, z]); }
  out.push(k.dotsSvg(pts.filter(([px, py]) => (px - x) + (py - y) > 2).map(at), { size: 0.32, tone: "lo" }));
  out.push(L(k.sideArc(x, y, r, z0 + 1.5, P, 40) + k.sideArc(x, y, r, z1 - 1.5, P, 40), { tone: "lo" }));
  out.push(S(k.cylinder(x, y, 5, z1, 2, P, 28), { tone: "mid", className: "c-metal" }));
  // extractor en línea con sus dos bridas y la caja de conexión
  const e = EXTRACTOR;
  out.push(S(k.cylinder(x, y, e.r - 1.6, e.z0, 2, P, 28), { tone: "mid", className: "c-metal" }));
  out.push(S(k.cylinder(x, y, e.r, e.z0 + 2, e.z1 - e.z0 - 4, P, 36, 0.6), { tone: "mid", className: "c-extractor" }));
  out.push(L(k.sideArc(x, y, e.r, e.z0 + 5, P, 30) + k.sideArc(x, y, e.r, e.z1 - 5, P, 30), { tone: "lo" }));
  out.push(S(k.slabOf({ x: x + e.r - 1.5, y: y - 2.5, w: 3.5, d: 5, r: 0.6 }, e.z0 + 5, 6, P, 3, 0.3), { tone: "mid", className: "c-extractor" }));
  out.push(S(k.cylinder(x, y, e.r - 1.6, e.z1 - 2, 2, P, 28), { tone: "mid", className: "c-metal" }));
  // ducto corrugado hasta la boca de la pared
  const ruta = G.fillet([[x, y, e.z1], [x, y, 189.5], [x, 0.3, 190]], 6, 10, { P, tube: 5 });
  const anillos = { every: 1.3, tone: "faint" };
  for (const pieza of tubePieces(ruta, 5, P, { maxLength: 30, spacing: 0.8, rings: anillos })) out.push(tubeSvg(pieza, { tone: "mid" }));
  out.push(`<path class="c-flujo c-flujo-ext" d="${linea(G.resample([[x, y, z0 + 4], [x, y, 189.5], [x, 0.3, 190]], 3))}"/>`);
  // cable del extractor por la pared, hasta la boca de cables
  out.push(L(linea([[x + e.r + 2, y, e.z0 + 6], [x + e.r + 2, 0.5, e.z0 + 6], [ANCHO - 12, 0.5, e.z0 + 6], [ANCHO - 12, 0.5, 18]]), { tone: "mid" }));
  return out.join("");
}

// ── Deshumidificador ─────────────────────────────────────
function deshumidificador() {
  const { x, y, w, d, h } = DESHU, out = [];
  const plan = { x, y, w, d, r: 3 };
  out.push(S(k.slabOf(plan, 1.5, h, P, 6, 1), { tone: "mid", className: "c-deshu" }));
  for (const [cx, cy] of [[x + 4, y + d - 4], [x + w - 4, y + d - 4], [x + w - 4, y + 4]]) out.push(S(k.cylinder(cx, cy, 1.6, 0, 1.5, P, 14), { tone: "lo", crease: "none" }));
  // rejilla de salida arriba, manija y el tanque de agua al frente
  const top = 1.5 + h;
  const rej = k.topTicks(x + 5, x + w - 12, 1.6, 100, y + 4, top, [d - 8, d - 8], P);
  out.push(L((rej.minor || "") + (rej.major || ""), { tone: "lo" }));
  out.push(S(k.slabOf({ x: x + w - 10, y: y + 5, w: 6, d: d - 10, r: 1 }, top, 0.8, P, 3), { tone: "mid", crease: "none", className: "c-deshu" }));
  const fr = y + d;
  out.push(L(linea([[x + 3, fr, 6], [x + w - 3, fr, 6], [x + w - 3, fr, 22], [x + 3, fr, 22], [x + 3, fr, 6]]), { tone: "lo" }));
  out.push(L(linea([[x + w / 2 - 5, fr, 19], [x + w / 2 + 5, fr, 19]]), { tone: "mid" }));
  // panel: pantalla con la humedad y LED de compresor
  out.push(`<path class="c-pantalla" d="${poly([[x + 6, fr + 0.1, h - 12], [x + 20, fr + 0.1, h - 12], [x + 20, fr + 0.1, h - 4], [x + 6, fr + 0.1, h - 4]])}"/>`);
  out.push(k.faceTextSvg(k.sideMatrix([x + 13, fr + 0.15], h - 5.6, P, "left"), "61", { size: 6, tone: "hi", anchor: "middle" }).replace("<text", '<text data-deshu-hr'));
  const led = at([x + w - 6, fr + 0.1, h - 8]);
  out.push(`<circle class="c-led" data-rele="deshu" cx="${fx(led[0])}" cy="${fx(led[1])}" r="1.6"/>`);
  // rejilla de entrada en el costado
  const lado = [];
  for (let z = 26; z < h - 6; z += 2.2) lado.push(linea([[x + w, y + 4, z], [x + w, y + d - 4, z]]));
  out.push(L(lado.join(""), { tone: "lo" }));
  // cable a la boca de cables
  out.push(L(linea([[x + w, y + 3, 8], [ANCHO - 1, y + 3, 8], [ANCHO - 1, 4, 8], [ANCHO - 12, 0.5, 10]]), { tone: "mid" }));
  return out.join("");
}

// ── Ventilador de clip en el poste ──────────────────────
// Mira hacia el centro de la carpa. Las aspas se precalculan en 12 cuadros de 10° (tres aspas, simetría de 120°).
const VF = (() => {
  const f = G.unit3([-0.1, 1, -0.2]);          // hacia dónde sopla
  const u = G.unit3(G.cross3([0, 0, 1], f));
  const v = G.cross3(f, u);
  return { f, u, v };
})();
const enPlano = (c, r, a, dz = 0) => [c[0] + VF.u[0] * Math.cos(a) * r + VF.v[0] * Math.sin(a) * r + VF.f[0] * dz, c[1] + VF.u[1] * Math.cos(a) * r + VF.v[1] * Math.sin(a) * r + VF.f[1] * dz, c[2] + VF.u[2] * Math.cos(a) * r + VF.v[2] * Math.sin(a) * r + VF.f[2] * dz];
function aspas(giro) {
  let d = "";
  for (let b = 0; b < 3; b++) {
    const a0 = giro + (b * Math.PI * 2) / 3, pts = [];
    for (let i = 0; i <= 8; i++) pts.push(enPlano(VENTI.c, 1.6 + (VENTI.r - 2.6) * (i / 8), a0 + 0.55 * Math.sin((i / 8) * Math.PI) - 0.1, 0.4));
    for (let i = 8; i >= 0; i--) pts.push(enPlano(VENTI.c, 1.6 + (VENTI.r - 2.6) * (i / 8), a0 - 0.3 + 0.2 * (i / 8), 0.4));
    d += poly(pts);
  }
  return d;
}
const CUADROS_ASPAS = Array.from({ length: 12 }, (_, i) => aspas((i / 12) * ((Math.PI * 2) / 3)));
function ventilador() {
  const c = VENTI.c, r = VENTI.r, out = [];
  // abrazadera en el poste y brazo
  out.push(S(k.cylinder(VENTI.poste[0], VENTI.poste[1], 2.4, VENTI.z - 4, 8, P, 20), { tone: "mid", className: "c-plastico" }));
  out.push(L(linea([[VENTI.poste[0] - 1, VENTI.poste[1] + 1, VENTI.z], [c[0] + VF.f[0] * -4, c[1] + VF.f[1] * -4, c[2] + VF.f[2] * -4]]), { tone: "hi" }));
  // motor atrás
  const m = [c[0] - VF.f[0] * 3.5, c[1] - VF.f[1] * 3.5, c[2] - VF.f[2] * 3.5];
  out.push(`<path class="c-motor" d="${poly(Array.from({ length: 24 }, (_, i) => enPlano(m, 3.4, (i / 24) * Math.PI * 2)))}"/>`);
  // reja trasera, aspas, reja delantera con rayos
  out.push(`<path class="c-reja-fondo" d="${poly(Array.from({ length: 40 }, (_, i) => enPlano(c, r, (i / 40) * Math.PI * 2, -0.8)))}"/>`);
  out.push(`<path class="c-aspas" data-aspas d="${CUADROS_ASPAS[0]}"/>`);
  const reja = [];
  for (const rr of [r, r * 0.68, r * 0.36]) reja.push(linea([...Array.from({ length: 40 }, (_, i) => enPlano(c, rr, (i / 40) * Math.PI * 2, 1.2)), enPlano(c, rr, 0, 1.2)]));
  for (let i = 0; i < 16; i++) { const a = (i / 16) * Math.PI * 2; reja.push(linea([enPlano(c, 1.4, a, 1.6), enPlano(c, r, a, 1.2)])); }
  out.push(L(reja.join(""), { tone: "hi", className: "c-reja" }));
  out.push(`<path class="c-cubo" d="${poly(Array.from({ length: 16 }, (_, i) => enPlano(c, 1.5, (i / 16) * Math.PI * 2, 1.7)))}"/>`);
  return out.join("");
}

// ── Plantas ──────────────────────────────────────────────
// Cada planta: tallo, nudos cada ~8 cm con un par de hojas opuestas que giran 90° por nudo, cada hoja de 5 a 7 folíolos.
function planta(px, py, alta, items) {
  const base = H_MACETA, tope = base + alta;
  const nudos = [];
  for (let z = base + 7, n = 0; z < tope; z += 5.6 + azar() * 1.4, n++) nudos.push([z, n]);
  // tallo en tramos para que se ordene con las hojas
  const lean = [(azar() - 0.5) * 4, (azar() - 0.5) * 4];
  const tallo = (z) => { const t = (z - base) / alta; return [px + lean[0] * t, py + lean[1] * t, z]; };
  for (let z = base; z < tope; z += 6) {
    const a = tallo(z), b = tallo(Math.min(tope, z + 6.5));
    items.push({ p: prof(a), svg: `<path class="p-tallo" d="${linea([a, b])}"/>` });
  }
  for (const [z, n] of nudos) {
    const arriba = (z - base) / alta;
    for (const lado of [0, 1]) {
      const th = n * Math.PI / 2 + lado * Math.PI + (azar() - 0.5) * 0.6 + px * 0.05;
      const largo = 12 * (1 - arriba * 0.6) + azar() * 3;
      const o = tallo(z);
      const fin = [o[0] + Math.cos(th) * largo, o[1] + Math.sin(th) * largo, z + 1.5 - largo * 0.12];
      items.push({ p: prof([(o[0] + fin[0]) / 2, (o[1] + fin[1]) / 2, z]) - 0.3, svg: `<path class="p-peciolo" d="${linea([o, fin])}"/>` });
      const n5 = arriba > 0.7 ? 5 : 7;
      const L0 = 13 * (1 - arriba * 0.45) + azar() * 2.5;
      for (let j = 0; j < n5; j++) {
        const off = (j / (n5 - 1) - 0.5) * 2;           // -1 … 1
        const ang = th + off * 1.45;
        const l = L0 * (1 - Math.abs(off) * 0.55);
        const w = l * 0.17;
        const dir = [Math.cos(ang), Math.sin(ang)], per = [-dir[1], dir[0]];
        const caida = 0.22 + Math.abs(off) * 0.12;
        const pto = (t, s) => [fin[0] + dir[0] * l * t + per[0] * s, fin[1] + dir[1] * l * t + per[1] * s, fin[2] - l * caida * t * t + 0.6 * Math.sin(t * Math.PI)];
        const lado1 = [], lado2 = [];
        for (let i = 0; i <= 8; i++) {
          const t = i / 8, ancho = w * Math.sin(Math.PI * Math.pow(t, 0.75)) * (1 - t * 0.15);
          // dientes: el borde va y viene apenas
          const diente = i > 0 && i < 8 ? (i % 2 ? 1 : 0.82) : 1;
          lado1.push(pto(t, ancho * diente)); lado2.unshift(pto(t, -ancho * diente));
        }
        const tono = Math.min(2, Math.floor(azar() * 2 + (dir[0] + dir[1] > 0 ? 1 : 0)));
        const svg = `<path class="p-hoja p-h${tono}${arriba < 0.25 ? " p-baja" : ""}" d="${poly([...lado1, ...lado2])}"/>` +
          `<path class="p-nervio" d="${linea([pto(0.04, 0), pto(0.86, 0)])}"/>`;
        items.push({ p: prof(pto(0.5, 0)), svg });
      }
    }
  }
  // cogollo apical
  const t = tallo(tope);
  items.push({ p: prof(t) + 0.5, svg: `<path class="p-hoja p-h2" d="${poly(Array.from({ length: 10 }, (_, i) => { const a = (i / 10) * Math.PI * 2; const rr = i % 2 ? 1.6 : 3; return [t[0] + Math.cos(a) * rr, t[1] + Math.sin(a) * rr, t[2] + (i % 2 ? 0.5 : -0.6)]; }))}"/>` });
}

function maceta(x, y) {
  const out = [];
  out.push(`<path class="c-sombra" d="${poly(Array.from({ length: 24 }, (_, i) => { const a = (i / 24) * Math.PI * 2; return [x + 2 + Math.cos(a) * (R_MACETA + 2), y + 2 + Math.sin(a) * (R_MACETA + 2), 0.1]; }))}"/>`);
  out.push(S(k.cylinder(x, y, R_MACETA, 0, H_MACETA, P, 44, 0.8), { tone: "mid", className: "c-maceta" }));
  // costura del borde y las dos asas de tela
  out.push(L(k.sideArc(x, y, R_MACETA, H_MACETA - 3, P, 40), { tone: "lo" }));
  for (const a of [Math.PI * 0.25, Math.PI * 1.25]) {
    const p0 = [x + Math.cos(a - 0.22) * R_MACETA, y + Math.sin(a - 0.22) * R_MACETA], p1 = [x + Math.cos(a + 0.22) * R_MACETA, y + Math.sin(a + 0.22) * R_MACETA];
    if ((p0[0] - x) + (p0[1] - y) > -4) out.push(L(linea([[p0[0], p0[1], H_MACETA - 3], [p0[0], p0[1], H_MACETA - 9], [p1[0], p1[1], H_MACETA - 9], [p1[0], p1[1], H_MACETA - 3]]), { tone: "lo" }));
  }
  // tierra
  out.push(`<path class="c-tierra" d="${poly(Array.from({ length: 36 }, (_, i) => { const a = (i / 36) * Math.PI * 2; return [x + Math.cos(a) * (R_MACETA - 1.4), y + Math.sin(a) * (R_MACETA - 1.4), H_MACETA - 1.4]; }))}"/>`);
  const grumos = [];
  for (let i = 0; i < 14; i++) { const a = azar() * Math.PI * 2, rr = azar() * (R_MACETA - 4); grumos.push([x + Math.cos(a) * rr, y + Math.sin(a) * rr, H_MACETA - 1.3]); }
  out.push(D(grumos, { size: 0.35, tone: "lo" }));
  return out.join("");
}

// ── Nodo Clima: tubo de PVC aspirado, colgado de la lámpara ──
function clima() {
  const { x, y, z0, z1, r } = CLIMA, out = [];
  out.push(L(linea([[x, y, z1 + 3], [x, y, LAMPARA.z]]), { tone: "mid", className: "c-cordon" }));
  out.push(S(k.cylinder(x, y, r, z0, z1 - z0, P, 24, 0.3), { tone: "hi", className: "c-pvc", lit: true }));
  out.push(L(k.sideArc(x, y, r, z0 + 2, P, 20), { tone: "lo" }));
  // cooler arriba y la cajita con el ESP32 al costado
  out.push(S(k.slabOf({ x: x - 3, y: y - 3, w: 6, d: 6, r: 0.6 }, z1, 2.4, P, 3, 0.3), { tone: "hi", className: "c-cooler" }));
  out.push(L(k.ring(x, y, 2.2, z1 + 2.4, P, 20), { tone: "lo" }));
  out.push(S(k.slabOf({ x: x + r, y: y - 3, w: 3.4, d: 6, r: 0.6 }, z1 - 9, 9, P, 3, 0.3), { tone: "hi", className: "c-pvc" }));
  const led = at([x + r + 3.5, y + 1.5, z1 - 3]);
  out.push(`<circle class="c-led c-led-clima" cx="${fx(led[0])}" cy="${fx(led[1])}" r="1.2"/>`);
  // tomas de aire abajo
  out.push(D([[x + 1.7, y + 1.7, z0 + 0.8], [x + 2.4, y, z0 + 0.8], [x, y + 2.4, z0 + 0.8]], { size: 0.4, tone: "lo" }));
  return out.join("");
}

// ── Lámpara LED de barras ───────────────────────────────
function lampara() {
  const { x, y, w, d, z, h } = LAMPARA, out = [];
  // cuatro colgadores con su trinquete
  for (const [cx, cy] of [[x + 3, y], [x + w - 3, y], [x + 3, y + d], [x + w - 3, y + d]]) {
    out.push(L(linea([[cx, cy, z + h + 1], [cx, cy, ALTO - 2]]), { tone: "mid", className: "c-cuerda" }));
    out.push(S(k.slabOf({ x: cx - 1.3, y: cy - 1, w: 2.6, d: 2, r: 0.4 }, 186, 4.5, P, 2, 0.2), { tone: "mid", className: "c-metal" }));
  }
  // dos travesaños, seis barras y el driver arriba
  for (const yy of [y, y + d - 3]) out.push(S(k.slabOf({ x, y: yy, w, d: 3, r: 0.5 }, z, h, P, 2, 0.3), { tone: "mid", className: "c-lampara" }));
  for (const by of BARRAS_Y) {
    out.push(S(k.slabOf({ x: x + 2, y: by - 2, w: w - 4, d: 4, r: 0.6 }, z - 0.6, 2.4, P, 2, 0.3), { tone: "mid", className: "c-barra" }));
    out.push(L(k.lineOnTop([x + 4, by], [x + w - 4, by], z + 1.8, P), { tone: "faint" }));
  }
  out.push(S(k.slabOf({ x: x + w / 2 - 14, y: y + d / 2 - 8, w: 28, d: 16, r: 1 }, z + h, 5, P, 3, 0.4), { tone: "mid", className: "c-driver" }));
  const ale = k.topTicks(x + w / 2 - 11, x + w / 2 + 11, 2, 100, y + d / 2 - 6, z + h + 5, [12, 12], P);
  out.push(L((ale.minor || "") + (ale.major || ""), { tone: "lo" }));
  out.push(D([[x + w / 2 - 12, y + d / 2 - 7, z + h + 5], [x + w / 2 + 12, y + d / 2 - 7, z + h + 5], [x + w / 2 - 12, y + d / 2 + 7, z + h + 5], [x + w / 2 + 12, y + d / 2 + 7, z + h + 5]], { size: 0.45, tone: "mid" }));
  // perilla del dimmer y el cable de alimentación por la barra del fondo
  out.push(S(k.cylinder(x + w / 2 + 14, y + d / 2 + 4, 1.4, z + h + 1, 2.5, P, 16), { tone: "hi", className: "c-metal" }));
  out.push(L(linea([[x + w / 2 - 14, y + d / 2, z + h + 2.5], [x + 6, y + d / 2, z + h + 2.5], [x + 6, y, ALTO - 1]]), { tone: "mid" }));
  return out.join("");
}

// El cono de luz: un volumen de la lámpara al canopeo, que aparece y se va con el día.
function cono() {
  const { x, y, w, d, z } = LAMPARA;
  const piso = 4;
  return `<g class="c-cono">` +
    `<path d="${poly([[x, y, z], [x + w, y, z], [ANCHO, -0, piso], [0, 0, piso]])}" fill="url(#luz-a)"/>` +
    `<path d="${poly([[x, y, z], [x, y + d, z], [0, FONDO, piso], [0, 0, piso]])}" fill="url(#luz-b)"/>` +
    `<path d="${poly([[0, 0, 0.3], [ANCHO, 0, 0.3], [ANCHO, FONDO, 0.3], [0, FONDO, 0.3]])}" fill="url(#luz-piso)"/></g>`;
}

// ── Armado en orden de pintura ───────────────────────────
const plantas = [];
const alturas = [70, 64, 74, 66];
MACETAS.forEach(([x, y], i) => plantas.push({ p: prof([x, y, 0]) - 40, svg: maceta(x, y) }));
const hojas = [];
MACETAS.forEach(([x, y], i) => planta(x, y, alturas[i], hojas));
hojas.push({ p: prof([CLIMA.x, CLIMA.y, (CLIMA.z0 + CLIMA.z1) / 2]), svg: clima() });
// las macetas van antes que cualquier hoja; las hojas y el Clima se ordenan entre sí
const canopeo = [...plantas.sort((a, b) => a.p - b.p), ...hojas.sort((a, b) => a.p - b.p)].map((i) => i.svg).join("");

const defs = `<defs>
  <linearGradient id="luz-a" gradientUnits="userSpaceOnUse" x1="0" y1="${fx(at([60, 0, 170])[1])}" x2="0" y2="${fx(at([60, 0, 0])[1])}"><stop offset="0" stop-color="#FFE2A6" stop-opacity=".55"/><stop offset="1" stop-color="#FFB547" stop-opacity=".08"/></linearGradient>
  <linearGradient id="luz-b" gradientUnits="userSpaceOnUse" x1="0" y1="${fx(at([0, 60, 170])[1])}" x2="0" y2="${fx(at([0, 60, 0])[1])}"><stop offset="0" stop-color="#FFE2A6" stop-opacity=".42"/><stop offset="1" stop-color="#FFB547" stop-opacity=".06"/></linearGradient>
  <radialGradient id="derrame" gradientUnits="userSpaceOnUse" cx="${fx(at([ANCHO, FONDO, 0])[0])}" cy="${fx(at([ANCHO, FONDO, 0])[1])}" r="${fx(k.screenRise(110, P))}"><stop offset="0" stop-color="#FFC56B" stop-opacity=".22"/><stop offset="1" stop-color="#FFB547" stop-opacity="0"/></radialGradient>
  <radialGradient id="luz-piso" gradientUnits="userSpaceOnUse" cx="${fx(at([60, 64, 0])[0])}" cy="${fx(at([60, 64, 0])[1])}" r="${fx(k.screenRise(120, P))}"><stop offset="0" stop-color="#FFD48A" stop-opacity=".5"/><stop offset="1" stop-color="#FFB547" stop-opacity="0"/></radialGradient>
</defs>`;

const cuerpo = [
  defs,
  cuarto(),
  `<g class="c-derrames">${derrame()}</g>`,
  potencia(),
  carpaFondo(),
  `<g class="adentro">`,
  marcoFondo(),
  cono(),
  extraccion(),
  deshumidificador(),
  ventilador(),
  canopeo,
  lampara(),
  manguera(),
  `</g>`,
  garrafa(),
  marcoFrente(),
];
const svg0 = k.figureSvg({ width: 760, height: 700, label: "Una carpa de cultivo en corte dentro de una sala oscura", body: cuerpo });
// una décima de unidad alcanza: el SVG pesa la mitad
const svg = svg0.replace(/-?\d+\.\d{2,}/g, (m) => String(+(+m).toFixed(1)));

// Puntos de anclaje de las lecturas, en coordenadas del viewBox
const ancla = (p) => at(p).map((v) => +(v).toFixed(1));
const ANCLAS = { clima: ancla([CLIMA.x, CLIMA.y, CLIMA.z1]), deshu: ancla([DESHU.x + 10, DESHU.y + DESHU.d, DESHU.h]), co2: ancla([118, 22, 150]), potencia: ancla([POTENCIA.x + 17, POTENCIA.y + POTENCIA.d, POTENCIA.z + POTENCIA.h]) };

const CSS = `
${k.ISO_CSS}
.cuarto-fig{
  --anatomy-paper:#1C1F22;--anatomy-face:#24282C;--anatomy-top:#2C3237;
  --anatomy-shade-0:#15181B;--anatomy-shade-1:#1A1E21;--anatomy-shade-2:#202529;--anatomy-shade-3:#272C30;
  --anatomy-lit-top:#EEF0F2;--anatomy-lit-shade:#C2C9CE;
  --anatomy-hi:#D4D9DD;--anatomy-mid:#6E7D89;--anatomy-lo:#485159;--anatomy-faint:#32393F;--anatomy-lit:#FFFFFF;
  --anatomy-halo:#08090A;--anatomy-dot:#D4D9DD;
  --t-pared-a:#282E33;--t-pared-b:#23282C;--t-piso:#1D2124;--t-luz:0;
}
.cuarto-fig svg{overflow:visible}
.cuarto-fig .iso-shade,.cuarto-fig .iso-top,.cuarto-fig .iso-fill,.cuarto-fig .iso-line,.cuarto-fig path,.cuarto-fig circle{transition:fill 1.6s ease,stroke 1.6s ease,opacity 1.6s ease}
.c-pared-a{fill:#141719}.c-pared-b{fill:#121517}.c-piso{fill:#171A1C}
.c-tabla{stroke:#24282C}
.c-derrame{opacity:0}
[data-luz="1"] .c-derrame{opacity:1}
.c-sombra{fill:#070808;opacity:.55;filter:blur(3px)}
.t-pared-a{fill:var(--t-pared-a)}.t-pared-b{fill:var(--t-pared-b)}.t-piso{fill:var(--t-piso)}
[data-luz="1"] .cuarto-fig,.cuarto-fig[data-luz="1"]{--t-pared-a:#8C8F94;--t-pared-b:#6E737C;--t-piso:#4E5159}
.t-costura{stroke:#3D464D}[data-luz="1"] .t-costura{stroke:#5B6270}
.t-arruga{stroke:#2C3236}[data-luz="1"] .t-arruga{stroke:#9A9DA3;opacity:.55}
.t-malla{fill:#141719}.t-boca{fill:#0D0F10}
.t-corte{fill:#0F1113}
.c-cono{opacity:0;transition:opacity 1.6s ease;mix-blend-mode:screen}
[data-luz="1"] .c-cono{opacity:1}
.adentro{--anatomy-top:var(--in-top,#2C3237)}
[data-luz="1"] .adentro{--anatomy-paper:#3A3E47;--anatomy-face:#4A4F5A;--anatomy-top:#8B8F98;--anatomy-shade-0:#2B2E35;--anatomy-shade-1:#363A42;--anatomy-shade-2:#43474F;--anatomy-shade-3:#555963;--anatomy-mid:#9AA0AB;--anatomy-lo:#5C6270;--anatomy-faint:#6E737D;--anatomy-hi:#E7E9EB}
.c-maceta{--anatomy-paper:#171A1D;--anatomy-top:#202428;--anatomy-shade-0:#101315;--anatomy-shade-1:#14171A;--anatomy-shade-2:#191C1F;--anatomy-shade-3:#1E2226}
[data-luz="1"] .c-maceta{--anatomy-paper:#25282E;--anatomy-top:#33373F;--anatomy-shade-0:#1A1C21;--anatomy-shade-1:#202328;--anatomy-shade-2:#272A30;--anatomy-shade-3:#2F3239}
.c-tierra{fill:#1A140F}[data-luz="1"] .c-tierra{fill:#3B2C20}
.p-tallo{stroke:#2F5C3C;stroke-width:1.6;stroke-linecap:round;fill:none}
.p-peciolo{stroke:#2F5C3C;stroke-width:.8;fill:none}
.p-hoja{stroke:#0C2318;stroke-width:.45;stroke-linejoin:round}
.p-h0{fill:#163A2A}.p-h1{fill:#1B4532}.p-h2{fill:#21523A}
[data-luz="1"] .p-tallo,[data-luz="1"] .p-peciolo{stroke:#5E9B4E}
[data-luz="1"] .p-h0{fill:#3F8A45}[data-luz="1"] .p-h1{fill:#56A24F}[data-luz="1"] .p-h2{fill:#76BC5A}
[data-luz="1"] .p-hoja{stroke:#1D4A26}
.p-baja{filter:brightness(.82)}
.p-nervio{stroke:#2C6544;stroke-width:.4;fill:none}[data-luz="1"] .p-nervio{stroke:#A6D98A}
.c-barra{--anatomy-top:#363E44}
[data-luz="1"] .c-barra{--anatomy-top:#FFE7B0;--anatomy-shade-2:#FFC766;--anatomy-shade-3:#FFD68A}
.c-led{fill:#333A3F;transition:fill .3s,filter .3s}
[data-rele-luz="1"] [data-rele="luz"],[data-rele-ext="1"] [data-rele="ext"],[data-rele-deshu="1"] [data-rele="deshu"],[data-rele-co2="1"] [data-rele="co2"]{fill:#86C29E;filter:drop-shadow(0 0 3px #86C29E)}
[data-rele-luz="1"] [data-rele="luz"]{fill:#FFB547;filter:drop-shadow(0 0 3px #FFB547)}
.c-led-clima{fill:#86C29E}
.c-pantalla{fill:#101213}
[data-deshu-hr]{fill:#86C29E!important;font-family:"Atkinson Mono",ui-monospace,monospace;font-weight:600}
.c-flujo{fill:none;stroke:#86C29E;stroke-width:1.1;stroke-dasharray:2 7;opacity:0;animation:iso-flow 1.4s linear infinite}
[data-rele-co2="1"] .c-flujo:not(.c-flujo-ext){opacity:.9}
.c-flujo-ext{stroke:#D4D9DD;stroke-width:1.4}
[data-rele-ext="1"] .c-flujo-ext{opacity:.5}
.c-aspas{fill:#7E8C98;stroke:#32393F;stroke-width:.4}[data-luz="1"] .c-aspas{fill:#C3C8D0}
.c-motor{fill:#1E2226}.c-reja-fondo{fill:#171A1D;opacity:.6}[data-luz="1"] .c-reja-fondo{fill:#3B3F47}
.c-cubo{fill:#D4D9DD}
.c-manometro{fill:#ECEEEF;stroke:#6E7D89;stroke-width:.6}
.c-garrafa{--anatomy-paper:#1C2A26;--anatomy-top:#2C4A40;--anatomy-shade-0:#13201C;--anatomy-shade-1:#182722;--anatomy-shade-2:#1D2F29;--anatomy-shade-3:#243A33}
.c-caja{--anatomy-top:#3A4248;--anatomy-shade-2:#2B3135;--anatomy-shade-3:#333A40}
.c-pvc{--anatomy-lit-top:#F4F6F7;--anatomy-lit-shade:#C9CFD4}
@media (prefers-reduced-motion:reduce){.c-flujo{animation:none}}
`;

const JS = `
// ── La sala del hero: el día comprimido (24 h en 48 s, luz de 6 a 24 h) mueve las lecturas y los equipos ──
(() => {
const ASPAS = ${JSON.stringify(CUADROS_ASPAS)};
const fig = document.querySelector('.cuarto-fig');
const aspas = fig.querySelector('[data-aspas]');
const hrDeshu = fig.querySelector('[data-deshu-hr]');
const $ = (s) => document.querySelector(s);
const lect = Object.fromEntries([...document.querySelectorAll('[data-l]')].map((e) => [e.dataset.l, e]));
const equipos = Object.fromEntries([...document.querySelectorAll('[data-e]')].map((e) => [e.dataset.e, e]));
const svp = (t) => 0.6108 * Math.exp(17.27 * t / (t + 237.3));
const fmt = (v, d) => v.toLocaleString(document.documentElement.lang === 'en' ? 'en-US' : 'es-AR', { useGrouping: false, minimumFractionDigits: d, maximumFractionDigits: d });
let T = 24.8, HR = 60, CO2 = 1100, deshu = false, pulso = 0, giro = 0, visible = true, cuadro = 0;
const quieto = matchMedia('(prefers-reduced-motion: reduce)').matches;
const q = new URLSearchParams(location.search);
let hora = q.has('hora') ? +q.get('hora') : 13.6, ultimo = performance.now();
if (q.has('quieto')) hora = +q.get('hora');
const marca = (k, v) => { const s = v ? '1' : '0'; if (fig.dataset[k] !== s) fig.dataset[k] = s; };
new IntersectionObserver((e) => { visible = e[e.length - 1].isIntersecting; if (visible && !cuadro) { ultimo = performance.now(); cuadro = requestAnimationFrame(paso); } }).observe(fig);
function paso(ahora) {
  cuadro = 0;
  const dt = Math.max(0, Math.min(0.1, (ahora - ultimo) / 1000)); ultimo = ahora;
  if (!quieto && !q.has('quieto')) hora = (hora + dt * 0.5) % 24;
  const luz = hora >= 6;
  T += ((luz ? 25.8 : 21.4) - T) * dt * 0.35;
  HR += ((luz ? 59 : 66) + (deshu ? -7 : 0) - HR) * dt * 0.25;
  if (HR > 62.5) deshu = true; if (HR < 58.5) deshu = false;
  if (luz && CO2 < 1150 && pulso <= 0) pulso = 1.4;
  if (pulso > 0) { pulso -= dt; CO2 += dt * 110; } else CO2 += ((luz ? 1000 : 760) - CO2) * dt * 0.15;
  const ext = !luz || T > 26.4;
  const vpd = svp(T - (luz ? 1.2 : 0.3)) - svp(T) * HR / 100;
  lect.t.firstChild.nodeValue = fmt(T, 1); lect.hr.firstChild.nodeValue = fmt(HR, 0);
  lect.vpd.firstChild.nodeValue = fmt(vpd, 2); lect.co2.firstChild.nodeValue = fmt(CO2, 0);
  hrDeshu.textContent = fmt(HR, 0);
  equipos.luz.classList.toggle('on', luz); equipos.ext.classList.toggle('on', ext);
  equipos.deshu.classList.toggle('on', deshu); equipos.co2.classList.toggle('on', pulso > 0);
  marca('luz', luz); marca('releLuz', luz); marca('releExt', ext); marca('releDeshu', deshu); marca('releCo2', pulso > 0);
  if (!quieto) { giro = (giro + dt * 26) % ASPAS.length; aspas.setAttribute('d', ASPAS[Math.floor(giro)]); }
  const h = Math.floor(hora), m = Math.floor((hora % 1) * 60);
  $('#hora').textContent = String(h).padStart(2, '0') + ':' + String(m).padStart(2, '0');
  $('#ahora').style.left = (hora / 24 * 100) + '%';
  if (!quieto && visible) cuadro = requestAnimationFrame(paso);
}
cuadro = requestAnimationFrame(paso);
})();
`;

export const figura = `<div class="iso cuarto-fig" data-luz="1">${svg}</div>`;
export const css = CSS;
export const js = JS;
export const anclas = ANCLAS;
