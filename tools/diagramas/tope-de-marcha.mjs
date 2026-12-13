// Tope de marcha de una salida: duty máximo 90 % en una ventana de 60 min. Estilo C. node tools/diagramas/tope-de-marcha.mjs
import { t, r1, guardar, lienzo, pie, pieAlto, texto, negrita } from './estilo.mjs';
import { franja, cota } from './graficos.mjs';

guardar('tope-de-marcha', 'guias/img/tope-de-marcha', () => {
  const W = 720, H = 196 + pieAlto();
  const X0 = 110, XF = 680, y = 108;
  const x = (min) => r1(X0 + min * (XF - X0) / 60);
  let s = '';
  s += cota(X0, x(54), y - 14, `${t('Duty máximo', 'Maximum duty')} ${negrita('90 %')}`);
  s += cota(x(54), XF, y - 14, t('Descanso', 'Rest'));
  s += texto(X0 - 14, y + 18.5, t('Salida', 'Output'), { peso: 600, ancla: 'end' });
  s += franja(y, [[X0, x(54), 'on', t('Marcha acumulada · 54 min', 'Accumulated running · 54 min')], [x(54), XF, 'off', '6 min']]);
  s += cota(X0, XF, y + 46, `${t('Ventana', 'Window')} ${negrita('60 min')}`, { abajo: true });
  s += pie({ ancho: W, alto: H, fuentes: t('guía · Usar el master (Protecciones › Tope de marcha). El ejemplo de la guía.',
    'guide · Using the master (Protections › Running cap). The example in the guide.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Tope de marcha: 90 % de una ventana de 60 min', 'Running cap: 90 % of a 60 min window'),
    alt: t('Con duty máximo 90 % y ventana de 60 min, la salida marcha 54 min y descansa 6',
      'With 90 % maximum duty and a 60 min window, the output runs 54 min and rests 6'),
  }, s);
});
