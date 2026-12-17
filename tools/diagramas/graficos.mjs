// Primitivas del gráfico sobrio de valor contra tiempo, estilo C: las mismas en 11-hr-y-temperatura, 12-falla-sensor,
// banda-humedad, ciclo-riego, histeresis-alarma-co2 y tope-de-marcha. No es una figura.
import { C, t, r1, texto } from './estilo.mjs';

let nId = 0;
// Ejes en L: vertical de (x, y0) a (x, y1) y horizontal hasta x1, con flecha. Con y0 = y1, sólo el eje del tiempo.
export const ejes = (x, y0, y1, x1) => `<path d="M${x} ${y0}V${y1}H${x1}" fill="none" stroke="${C.line}" stroke-width="1.3"/>` +
  `<path d="M${x1 - 7} ${y1 - 4}L${x1} ${y1}L${x1 - 7} ${y1 + 4}" fill="none" stroke="${C.line}" stroke-width="1.3" stroke-linecap="round" stroke-linejoin="round"/>`;
export const tiempo = (x, y) => texto(x, y + 20, t('Tiempo', 'Time'), { color: C.muted, ancla: 'end' });
export const umbral = (x0, x1, y, col = C.muted) => `<path d="M${x0} ${y}H${x1}" stroke="${col}" stroke-width="1.4" stroke-dasharray="6 4"/>`;
export const guia = (x, y0, y1) => `<path d="M${x} ${y0}V${y1}" stroke="${C.claro}" stroke-width="1.2"/>`;
export const hito = (x, y) => `<circle cx="${x}" cy="${y}" r="4.2" fill="${C.surf}" stroke="${C.azul}" stroke-width="2.2"/>`;
export const marca = (x, y, s) => texto(x, y + 4.5, s, { color: C.muted, ancla: 'end' });
// Curva suave que pasa por todos los puntos [[x, y], …].
export function serie(p, col = C.azul) {
  let d = `M${p[0][0]} ${p[0][1]}`;
  for (let i = 0; i < p.length - 1; i++) {
    const a = p[i - 1] ?? p[i], b = p[i], c = p[i + 1], e = p[i + 2] ?? c;
    d += ` C${r1(b[0] + (c[0] - a[0]) / 6)} ${r1(b[1] + (c[1] - a[1]) / 6)} ${r1(c[0] - (e[0] - b[0]) / 6)} ${r1(c[1] - (e[1] - b[1]) / 6)} ${c[0]} ${c[1]}`;
  }
  return `<path d="${d}" fill="none" stroke="${col}" stroke-width="2.6" stroke-linecap="round" stroke-linejoin="round"/>`;
}
const TONO_FRANJA = { on: [C.acc, C.surf], off: [C.surf2, C.muted], alarma: [C.danger, C.surf], ok: [C.accSoft, C.acc], falla: [C.dangerSoft, C.danger] };
// Franja de una salida: tramos [[x0, x1, tono, texto]] seguidos, con las puntas redondeadas.
export function franja(y, tramos, h = 28) {
  const x0 = tramos[0][0], x1 = tramos.at(-1)[1], id = `fr${++nId}`;
  let s = `<clipPath id="${id}"><rect x="${x0}" y="${y}" width="${x1 - x0}" height="${h}" rx="7"/></clipPath><g clip-path="url(#${id})">`;
  for (const [a, b, tono] of tramos) s += `<rect x="${a}" y="${y}" width="${b - a}" height="${h}" fill="${TONO_FRANJA[tono][0]}"/>`;
  for (const [a] of tramos.slice(1)) s += `<path d="M${a} ${y}v${h}" stroke="${C.surf}" stroke-width="2"/>`;
  s += '</g>';
  for (const [a, b, tono, txt] of tramos) if (txt) s += texto((a + b) / 2, y + h / 2 + 4.5, txt, { peso: 600, color: TONO_FRANJA[tono][1], ancla: 'middle' });
  return s;
}
// Cota: raya con topes de x0 a x1 a la altura y; el texto arriba (o abajo), centrado (o desde x0).
export function cota(x0, x1, y, txt, { abajo = false, desde = false } = {}) {
  return `<path d="M${x0} ${y - 5}v10M${x1} ${y - 5}v10M${x0} ${y}H${x1}" stroke="${C.muted}" stroke-width="1.3"/>` +
    texto(desde ? x0 : (x0 + x1) / 2, abajo ? y + 20 : y - 9, txt, { ancla: desde ? 'start' : 'middle' });
}
// Corte de la escala del tiempo en x: banda blanca inclinada de y0 hasta el eje (ya), con sus dos rayitas en el eje.
export const corte = (x, y0, ya) => `<path d="M${x - 5} ${y0}L${x + 1} ${y0}L${x + 5} ${ya + 7}L${x - 1} ${ya + 7}Z" fill="${C.surf}"/>` +
  `<path d="M${x - 6} ${ya + 6}L${x - 2} ${ya - 6}M${x + 2} ${ya + 6}L${x + 6} ${ya - 6}" stroke="${C.line}" stroke-width="1.3" stroke-linecap="round"/>`;
