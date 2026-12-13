// Alarma de CO₂: el buzzer del Clima y la guardia del master prenden y apagan en valores distintos. Estilo C.
// node tools/diagramas/histeresis-alarma-co2.mjs
import { C, t, r1, guardar, lienzo, pie, pieAlto, texto } from './estilo.mjs';
import { ejes, tiempo, umbral, guia, hito, marca, serie, franja } from './graficos.mjs';

// Un gráfico de la mitad: ox = borde izquierdo; v0-v1 = rango de ppm; on/off = umbrales; p = curva [dx, ppm].
function mitad({ ox, titulo, sub, v0, v1, on, off, p, xOn, xOff, salida, activo, inactivo }) {
  const X0 = ox + 44, XF = ox + 322, YT = 132, YB = 270, xa = X0 + 6, xb = ox + 310, yFr = 304;
  const y = (v) => r1(YB - (v - v0) * (YB - YT) / (v1 - v0));
  let s = texto(ox, 78, titulo, { tam: 15, peso: 700 }) + texto(ox, 98, sub, { color: C.muted });
  s += `<rect x="${X0}" y="${y(on)}" width="${XF - X0}" height="${y(off) - y(on)}" fill="${C.bg}"/>`;
  s += umbral(X0, XF, y(on)) + umbral(X0, XF, y(off));
  s += ejes(X0, YT - 8, YB, XF + 4) + tiempo(XF + 4, YB);
  s += texto(X0 - 8, YT - 14, 'ppm', { color: C.muted, ancla: 'end' });
  s += marca(X0 - 8, y(on), String(on)) + marca(X0 - 8, y(off), String(off));
  s += guia(xa + xOn, y(on), yFr) + guia(xa + xOff, y(off), yFr);
  s += serie(p.map(([dx, v]) => [xa + dx, y(v)]));
  s += hito(xa + xOn, y(on)) + hito(xa + xOff, y(off));
  s += texto(xa, yFr - 8, salida, { peso: 600 });
  s += franja(yFr, [[xa, xa + xOn, 'off', inactivo], [xa + xOn, xa + xOff, 'alarma', activo], [xa + xOff, xb, 'off', inactivo]]);
  return s;
}

guardar('histeresis-alarma-co2', 'guias/img/histeresis-alarma-co2', () => {
  const W = 720, H = 338 + pieAlto();
  let s = '';
  s += mitad({
    ox: 24, titulo: t('Buzzer del Clima', 'Climate sensor buzzer'),
    sub: t('Suena con ≥ 5000 ppm, calla bajo 4000', 'Sounds at ≥ 5000 ppm, stops below 4000'),
    v0: 3000, v1: 5900, on: 5000, off: 4000, xOn: 84, xOff: 176,
    p: [[0, 3300], [44, 4000], [84, 5000], [112, 5550], [140, 5150], [176, 4000], [212, 3550], [260, 3420]],
    salida: 'Buzzer', activo: t('Suena', 'Sounding'), inactivo: t('Callado', 'Silent'),
  });
  s += mitad({
    ox: 374, titulo: t('Guardia del master', 'Master guard'),
    sub: t('Corta el gas al pasar 2000, suelta bajo 1900', 'Cuts the gas above 2000, releases below 1900'),
    v0: 1750, v1: 2150, on: 2000, off: 1900, xOn: 84, xOff: 176,
    p: [[0, 1800], [44, 1900], [84, 2000], [112, 2085], [140, 2010], [176, 1900], [212, 1835], [260, 1815]],
    salida: t('Gas de CO₂', 'CO₂ gas'), activo: t('Bloqueado', 'Blocked'), inactivo: t('Libre', 'Allowed'),
  });
  s += pie({ ancho: W, alto: H, fuentes: t('Clima · README (CO₂ y buzzer); guía · Avisos (guardia del CO₂).',
    'Climate sensor · README (CO₂ and buzzer); guide · Warnings (CO₂ guard).') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Alarma de CO₂: prende y apaga en valores distintos', 'CO₂ alarm: on and off at different values'),
    alt: t('El buzzer del Clima suena con 5000 ppm o más y calla bajo 4000; el master corta el gas al pasar 2000 ppm y lo suelta bajo 1900',
      'The Climate sensor buzzer sounds at 5000 ppm or more and stops below 4000; the master cuts the gas above 2000 ppm and releases it below 1900'),
  }, s);
});
