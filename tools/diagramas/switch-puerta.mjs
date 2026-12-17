// El switch de puerta de microondas: qué patas usar (tester en continuidad) y cómo lo lee el nodo. Estilo C.
// node tools/diagramas/switch-puerta.mjs
import {
  C, t, negrita, guardar, lienzo, pie, pieAlto, texto, panel, multimetro, punta, cablePlano, curva, sombra,
  sombraCable, cable,
} from './estilo.mjs';

const pill = (cx, cy, txt, fondo, w = 52) => `<rect x="${cx - w / 2}" y="${cy - 12}" width="${w}" height="24" rx="12" fill="${fondo}"/><text x="${cx}" y="${cy + 4.5}" text-anchor="middle" font-size="13" font-weight="700" fill="${C.surf}">${txt}</text>`;

// Contacto chico entre dos puntos: 'cerrado', 'abierto' o 'cortado' (abierto y con el cable partido).
function contacto(cx, cy, estado) {
  const a = cx - 26, b = cx + 26;
  let s = cable(`M${a - 14} ${cy}H${a}M${b} ${cy}H${b + 14}`, C.muted, 2);
  s += estado === 'cerrado' ? cable(`M${a} ${cy}L${b} ${cy}`, C.ink, 2.6) : cable(`M${a} ${cy}L${b - 6} ${cy - 15}`, C.ink, 2.6);
  s += `<circle cx="${a}" cy="${cy}" r="3.5" fill="${C.ink}"/><circle cx="${b}" cy="${cy}" r="3.5" fill="${C.surf}" stroke="${C.ink}" stroke-width="1.6"/>`;
  if (estado === 'cortado') s += `<rect x="${b + 4}" y="${cy - 3}" width="10" height="6" fill="${C.surf}"/>` + cable(`M${b + 5} ${cy - 6}l8 12M${b + 13} ${cy - 6}l-8 12`, C.danger, 2);
  return s;
}

guardar('switch-puerta', 'Nodos/Potencia/diagramas/switch-puerta', () => {
  const W = 880, H = 514 + pieAlto();
  let s = '';
  s += panel({ x: 16, y: 58, w: 416, h: 442, clave: '1.', titulo: t('Qué patas usar', 'Which tabs to use'), sub: t('Tester en continuidad', 'Multimeter on continuity') });
  s += panel({ x: 444, y: 58, w: 420, h: 442, clave: '2.', titulo: t('Cómo lo lee el nodo', 'How the node reads it'), sub: t('Con el devkit', 'With the devkit') });

  // ===== 1: el switch y el tester =====
  {
    const SX = 44, SY = 172, SW = 176, SH = 70;
    const pata = { NC: SX + 34, NO: SX + 88, COM: SX + 142 };
    // émbolo apretado
    s += `<rect x="${SX + 30}" y="${SY - 12}" width="24" height="14" rx="3" fill="${C.surf2}" stroke="${C.borde}"/>`;
    s += cable(`M${SX + 42} ${SY - 46}V${SY - 22}`, C.azul, 2.6) + `<path d="M${SX + 36} ${SY - 26}L${SX + 42} ${SY - 16}L${SX + 48} ${SY - 26}Z" fill="${C.azul}"/>`;
    s += texto(SX + 58, SY - 26, t('Émbolo apretado', 'Plunger pressed'), { peso: 600, color: C.azul });
    // cuerpo y patas (faston)
    let sw = `<rect x="${SX}" y="${SY}" width="${SW}" height="${SH}" rx="6" fill="${C.pizarra}"/>`;
    for (const [n, x] of Object.entries(pata)) {
      sw += `<rect x="${x - 7}" y="${SY + SH}" width="14" height="28" rx="2" fill="url(#metal)" stroke="${C.gris}"/><circle cx="${x}" cy="${SY + SH + 16}" r="2.5" fill="${C.gris}"/>`;
      sw += `<text x="${x}" y="${SY + SH - 12}" text-anchor="middle" font-size="13" font-weight="700" fill="${C.surf}">${n}</text>`;
    }
    s += sombra(sw);
    // tester: negra en COM, roja en NO
    const m = multimetro(278, 128, { modo: '•)))', sel: 3 });
    s += m.svg;
    const tip = SY + SH + 30;
    const pN = punta(pata.COM, tip, 1, 'negro'), pR = punta(pata.NO, tip, 1, 'rojo');
    const yb = m.salida;
    s += sombraCable(
      cablePlano(curva(m.borne.V.x, yb, pR.x, yb - 14, 34, 44) + ` L${pR.x} ${pR.y}`, 'rojo') +
      cablePlano(curva(m.borne.COM.x, yb, pN.x, yb - 14, 16, 24) + ` L${pN.x} ${pN.y}`, 'negro') +
      pR.svg + pN.svg + m.ficha('COM', 'negro') + m.ficha('V', 'rojo'));
    // pita
    s += `<path d="M266 156a14 14 0 0 0 0 24M258 150a22 22 0 0 0 0 36" fill="none" stroke="${C.acc}" stroke-width="2.2" stroke-linecap="round"/>`;
    s += texto(258, 140, t('Pita', 'Beeps'), { peso: 700, color: C.acc, ancla: 'middle' });

    s += texto(36, 432, `${negrita(t('Apretado:', 'Pressed:'))} ${t('pita entre COM y NO.', 'it beeps between COM and NO.')}`);
    s += texto(36, 452, `${negrita(t('Suelto:', 'Released:'))} ${t('no pita.', 'no beep.')}`);
    s += texto(36, 478, t('En el switch dice NO: es el NA (normal abierto).', 'NO: normally open.'), { color: C.muted });
  }

  // ===== 2: el circuito y la lectura =====
  {
    const X = 464;
    s += `<rect x="${X}" y="122" width="226" height="140" rx="10" fill="${C.surf}" stroke="${C.line}" stroke-dasharray="5 4"/>`;
    s += texto(X + 12, 142, t('Caja del nodo', 'Node box'), { color: C.muted });
    const RX = 600, Y3 = 160, YG = 214, YN = 242;   // resistencia; filas de 3,3 V, GPIO35 y GND
    s += texto(X + 14, Y3 + 5, '3,3 V'.replace(',', t(',', '.')), { peso: 700, color: C.naranja });
    s += texto(X + 14, YG + 5, 'GPIO35', { peso: 700, color: C.azul });
    s += texto(X + 14, YN + 5, 'GND', { peso: 700 });
    // pull-up de 1 kΩ (marrón, negro, rojo)
    s += cable(`M${X + 58} ${Y3}H${RX}V${Y3 + 4}`, C.naranja, 2.4);
    s += `<rect x="${RX - 7}" y="${Y3 + 4}" width="14" height="30" rx="5" fill="${C.surf2}" stroke="${C.borde}"/>`;
    for (const [k, col] of [C.warn, C.ink, C.rojo].entries()) s += `<rect x="${RX - 7}" y="${Y3 + 10 + k * 6}" width="14" height="3" fill="${col}"/>`;
    s += cable(`M${RX} ${Y3 + 34}V${YG}`, C.azul, 2.4);
    s += texto(RX + 14, Y3 + 17, '1 kΩ', { peso: 700 });
    s += texto(RX + 14, Y3 + 35, t('Obligatoria', 'Required'), { color: C.warn });
    // cables al switch: GPIO35 a NO, GND a COM
    const SWX = 760, SWY = 194;
    s += sombraCable(
      cablePlano(`M${X + 70} ${YG}H${SWX - 12}`, 'azul', 3.5) +
      cablePlano(`M${X + 46} ${YN}H${SWX - 12}`, 'negro', 3.5));
    s += `<circle cx="${RX}" cy="${YG}" r="4" fill="${C.azul}"/>`;
    s += texto(SWX - 50, YG - 8, 'NO', { peso: 600, ancla: 'middle' });
    s += texto(SWX - 50, YN - 8, 'COM', { peso: 600, ancla: 'middle' });
    let sw = `<rect x="${SWX}" y="${SWY}" width="74" height="70" rx="6" fill="${C.pizarra}"/><rect x="${SWX + 74}" y="${SWY + 12}" width="12" height="22" rx="3" fill="${C.surf2}" stroke="${C.borde}"/>`;
    for (const y of [YG, YN]) sw += `<rect x="${SWX - 14}" y="${y - 6}" width="16" height="12" rx="2" fill="url(#metal)" stroke="${C.gris}"/>`;
    s += sombra(sw);
    s += texto(SWX + 37, SWY - 12, 'Switch', { peso: 600, ancla: 'middle' });

    // la lectura
    const cx = { est: X, con: 640, gpio: 736, lee: 814 };
    const y0 = 304;
    s += texto(cx.est, y0, t('Puerta', 'Door'), { color: C.muted }) + texto(cx.con, y0, t('Contacto', 'Contact'), { color: C.muted, ancla: 'middle' });
    s += texto(cx.gpio, y0, 'GPIO35', { color: C.muted, ancla: 'middle' }) + texto(cx.lee, y0, t('Lee', 'Reads'), { color: C.muted, ancla: 'middle' });
    s += `<path d="M${X} ${y0 + 10}H${X + 380}" stroke="${C.claro}"/>`;
    const filas = [
      [t('Cerrada', 'Closed'), t('émbolo apretado', 'plunger pressed'), 'cerrado', t('Bajo', 'Low'), C.pizarra, t('Cerrada', 'Closed')],
      [t('Abierta', 'Open'), '', 'abierto', t('Alto', 'High'), C.naranja, t('Abierta', 'Open')],
      [t('Cable cortado', 'Cut cable'), t('o desenchufado', 'or unplugged'), 'cortado', t('Alto', 'High'), C.naranja, t('Abierta', 'Open')],
    ];
    filas.forEach(([est, sub, con, nivel, col, lee], i) => {
      const y = y0 + 40 + i * 46;
      s += texto(cx.est, y + (sub ? -2 : 5), est, { peso: 700 });
      if (sub) s += texto(cx.est, y + 16, sub, { color: C.muted });
      s += contacto(cx.con, y + 2, con) + pill(cx.gpio, y, nivel, col);
      s += texto(cx.lee, y + 5, lee, { peso: 700, ancla: 'middle', color: i === 2 ? C.danger : C.ink });
    });
    s += texto(X, 482, t('Una falla siempre se ve como puerta abierta.', 'A fault always shows up as an open door.'), { color: C.danger, peso: 600 });
  }

  s += pie({
    ancho: W, alto: H,
    fuentes: t('README de Potencia › La puerta: switch de microondas; PINOUT de Potencia › Puerta.',
      'Power node README › The door: microwave switch; Power node PINOUT › Door.'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('La puerta: el switch de microondas', 'The door: the microwave switch'),
    alt: t('El switch de la puerta: qué patas usar, cómo se prueba con el tester y cómo lo lee el nodo',
      'The door switch: which tabs to use, how to test it with the multimeter and how the node reads it'),
  }, s);
});
