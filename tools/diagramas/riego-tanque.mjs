// El tanque de riego: toma de la bomba, flotantes CORTE y BAJO, y la hidráulica hasta los goteros. Estilo C.
// node tools/diagramas/riego-tanque.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, nota, sombra, sombraCable, puntaFlecha, cotaV } from './estilo.mjs';

// Caño o manguera: tubo gris con luz.
const cano = (d, w = 11) =>
  `<path d="${d}" fill="none" stroke="${C.gris}" stroke-width="${w}" stroke-linejoin="round"/>` +
  `<path d="${d}" fill="none" stroke="${C.surf2}" stroke-width="${w - 4}" stroke-linejoin="round"/>`;
const flujo = (x, y, ang) => puntaFlecha(x, y, ang, C.azul, 9);
// Flotante reed de vástago: ménsula en la pared, tuerca M16, vástago y flotador arriba (con agua).
function flotante(xs, y) {
  let s = `<rect x="46" y="${y - 38}" width="${xs - 46 + 16}" height="6" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<rect x="46" y="${y - 38}" width="6" height="22" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<rect x="${xs - 8}" y="${y - 46}" width="16" height="8" rx="1.5" fill="${C.pizarra}"/>`;
  s += `<rect x="${xs - 2}" y="${y - 32}" width="4" height="50" fill="${C.gris}"/>`;
  s += `<rect x="${xs - 5}" y="${y + 17}" width="10" height="3" rx="1" fill="${C.pizarra}"/>`;
  s += sombra(`<rect x="${xs - 11}" y="${y - 13}" width="22" height="26" rx="6" fill="${C.surf}" stroke="${C.gris}" stroke-width="1.2"/>`);
  s += `<rect x="${xs - 2}" y="${y - 13}" width="4" height="26" fill="${C.gris}"/>`;
  return s;
}
// Electroválvula vertical: cuerpo y bobina al costado.
function valvula(x, y) {
  return sombra(`<rect x="${x - 15}" y="${y}" width="30" height="34" rx="4" fill="url(#metal)" stroke="${C.gris}" stroke-width="1.2"/>`) +
    sombra(`<rect x="${x + 15}" y="${y + 3}" width="20" height="28" rx="4" fill="${C.pizarra}"/>`) +
    `<rect x="${x + 35}" y="${y + 13}" width="5" height="8" rx="1" fill="url(#metal)"/>`;
}
// Maceta con planta; devuelve también dónde clava el gotero.
function maceta(x, piso) {
  const top = piso - 58;
  let s = sombra(`<path d="M${x - 25} ${top} L${x + 25} ${top} L${x + 19} ${piso} L${x - 19} ${piso} Z" fill="${C.pizarra}"/>`);
  s += `<rect x="${x - 26}" y="${top - 3}" width="52" height="7" rx="2" fill="${C.ink}"/>`;
  s += `<rect x="${x - 22}" y="${top + 4}" width="44" height="6" fill="${C.warn}"/>`;
  s += `<path d="M${x} ${top + 4} V${top - 40}" stroke="${C.verde}" stroke-width="2.4"/>`;
  for (const [dx, dy, a] of [[-8, -16, -30], [8, -22, 30], [-7, -32, -35], [7, -38, 35]])
    s += `<ellipse cx="${x + dx}" cy="${top + dy}" rx="8" ry="4" fill="${C.verde}" transform="rotate(${a} ${x + dx} ${top + dy})"/>`;
  return { svg: s, gx: x - 20, gy: top + 6 };
}

guardar('riego-tanque', 'guias/img/riego-tanque', () => {
  const W = 900, H = 612 + pieAlto();
  const PISO = 520, TX0 = 40, TX1 = 420, TY = 124, NIVEL = 168;
  const TOMA = 478, CORTE = 438, BAJO = CORTE - 200;      // 10 px por cm: 4 cm y 2 dm
  let s = '';

  // ---------- piso
  s += `<rect x="24" y="${PISO}" width="${W - 48}" height="10" fill="${C.surf2}"/><path d="M24 ${PISO}H${W - 24}" stroke="${C.borde}" stroke-width="1.4"/>`;

  // ---------- tanque en corte, con la solución
  s += `<rect x="${TX0 + 6}" y="${NIVEL}" width="${TX1 - TX0 - 12}" height="${PISO - 6 - NIVEL}" fill="${C.noche}"/>`;
  s += `<path d="M${TX0 + 6} ${NIVEL}H${TX1 - 6}" stroke="${C.azul}" stroke-width="2"/>`;
  s += sombra(`<path d="M${TX0} ${TY} V${PISO} H${TX1} V${TY} h-6 V${PISO - 6} H${TX0 + 6} V${TY} Z" fill="${C.borde}" stroke="${C.gris}"/>`);
  s += texto(TX0 + 6, TY - 12, t('Tanque de solución', 'Solution tank'), { peso: 700, tam: 14 });

  // ---------- niveles de referencia
  const nivel = (y, col) => `<path d="M${TX0 + 8} ${y}H${TX1 - 8}" stroke="${col}" stroke-width="1.3" stroke-dasharray="5 4"/>`;
  s += nivel(TOMA, C.muted) + nivel(CORTE, C.danger) + nivel(BAJO, C.naranja);

  // ---------- flotantes
  s += flotante(88, CORTE) + flotante(88, BAJO);
  s += texto(108, CORTE - 24, 'CORTE', { peso: 700, color: C.danger });
  s += texto(108, CORTE - 7, t('Seco: frena la bomba', 'Dry: stops the pump'), { color: C.ink });
  s += texto(108, BAJO - 24, t('BAJO', 'BAJO (low)'), { peso: 700, color: C.naranja });
  s += texto(108, BAJO - 7, t('Seco: aviso de tanque bajo', 'Dry: tank-low warning'), { color: C.ink });
  s += texto(60, 318, t('Flotantes reed M16,', 'M16 reed float switches,'), { peso: 600 });
  s += texto(60, 336, t('montados para que', 'mounted so they'), { color: C.ink });
  s += texto(60, 354, t('con agua cierren', 'close in water'), { color: C.ink });

  // ---------- cotas
  s += cotaV(300, CORTE, TOMA, C.acc, 8);
  s += texto(310, TOMA - 15, '3-5 cm', { peso: 600, color: C.acc });
  s += cotaV(300, BAJO, CORTE, C.acc, 8);
  s += texto(310, 330, 'Δh = 2 dm', { peso: 700, color: C.acc });
  s += texto(310, 348, t('(ejemplo)', '(example)'), { color: C.acc });

  // ---------- toma, bomba y caño común
  const xT = 392, xB = 478, yC = 300;
  s += sombraCable(cano(`M${xT} ${TOMA} V104 H440 V486 H456`) + cano(`M${xB} 462 V${yC} H800 V360`));
  s += `<rect x="${xT - 8}" y="${TOMA - 2}" width="16" height="6" rx="1.5" fill="${C.gris}"/>`;
  s += texto(xT - 10, TOMA + 22, t('Toma de la bomba', 'Pump intake'), { peso: 600, ancla: 'end' });
  s += flujo(xT, 250, -90) + flujo(440, 300, 90) + flujo(xB, 400, -90) + flujo(632, yC, 0);
  // bomba: caracol con la entrada al frente y la salida arriba, motor con aletas
  s += sombra(`<rect x="470" y="508" width="100" height="12" rx="2" fill="${C.pizarra}"/>` +
    `<rect x="500" y="466" width="76" height="42" rx="8" fill="${C.azul}"/>` +
    `<circle cx="${xB}" cy="486" r="24" fill="url(#metal)" stroke="${C.gris}" stroke-width="1.2"/>`);
  for (let x = 512; x < 570; x += 8) s += `<line x1="${x}" y1="470" x2="${x}" y2="504" stroke="#fff" stroke-opacity="0.3" stroke-width="2"/>`;
  s += `<circle cx="${xB}" cy="486" r="9" fill="${C.surf2}" stroke="${C.gris}"/>`;
  s += texto(538, 456, t('Bomba', 'Pump'), { peso: 600, ancla: 'middle' });
  // filtro de malla
  s += sombra(`<rect x="520" y="${yC - 19}" width="60" height="38" rx="6" fill="url(#metal)" stroke="${C.gris}" stroke-width="1.2"/>`);
  s += `<rect x="530" y="${yC - 13}" width="40" height="26" rx="3" fill="${C.infoSoft}" stroke="${C.borde}"/>`;
  for (let i = 0; i < 6; i++) s += `<line x1="${533 + i * 7}" y1="${yC - 12}" x2="${533 + i * 7}" y2="${yC + 12}" stroke="${C.azul}" stroke-width="0.8"/>`;
  for (let i = 0; i < 4; i++) s += `<line x1="531" y1="${yC - 9 + i * 6}" x2="569" y2="${yC - 9 + i * 6}" stroke="${C.azul}" stroke-width="0.8"/>`;
  s += texto(550, yC - 28, t('Filtro de malla', 'Mesh filter'), { peso: 600, ancla: 'middle' });
  s += texto(735, yC - 16, t('Caño común', 'Shared pipe'), { peso: 600, ancla: 'middle' });

  // ---------- una válvula por zona, cada una en su rama, y los goteros
  const zonas = [[670, t('Zona 1', 'Zone 1'), [634, 706]], [800, t('Zona 2', 'Zone 2'), [764, 836]]];
  const yGot = 392;
  for (const [x, nom, mac] of zonas) {
    const m = mac.map((mx) => maceta(mx, PISO));
    s += sombraCable(cano(`M${x} ${yC} V326`) + cano(`M${x} 358 V${yGot} M${m[0].gx} ${yGot} H${m[1].gx}`, 9) +
      m.map((q) => `<path d="M${q.gx} ${yGot} V${q.gy - 6}" stroke="${C.ink}" stroke-width="2.2"/>`).join(''));
    s += valvula(x, 326);
    s += texto(x - 20, 338, t('Válvula', 'Valve'), { peso: 600, ancla: 'end' });
    s += texto(x - 20, 356, nom, { color: C.ink, ancla: 'end' });
    for (const q of m) {
      s += q.svg;
      s += `<path d="M${q.gx - 3} ${q.gy - 9} h6 l-1.5 9 h-3 Z" fill="${C.ink}"/>`;
    }
  }
  s += `<rect x="${670 - 7}" y="${yC - 9}" width="14" height="18" rx="2" fill="${C.gris}"/>`;
  s += `<path d="M612 ${yGot + 30} H604" stroke="${C.line}" stroke-width="1.2"/>`;
  s += texto(600, yGot + 35, t('Goteros', 'Drippers'), { peso: 600, ancla: 'end' });

  // ---------- la cuenta de BAJO
  s += nota({ x: 24, y: 542, w: 600, h: 58, lineas: [
    t('BAJO va a Δh = consumo diario × días de margen ÷ área del tanque, sobre CORTE.',
      'BAJO goes at Δh = daily use × days of margin ÷ tank area, above CORTE.'),
    t('Ejemplo: 20 L/día × 2 días ÷ 20 dm² = 2 dm.', 'Example: 20 L/day × 2 days ÷ 20 dm² = 2 dm.')] });

  s += pie({ ancho: W, alto: H, fuentes: t('Armar el riego › Hidráulica y Etapa 2; Dónde va cada sensor › Riego. No a escala.',
    'Assembling the Irrigation node › Hydraulics and stage 2; Where each sensor goes › Irrigation. Not to scale.') });
  return lienzo({ ancho: W, alto: H, titulo: t('El tanque de riego y sus flotantes', 'The irrigation tank and its float switches'),
    alt: t('Tanque de solución en corte con la toma de la bomba, el flotante CORTE 3-5 cm arriba de la toma y el BAJO 2 dm más arriba en el ejemplo; la bomba, el caño común, el filtro de malla y una válvula por zona hasta los goteros',
      'Cutaway solution tank with the pump intake, the CORTE float switch 3-5 cm above the intake and BAJO 2 dm higher in the example; the pump, the shared pipe, the mesh filter and one valve per zone down to the drippers') }, s);
});
