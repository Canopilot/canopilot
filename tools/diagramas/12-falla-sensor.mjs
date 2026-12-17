// Práctica de la lección 12: un sensor desconectado, con reloj. Línea de tiempo por carriles. Estilo C.
// node tools/diagramas/12-falla-sensor.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto } from './estilo.mjs';
import { ejes, tiempo, franja, corte } from './graficos.mjs';

guardar('12-falla-sensor', 'aprender/img/12-falla-sensor', () => {
  const W = 720, H = 306 + pieAlto();
  const X0 = 110, XF = 690, YA = 270;                     // carriles y eje del tiempo
  const e = [190, 270, 380, 490, 600];                    // 0, ~15 s, 180 s, 10 min, 12 min (sin escala)
  const fila = (i) => 100 + 40 * i;
  let s = '';

  for (const x of e) s += `<path d="M${x} 92V${YA}" stroke="${C.borde}" stroke-width="1.2" stroke-dasharray="3 4"/>`;
  s += texto(e[0], 84, t('Desconectás', 'You unplug'), { peso: 600, ancla: 'middle' });
  s += texto(e[4], 84, t('Reconectás', 'You plug back'), { peso: 600, ancla: 'middle' });

  const carril = (i, nombre, tramos) => texto(X0 - 14, fila(i) + 18.5, nombre, { peso: 600, ancla: 'end' }) + franja(fila(i), tramos);
  s += carril(0, 'Sensor', [[X0, e[0], 'ok'], [e[0], e[4], 'falla', t('Desconectado', 'Unplugged')], [e[4], XF, 'ok']]);
  s += carril(1, t('Nodo', 'Node'), [[X0, e[1], 'ok'], [e[1], e[4], 'falla', t('Publica NA', 'Publishes NA')], [e[4], XF, 'ok']]);
  s += carril(2, 'Master', [[X0, e[2], 'ok'], [e[2], e[4], 'falla', t('«—» Sin lectura', '"—" No reading')], [e[4], XF, 'ok']]);
  s += carril(3, t('Aviso', 'Warning'), [[X0, e[3], 'off'], [e[3], e[4], 'alarma', t('Abierto', 'Open')], [e[4], XF, 'off', t('Cerrado', 'Closed')]]);

  s += ejes(X0, YA, YA, XF + 4) + tiempo(XF + 4, YA);
  for (const x of [(e[1] + e[2]) / 2, (e[2] + e[3]) / 2, (e[3] + e[4]) / 2]) s += corte(x, YA - 8, YA);
  ['0', '~15 s', '180 s', '10 min', '12 min'].forEach((l, i) => {
    s += `<path d="M${e[i]} ${YA - 5}v10" stroke="${C.line}" stroke-width="1.3"/>` + texto(e[i], YA + 20, l, { color: C.muted, ancla: 'middle' });
  });

  s += pie({ ancho: W, alto: H, fuentes: t('Lección 12 · Diagnosticar; README de Clima; SISTEMA §5.10. Sin escala.',
    'Lesson 12 · Troubleshooting; Climate sensor README; SISTEMA §5.10. Not to scale.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Un sensor se desconecta: qué pasa y cuándo', 'A sensor is unplugged: what happens and when'),
    alt: t('A los 15 s el nodo publica NA, a los 180 s el master muestra «—», a los 10 min llega el aviso y al reconectar todo vuelve y el aviso se cierra',
      'At 15 s the node publishes NA, at 180 s the master shows "—", at 10 min the warning arrives, and on plugging back everything returns and the warning closes'),
  }, s);
});
