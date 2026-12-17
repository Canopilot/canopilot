// Pictogramas del mapa de equipos, estilo C: íconos de trazo, tarjeta de un equipo y línea de enlace. Los mismos en
// mapa-del-sistema, sin-master, tailscale y 09-red-de-casa. No es una figura.
import { C, r1, texto } from './estilo.mjs';

// Íconos de trazo en una grilla de 24; currentColor para los rellenos.
const ICONO = {
  pc: '<rect x="3" y="4" width="18" height="12" rx="1.6"/><path d="M9 20h6M12 16v4"/>',
  router: '<rect x="3" y="12.5" width="18" height="7.5" rx="2"/><path d="M7 12.5V8M17 12.5V8"/><circle cx="7.5" cy="16.2" r="1" fill="currentColor" stroke="none"/><circle cx="11" cy="16.2" r="1" fill="currentColor" stroke="none"/>',
  celu: '<rect x="7" y="2.5" width="10" height="19" rx="2.4"/><path d="M11 18.5h2"/>',
  avion: '<path d="M21.5 3 2.8 10.4l6.6 2.6zM21.5 3l-4.1 16.2-8-6.2M9.4 13l.4 6.6 3.2-3.9"/>',
  chip: '<rect x="6" y="6" width="12" height="12" rx="1.5"/><path d="M9.5 3v3M14.5 3v3M9.5 18v3M14.5 18v3M3 9.5h3M3 14.5h3M18 9.5h3M18 14.5h3"/>',
  termometro: '<path d="M10 13.6V5a2 2 0 0 1 4 0v8.6a4 4 0 1 1-4 0z"/><path d="M12 9v6.5"/><circle cx="12" cy="17" r="1.7" fill="currentColor" stroke="none"/>',
  rayo: '<path d="M13.5 2.5 5.5 13.5h6l-1 8 8-11h-6z"/>',
  gota: '<path d="M12 3.2s-6.2 7-6.2 11.1a6.2 6.2 0 0 0 12.4 0C18.2 10.2 12 3.2 12 3.2z"/>',
  copo: '<path d="M12 3v18M4.2 7.5l15.6 9M4.2 16.5l15.6-9M9.6 4.6 12 6.8l2.4-2.2M9.6 19.4l2.4-2.2 2.4 2.2"/>',
  camara: '<path d="M3 8.5h4.2l1.8-2.8h6l1.8 2.8H21v10.5H3z"/><circle cx="12" cy="13.6" r="3.4"/>',
  repite: '<path d="M4.5 11a7.5 7.5 0 0 1 13.2-4.6M19.5 13a7.5 7.5 0 0 1-13.2 4.6"/><path d="M18.2 2.8v3.9h-3.9M5.8 21.2v-3.9h3.9"/>',
  foco: '<path d="M9.2 17.5h5.6M10 20.8h4M12 3a6 6 0 0 0-3.6 10.8c.7.5 1 1.3 1 2.1v.6h5.2v-.6c0-.8.3-1.6 1-2.1A6 6 0 0 0 12 3z"/>',
  valvula: '<path d="M3 8v9l9-4.5zM21 8v9l-9-4.5z" fill="currentColor"/><path d="M12 12.5V5M8.5 5h7"/>',
  enchufe: '<path d="M9 2.5v5M15 2.5v5M6 7.5h12v3.5a6 6 0 0 1-12 0zM12 17v4.5"/>',
  casa: '<path d="M3 11.5 12 4l9 7.5M5.5 9.5V20h13V9.5"/>',
  globo: '<circle cx="12" cy="12" r="9"/><path d="M3 12h18M12 3a14 14 0 0 1 0 18M12 3a14 14 0 0 0 0 18"/>',
};
export const icono = (k, cx, cy, esc = 1, col = C.acc) =>
  `<g transform="translate(${r1(cx - 12 * esc)} ${r1(cy - 12 * esc)}) scale(${esc})" color="${col}" fill="none" stroke="${col}" stroke-width="1.8" stroke-linecap="round" stroke-linejoin="round">${ICONO[k]}</g>`;
// Tarjeta de un equipo: gris claro, el ícono en un círculo a la izquierda, nombre y hasta dos líneas.
// vertical: ícono arriba y nombre abajo, centrados. apagada: borde punteado y gris (lo que queda afuera).
export function tarjeta(x, y, w, h, k, nombre, subs = [], { vertical = false, apagada = false } = {}) {
  let s = `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="12" fill="${apagada ? C.surf : C.bg}" stroke="${apagada ? C.borde : C.claro}"${apagada ? ' stroke-dasharray="5 4"' : ''}/>`;
  const col = apagada ? C.gris : C.acc, tinta = apagada ? C.muted : C.ink;
  if (vertical) {
    s += `<circle cx="${x + w / 2}" cy="${y + 27}" r="18" fill="${C.surf}" stroke="${C.claro}"/>` + icono(k, x + w / 2, y + 27, 1, col);
    return s + texto(x + w / 2, y + h - 14, nombre, { tam: 14, peso: 700, color: tinta, ancla: 'middle' });
  }
  const cy = y + h / 2, y0 = cy + 5 - subs.length * 9.5;
  s += `<circle cx="${x + 28}" cy="${cy}" r="18" fill="${C.surf}" stroke="${C.claro}"/>` + icono(k, x + 28, cy, 1, col);
  s += texto(x + 56, y0, nombre, { tam: 14, peso: 700, color: tinta });
  subs.forEach((l, i) => { s += texto(x + 56, y0 + 19 * (i + 1), l, { color: C.muted }); });
  return s;
}
// Línea de enlace: tipo 'red' (azul), 'v5' (rojo) o 'aviso' (gris punteado, con flecha al final).
export function enlace(d, tipo = 'red') {
  const col = { red: C.azul, v5: C.rojo, aviso: C.gris }[tipo];
  return `<path d="${d}" fill="none" stroke="${col}" stroke-width="2.4" stroke-linecap="round" stroke-linejoin="round"${tipo === 'aviso' ? ' stroke-dasharray="6 5"' : ''}/>`;
}
