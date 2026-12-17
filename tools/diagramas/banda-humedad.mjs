// Banda de humedad: el deshumidificador prende arriba de la banda y apaga abajo. Estilo C. node tools/diagramas/banda-humedad.mjs
import { C, t, r1, guardar, lienzo, pie, pieAlto, texto } from './estilo.mjs';
import { ejes, tiempo, umbral, guia, hito, marca, serie, franja } from './graficos.mjs';

guardar('banda-humedad', 'guias/img/banda-humedad', () => {
  const W = 720, H = 338 + pieAlto();
  const X0 = 86, XF = 560, YT = 84, YB = 270;            // ejes
  const hr = (v) => r1(YB - (v - 55.5) * (YB - YT) / 9);  // 55,5-64,5 %HR
  const yOn = hr(62.5), yObj = hr(60), yOff = hr(57.5);
  const xOn = 236, xOff = 400, xa = 96, xb = 552;
  let s = '';

  s += `<rect x="${X0}" y="${yOn}" width="${XF - X0}" height="${yOff - yOn}" fill="${C.bg}"/>`;
  s += umbral(X0, XF, yOn) + umbral(X0, XF, yOff);
  s += `<path d="M${X0} ${yObj}H${XF}" stroke="${C.borde}" stroke-width="1.2" stroke-dasharray="2 4"/>`;
  s += ejes(X0, YT - 8, YB, XF + 4);
  s += texto(X0 - 8, YT - 16, t('HR', 'RH'), { color: C.muted, ancla: 'end' });
  s += marca(X0 - 8, yOn, t('62,5 %', '62.5 %')) + marca(X0 - 8, yObj, '60 %') + marca(X0 - 8, yOff, t('57,5 %', '57.5 %'));
  s += tiempo(XF + 4, YB);

  // a la derecha: qué pasa en cada borde y adentro
  s += texto(XF + 14, yOn + 4.5, t('Prende', 'Turns on'), { peso: 600 });
  s += texto(XF + 14, yOff + 4.5, t('Apaga', 'Turns off'), { peso: 600 });
  s += texto(XF + 14, yObj - 4, t('Adentro,', 'Inside, it'), { color: C.muted });
  s += texto(XF + 14, yObj + 14, t('sigue igual', 'stays as is'), { color: C.muted });

  const yFr = 304;
  s += guia(xOn, yOn, yFr) + guia(xOff, yOff, yFr);
  s += serie([[xa, hr(58.6)], [170, hr(60.6)], [xOn, yOn], [272, hr(63.1)], [312, hr(62)], [354, hr(60)], [xOff, yOff],
    [432, hr(57)], [472, hr(57.9)], [520, hr(59.8)], [xb, hr(60.8)]]);
  s += hito(xOn, yOn) + hito(xOff, yOff);

  s += texto(xa, yFr - 8, t('Deshumidificador', 'Dehumidifier'), { peso: 600 });
  s += franja(yFr, [[xa, xOn, 'off', t('Apagado', 'Off')], [xOn, xOff, 'on', t('Prendido', 'On')], [xOff, xb, 'off', t('Apagado', 'Off')]]);

  s += pie({ ancho: W, alto: H, fuentes: t('¿Cómo controlo la humedad de mi sala?; SISTEMA §5.4. Objetivo 60 %, banda total 5.',
    'How do I control the humidity of my room?; SISTEMA §5.4. Target 60 %, total band 5.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Humedad: objetivo 60 %, banda 5', 'Humidity: target 60 %, band 5'),
    alt: t('El deshumidificador prende con 62,5 % y apaga con 57,5 %; adentro de la banda sigue como estaba',
      'The dehumidifier turns on at 62.5 % and off at 57.5 %; inside the band it stays as it was'),
  }, s);
});
