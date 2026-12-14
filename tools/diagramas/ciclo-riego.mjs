// Ciclo de riego con los ajustes de fábrica del nodo Riego: zona, demora, tope y descanso de la bomba. Estilo C.
// node tools/diagramas/ciclo-riego.mjs
import { C, t, r1, guardar, lienzo, pie, pieAlto, texto, negrita } from './estilo.mjs';
import { ejes, tiempo, franja, cota, corte } from './graficos.mjs';

guardar('ciclo-riego', 'Nodos/Riego/diagramas/ciclo-riego', () => {
  const W = 720, H = 306 + pieAlto();
  // Escala partida: 0-40 s a 6 px/s; después del corte, 40-2050 s comprimidos.
  const X0 = 110, XC = 360, XF = 690, YA = 282;
  const x = (s) => r1(s <= 40 ? X0 + s * 6 : XC + 10 + (s - 40) * (XF - XC - 10) / 2010);
  const yZ = 118, yB = 200;
  let s = '';

  // carriles, después el corte de la escala y arriba de todo las cotas
  s += texto(X0 - 14, yZ + 18.5, t('Zona', 'Zone'), { peso: 600, ancla: 'end' });
  s += `<linearGradient id="se-va"><stop offset="0" stop-color="${C.acc}"/><stop offset="1" stop-color="${C.acc}" stop-opacity="0"/></linearGradient>`;
  s += `<rect x="${x(610) - 8}" y="${yZ}" width="70" height="28" fill="url(#se-va)"/>`;
  s += franja(yZ, [[X0, x(610), 'on', t('Abierta', 'Open')]]);
  s += texto(X0 - 14, yB + 18.5, t('Bomba', 'Pump'), { peso: 600, ancla: 'end' });
  s += franja(yB, [[X0, x(10), 'off', t('Espera', 'Waits')], [x(10), x(610), 'on', t('Bombea', 'Pumping')], [x(610), XF, 'off', t('Descanso', 'Rest')]]);
  s += ejes(X0, YA, YA, XF + 4) + tiempo(XF + 4, YA);
  s += corte(XC + 5, yZ - 2, YA);

  s += cota(X0, x(30), yZ - 14, `${negrita('30 s')} ${t('«Zona min abierta»', 'zone min open')}`);
  s += cota(x(10), x(610), yB - 14, `${negrita('600 s')} ${t('«Bomba max»', 'pump run limit')}`);
  s += cota(x(610), XF, yB - 14, `${negrita('1440 s')} ${t('«Bomba descanso»', 'pump rest')}`);
  s += cota(X0, x(10), yB + 42, `${negrita('10 s')} ${t('«Bomba demora apertura»', 'pump opening delay')}`, { abajo: true, desde: true });

  s += pie({ ancho: W, alto: H, fuentes: t('README de Riego › Protecciones (valores de fábrica). Escala cortada.',
    'Irrigation node README › Protections (factory defaults). Broken time scale.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Un riego: la zona abre y la bomba arranca después', 'One watering: the zone opens and the pump starts after'),
    alt: t('La zona abre, la bomba espera 10 s, bombea como máximo 600 s y después descansa 1440 s',
      'The zone opens, the pump waits 10 s, pumps for at most 600 s and then rests for 1440 s'),
  }, s);
});
