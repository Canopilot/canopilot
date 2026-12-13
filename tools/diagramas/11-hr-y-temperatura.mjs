// Lección 11: la HR depende de la temperatura. El mismo aire, 1 °C más caliente, marca 3 a 4 puntos menos. Estilo C.
// node tools/diagramas/11-hr-y-temperatura.mjs
import { C, t, r1, guardar, lienzo, pie, pieAlto, texto, nota } from './estilo.mjs';
import { ejes, umbral, guia, hito, marca, serie } from './graficos.mjs';

// Presión de saturación del vapor (Magnus, kPa). El mismo aire guarda su presión de vapor: HR(T) = HR0 · es(T0) / es(T).
const es = (T) => 0.6108 * Math.exp(17.27 * T / (T + 237.3));
const hrMismoAire = (T) => 60 * es(25) / es(T);

guardar('11-hr-y-temperatura', 'aprender/img/11-hr-y-temperatura', () => {
  const W = 720, H = 362 + pieAlto();
  const X0 = 96, XF = 600, YT = 84, YB = 270;
  const x = (T) => r1(X0 + 8 + (T - 22.5) * 76);            // 22,5-28,5 °C
  const y = (v) => r1(YB - (v - 48) * (YB - YT) / 24);      // 48-72 %HR
  const A = [x(25), y(60)], B = [x(26), y(hrMismoAire(26))];
  let s = '';

  s += ejes(X0, YT - 8, YB, XF + 4);
  s += texto(X0 - 8, YT - 14, t('HR', 'RH'), { color: C.muted, ancla: 'end' });
  s += texto(XF + 4, YB + 20, t('Temperatura', 'Temperature'), { color: C.muted, ancla: 'end' });
  s += guia(A[0], A[1], YB) + guia(B[0], B[1], YB) + `<path d="M${X0} ${A[1]}H${A[0]}" stroke="${C.claro}" stroke-width="1.2"/>`;
  s += marca(X0 - 8, A[1], '60 %');
  for (const T of [25, 26]) s += `<path d="M${x(T)} ${YB - 5}v10" stroke="${C.line}" stroke-width="1.3"/>` + texto(x(T), YB + 20, `${T} °C`, { color: C.muted, ancla: 'middle' });

  const pts = [];
  for (let T = 22.5; T <= 28.01; T += 0.5) pts.push([x(T), y(hrMismoAire(T))]);
  s += serie(pts);
  s += texto(x(23.1), y(hrMismoAire(23.1)) - 14, t('El mismo aire', 'The same air'), { peso: 600, color: C.azul });

  // el escalón: +1 °C a la derecha, 3 a 4 puntos abajo
  s += umbral(A[0], B[0], A[1]) + `<path d="M${B[0]} ${A[1]}V${B[1]}" stroke="${C.muted}" stroke-width="1.4" stroke-dasharray="4 3"/>`;
  s += texto((A[0] + B[0]) / 2, A[1] - 10, '+1 °C', { peso: 600, ancla: 'middle' });
  s += texto(B[0] + 12, (A[1] + B[1]) / 2 + 4.5, t('3 a 4 puntos menos de HR', '3 to 4 points less RH'), { peso: 600 });
  s += hito(A[0], A[1]) + hito(B[0], B[1]);

  s += nota({ x: 24, y: 312, w: W - 48, h: 38, lineas: [
    t('Un sensor calentado lee la temperatura de más y la HR de menos: el VPD sale corrido.',
      'A heated sensor reads the temperature too high and the RH too low: the VPD comes out shifted.')] });

  s += pie({ ancho: W, alto: H, fuentes: t('Lección 11 · Sensores. La curva: presión de vapor constante (Magnus).',
    'Lesson 11 · Sensors. The curve: constant vapor pressure (Magnus).') });
  return lienzo({
    ancho: W, alto: H, titulo: t('El mismo aire, 1 °C más caliente, marca menos HR', 'The same air, 1 °C warmer, reads lower RH'),
    alt: t('Cerca de 25 °C y 60 % de HR, el mismo aire 1 °C más caliente marca 3 a 4 puntos menos de HR',
      'Near 25 °C and 60 % RH, the same air 1 °C warmer reads 3 to 4 points less RH'),
  }, s);
});
