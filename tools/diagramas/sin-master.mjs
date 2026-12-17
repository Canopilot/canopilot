// Sin master: qué hace cada equipo. Grilla de pictogramas. Estilo C. node tools/diagramas/sin-master.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto } from './estilo.mjs';
import { icono } from './pictogramas.mjs';

guardar('sin-master', 'guias/img/sin-master', () => {
  const W = 720, H = 390 + pieAlto();
  const wC = 216, hC = 150, gap = 12, y0 = 66;
  const celdas = [
    ['repite', t('Potencia y Riego', 'Power and Irrigation'),
      t(['A los 3 min, repiten lo', 'que hicieron ayer y', 'anteayer a esa hora, en', 'franjas de 15 min.'],
        ['After 3 min, they repeat', 'what they did yesterday', 'and the day before at that', 'time, in 15-min slots.'])],
    ['foco', t('Luces', 'Lights'),
      t(['Siguen su horario con el', 'reloj de la Potencia.'], ['They keep their schedule', "on the Power node's clock."])],
    ['valvula', 'CO₂',
      t(['La válvula queda cerrada.', 'Si estaba abierta, cierra', 'al vencer el pulso', 'máximo (30 s de fábrica).'],
        ['The valve stays closed.', 'If it was open, it closes', 'when the maximum pulse', 'ends (30 s by default).'])],
    ['termometro', t('Clima', 'Climate sensor'),
      t(['Sigue midiendo, pero no', 'puede entregar las', 'lecturas.'], ['It keeps measuring, but', 'cannot deliver the', 'readings.'])],
    ['camara', t('Cámara', 'Camera'),
      t(['No toma fotos. Si pierde', 'la WiFi, levanta su punto', 'de acceso de rescate.'], ['It takes no photos. If it', 'loses WiFi, it brings up its', 'recovery access point.'])],
    ['enchufe', t('Enchufe WiFi', 'WiFi plug'),
      t(['Queda como estaba. Con', 'bomba o válvula de riego,', 'se apaga al vencer el', 'tope que le dio el master.'],
        ['It stays as it was. With an', 'irrigation pump or valve, it', 'switches off when the', 'master-given limit ends.'])],
  ];
  let s = '';
  celdas.forEach(([k, nombre, lineas], i) => {
    const x = 24 + (i % 3) * (wC + gap), y = y0 + Math.floor(i / 3) * (hC + gap);
    s += `<rect x="${x}" y="${y}" width="${wC}" height="${hC}" rx="12" fill="${C.bg}" stroke="${C.claro}"/>`;
    s += `<circle cx="${x + 34}" cy="${y + 36}" r="22" fill="${C.surf}" stroke="${C.claro}"/>` + icono(k, x + 34, y + 36, 1.2);
    s += texto(x + 66, y + 41, nombre, { tam: 14, peso: 700 });
    lineas.forEach((l, j) => { s += texto(x + 16, y + 80 + 19 * j, l); });
  });
  s += pie({ ancho: W, alto: H, fuentes: t('¿Qué pasa si se corta la luz o la WiFi? §1; Enchufes WiFi §3.', 'What happens if the power or WiFi goes out? §1; WiFi plugs §3.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Sin master: qué hace cada equipo', 'Without the master: what each device does'),
    alt: t('Sin master, Potencia y Riego repiten ayer y anteayer, las luces siguen su horario, la válvula de CO₂ cierra, el Clima mide sin entregar, la Cámara levanta su red de rescate y el enchufe WiFi queda como estaba',
      'Without the master, the Power node and the Irrigation node repeat yesterday and the day before, the lights keep their schedule, the CO₂ valve closes, the Climate sensor measures without delivering, the Camera node brings up its recovery network and the WiFi plug stays as it was'),
  }, s);
});
