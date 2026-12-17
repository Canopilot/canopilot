// Térmica y diferencial: qué protege cada uno. Estilo B (esquema). node tools/diagramas/00-termica-diferencial.mjs
import { C, t, negrita, guardar, lienzo, pie, leyenda, texto, nota, bloque, cable, punto, tierra, flecha, RED } from './estilo.mjs';

// La paleta no trae redes de 220 V: se arman acá con colores de C (fase marrón, neutro azul, tierra verde).
const FUGA = C.danger;
// Punta de flecha en (x, y) mirando a `ang` grados (0 = derecha, 90 = abajo).

guardar('00-termica-diferencial', 'aprender/img/00-termica-diferencial', () => {
  const W = 860, H = 668;
  const YT = 176, YN = 240, YF = 316;          // tierra arriba (no pasa por nada), neutro, fase abajo (la toca la persona)
  let s = '';

  // Red: de dónde salen tierra, neutro y fase
  const R = bloque({
    x: 24, y: 100, w: 124, h: 250, titulo: t('Red 220 V', '220 V mains'),
    der: [[t('Tierra', 'Earth'), RED.tierra, YT, 64], [t('Neutro', 'Neutral'), RED.neutro, YN, 64], [t('Fase', 'Phase'), RED.fase, YF, 64]],
  });
  s += R.fondo;

  // Carga con carcasa de metal: la tierra va a la carcasa; fase y neutro, a lo de adentro
  const CX = 664, CW = 172, CY = 146, CH = 226, IX = 704, IW = 92;
  s += `<rect x="${CX}" y="${CY}" width="${CW}" height="${CH}" rx="10" fill="${C.surf2}" stroke="${C.ink}" stroke-width="2.4"/>\n`;
  s += texto(CX + CW / 2, CY + CH - 12, t('Carcasa', 'Casing'), { tam: 13, ancla: 'middle', color: C.muted }) + '\n';

  // Cables: tierra directa (por arriba de todo), neutro de vuelta, fase de ida
  s += cable(`M${R.der[0].x} ${YT}H${CX}`, RED.tierra, 2.6) + '\n';
  s += cable(`M${R.der[1].x} ${YN}H${IX}`, RED.neutro, 2.6) + '\n';
  s += cable(`M${R.der[2].x} ${YF}H${IX}`, RED.fase, 2.6) + '\n';
  s += punto(CX, YT, RED.tierra, 4.5) + '\n';
  s += flecha(325, YF, 0, RED.fase) + flecha(515, YF, 0, RED.fase) + flecha(620, YN, 180, RED.neutro) + flecha(325, YN, 180, RED.neutro) + '\n';

  // Lo de adentro de la carga
  s += `<rect x="${IX}" y="${YN - 20}" width="${IW}" height="${YF - YN + 40}" rx="8" fill="${C.surf}" stroke="${C.line}" stroke-width="1.5"/>\n`;
  s += texto(IX + IW / 2, (YN + YF) / 2 + 5, t('Carga', 'Load'), { tam: 15, peso: 700, ancla: 'middle' }) + '\n';

  // Falla: lo de adentro toca la carcasa; la corriente vuelve por la tierra
  const BX = IX + IW / 2;
  s += cable(`M${BX - 2} ${YN - 20}L${BX + 8} ${YN - 38}L${BX - 8} ${YN - 50}L${BX + 4} ${CY}`, FUGA, 2.6) + '\n';
  s += texto(BX + 16, YN - 40, t('Falla', 'Fault'), { tam: 13, peso: 700, color: FUGA }) + '\n';
  s += flecha(600, YT, 180, FUGA) + flecha(325, YT, 180, FUGA) + '\n';
  s += texto(632, YT - 14, t('Carcasa con falla → tierra → el diferencial corta', 'Faulty casing → earth → the RCD trips'),
    { tam: 13, peso: 700, color: FUGA, ancla: 'end' }) + '\n';

  // Térmica bipolar: corta los dos cables
  const TX = 250;
  s += `<rect x="${TX - 40}" y="${YN - 18}" width="80" height="${YF - YN + 36}" rx="8" fill="${C.surf}" stroke="${C.ink}" stroke-width="1.6"/>\n`;
  s += texto(TX, (YN + YF) / 2 + 5, t('Térmica', 'Breaker'), { tam: 14, peso: 700, ancla: 'middle' }) + '\n';

  // Diferencial: mide los dos cables
  const DX = 360, DW = 108;
  s += `<rect x="${DX}" y="${YN - 34}" width="${DW}" height="${YF - YN + 68}" rx="10" fill="${C.surf2}" stroke="${C.line}" stroke-width="1.5"/>\n`;
  s += texto(DX + DW / 2, (YN + YF) / 2 - 6, t('Diferencial', 'RCD'), { tam: 14, peso: 700, ancla: 'middle' }) + '\n';
  s += texto(DX + DW / 2, (YN + YF) / 2 + 14, '30 mA', { tam: 14, ancla: 'middle' }) + '\n';

  // Qué protege cada una
  s += texto(TX, YF + 52, negrita(t('Protege los cables', 'Protects the wires')), { tam: 13, ancla: 'middle' }) + '\n';
  s += texto(TX, YF + 71, t('A vos no te protege', 'It does not protect you'), { tam: 13, ancla: 'middle', color: C.muted }) + '\n';
  s += texto(DX + DW / 2, YF + 52, negrita(t('Protege a las personas', 'Protects people')), { tam: 13, ancla: 'middle' }) + '\n';

  // La persona toca la fase después de las protecciones y la corriente se va a tierra por su cuerpo
  const PX = 584, MANO = 560, PY = YF + 50;
  const persona = C.muted;
  s += `<circle cx="${PX}" cy="${PY}" r="11" fill="${persona}"/>\n`;
  s += cable(`M${PX} ${PY + 17}V${PY + 62}`, persona, 15) + '\n';
  s += cable(`M${PX - 3} ${PY + 21}L${MANO + 1} ${YF + 9}`, persona, 7) + '\n';
  s += cable(`M${PX - 3} ${PY + 64}L${PX - 13} ${PY + 104}M${PX + 3} ${PY + 64}L${PX + 13} ${PY + 104}`, persona, 8) + '\n';
  s += `<path d="M${MANO} ${YF + 2}L${PX - 2} ${PY + 20}L${PX} ${PY + 64}V${PY + 110}" fill="none" stroke="${FUGA}" stroke-width="2.6" stroke-dasharray="6 4" stroke-linecap="round" stroke-linejoin="round"/>\n`;
  s += flecha(572, YF + 37, 60, FUGA) + flecha(PX, PY + 84, 90, FUGA) + '\n';
  s += punto(MANO, YF, FUGA, 4.5) + '\n';
  s += tierra(PX, PY + 112, RED.tierra) + '\n';
  const LX = 616, LY = PY + 34;
  s += texto(LX, LY, t('Parte de la corriente', 'Part of the current'), { tam: 13, color: FUGA }) + '\n';
  s += texto(LX, LY + 19, t('se va a tierra', 'leaks to earth'), { tam: 13, color: FUGA }) + '\n';
  s += texto(LX, LY + 38, t('por tu cuerpo:', 'through your body:'), { tam: 13, color: FUGA }) + '\n';
  s += texto(LX, LY + 60, t('El diferencial corta', 'The RCD trips'), { tam: 13, peso: 700, color: FUGA }) + '\n';

  s += R.frente;

  s += nota({ x: 24, y: 502, w: 520, h: 38, lineas: [
    `${negrita(t('El ESP32 no corta una sobrecorriente:', 'The ESP32 does not cut an overcurrent:'))} ${t('la corta la térmica.', 'the breaker does.')}`] }) + '\n';
  s += nota({ x: 24, y: 550, w: 680, h: 56, tipo: 'peligro', lineas: [
    t('El diferencial no corta si tocás fase y neutro a la vez, ni lo que está antes de él.',
      'The RCD does not trip if you touch phase and neutral at once, nor for what is before it.'),
    t('Es respaldo: se trabaja igual con la térmica baja y comprobado con el tester.',
      'It is a backup: you still work with the breaker off and checked with the multimeter.')] }) + '\n';

  s += leyenda([[RED.fase, t('Fase', 'Phase')], [RED.neutro, t('Neutro', 'Neutral')], [RED.tierra, t('Tierra', 'Earth')], [FUGA, t('Fuga', 'Leak')]],
    { ancho: W, colW: 90, ultima: 64 });
  s += pie({ ancho: W, alto: H, fuentes: t('Lección 00 · Seguridad; UNMdP; AEA 90364-7-770 (2017) §770.16.5.1-2; AEA 90364-7-771.',
    'Lesson 00 · Safety; UNMdP; AEA 90364-7-770 (2017) §770.16.5.1-2; AEA 90364-7-771.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('La térmica corta fase y neutro', 'The breaker cuts phase and neutral'),
    alt: t('La térmica corta fase y neutro y protege los cables; si parte de la corriente se va a tierra, por una carcasa con falla o por el cuerpo, el diferencial de 30 mA corta',
      'The breaker cuts phase and neutral and protects the wires; if part of the current leaks to earth, through a faulty casing or through the body, the 30 mA RCD trips'),
  }, s);
});
