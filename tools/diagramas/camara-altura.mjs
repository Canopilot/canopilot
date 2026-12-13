// La cámara: qué cubre según la altura, de costado y visto de arriba. Estilo C.
// node tools/diagramas/camara-altura.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, panel, nota, sombra, r1, cotaV, cotaH, planta, PLANTA } from './estilo.mjs';

// Planta vista de arriba: hojas en estrella.
function plantaArriba(x, y, r = 26) {
  let s = '';
  for (let i = 0; i < 7; i++) {
    const a = (i * 360) / 7, ex = r1(x + (r / 2) * Math.cos((a * Math.PI) / 180)), ey = r1(y + (r / 2) * Math.sin((a * Math.PI) / 180));
    s += `<ellipse cx="${ex}" cy="${ey}" rx="${r / 2}" ry="6" fill="${i % 2 ? C.verde : C.acc}" transform="rotate(${r1(a)} ${ex} ${ey})"/>`;
  }
  return s + `<circle cx="${x}" cy="${y}" r="6" fill="${C.acc}"/>`;
}

guardar('camara-altura', 'guias/img/camara-altura', () => {
  const W = 860, H = 612 + pieAlto();
  let s = '';
  s += panel({ x: 16, y: 58, w: 504, h: 546, clave: t('DE COSTADO:', 'SIDE VIEW:'), titulo: t('el cono de la lente', 'the lens cone') });
  s += panel({ x: 532, y: 58, w: 312, h: 546, clave: t('DE ARRIBA:', 'FROM ABOVE:'), titulo: t('lo que entra en el cuadro', 'what fits in the frame') });

  // ---------- de costado: cámara, cono y plantas
  const cx = 210, lente = 158, h = 290, copa = lente + h, piso = 584, med = 0.52 * h;   // 1,04·h de ancho
  s += `<rect x="32" y="104" width="472" height="10" rx="3" fill="${C.surf2}" stroke="${C.claro}"/>`;
  s += `<path d="M${cx - med} ${copa} L${cx} ${lente} L${cx + med} ${copa} Z" fill="${C.infoSoft}"/>`;
  s += `<path d="M${cx - med} ${copa} L${cx} ${lente} L${cx + med} ${copa}" fill="none" stroke="${C.azul}" stroke-width="1.6" stroke-dasharray="6 4"/>`;
  for (const x of [cx - 100, cx, cx + 100]) s += planta(x, piso, copa, PLANTA.chica);
  s += `<path d="M${cx - med} ${copa}H${cx + med}" stroke="${C.azul}" stroke-width="4" stroke-linecap="round"/>`;
  s += `<rect x="32" y="${piso}" width="472" height="8" fill="${C.surf2}"/>`;
  // cámara colgada del techo, la lente mirando abajo
  s += `<rect x="${cx - 4}" y="114" width="8" height="10" fill="${C.gris}"/>`;
  s += sombra(`<rect x="${cx - 30}" y="122" width="60" height="22" rx="5" fill="${C.surf}" stroke="${C.borde}" stroke-width="1.2"/>`);
  s += `<rect x="${cx - 14}" y="144" width="28" height="7" rx="1.5" fill="${C.pizarra}"/><rect x="${cx - 10}" y="151" width="20" height="6" rx="1.5" fill="${C.ink}"/>`;
  s += `<ellipse cx="${cx}" cy="${lente - 1}" rx="7" ry="2.2" fill="${C.azul}"/><circle cx="${cx + 21}" cy="129" r="2.2" fill="${C.rojo}"/>`;
  s += texto(cx + 40, 136, t('Cámara,', 'Camera,'), { peso: 700 });
  s += texto(cx + 40, 154, t('lente de 66°', '66° lens'));
  // cotas
  s += cotaV(410, lente, copa);
  s += `<path d="M${cx + 12} ${lente}H402M${cx + med + 4} ${copa}H402" stroke="${C.acc}" stroke-width="1" stroke-dasharray="3 3"/>`;
  s += texto(424, 290, 'h', { tam: 22, peso: 700, color: C.acc });
  s += texto(424, 312, t('del lente', 'from the lens'), { color: C.acc });
  s += texto(424, 330, t('a las plantas', 'to the plants'), { color: C.acc });
  s += cotaH(cx - med, cx + med, copa - 30);
  s += `<rect x="${cx - 46}" y="${copa - 58}" width="92" height="20" rx="4" fill="${C.infoSoft}"/>`;
  s += texto(cx, copa - 43, t('≈ 1,04 · h', '≈ 1.04 · h'), { peso: 700, ancla: 'middle', color: C.acc });

  // ---------- de arriba: el rectángulo cubierto, 1,04·h × 0,78·h
  const rx = 556, ry = 208, rw = 190, rh = Math.round((rw * 0.78) / 1.04);
  s += `<rect x="${rx}" y="${ry}" width="${rw}" height="${rh}" fill="${C.surf}" stroke="${C.claro}"/>`;
  for (const f of [0.17, 0.5, 0.83]) s += plantaArriba(rx + f * rw, ry + rh / 2);
  s += `<rect x="${rx}" y="${ry}" width="${rw}" height="${rh}" fill="${C.infoSoft}" fill-opacity="0.25" stroke="${C.azul}" stroke-width="2" stroke-dasharray="6 4"/>`;
  s += cotaH(rx, rx + rw, ry - 18);
  s += texto(rx + rw / 2, ry - 28, t('≈ 1,04 · h', '≈ 1.04 · h'), { peso: 700, ancla: 'middle', color: C.acc });
  s += cotaV(rx + rw + 18, ry, ry + rh);
  s += texto(rx + rw + 8, ry + rh + 30, t('≈ 0,78 · h', '≈ 0.78 · h'), { peso: 700, ancla: 'middle', color: C.acc });
  s += texto(rx, ry + rh + 64, t('Ejemplo: a 1 m, ≈ 1,04 × 0,78 m', 'Example: at 1 m, ≈ 1.04 × 0.78 m'));
  s += nota({ x: 548, y: 452, w: 280, h: 76, lineas: [
    t('Lente común de 66°, en diagonal,', 'Common 66° lens, on the diagonal,'),
    t('con cuadro 4:3. Para otro ángulo,', '4:3 frame. For another angle,'),
    t('lo calcula la web del nodo.', "the node's web interface computes it.")] });

  s += pie({ ancho: W, alto: H, fuentes: t('Dónde va cada sensor › Cámara; README de la Cámara › Qué hace.',
    'Where each sensor goes › Camera; Camera README › What it does.') });
  return lienzo({ ancho: W, alto: H, titulo: t('La cámara: cuánto cubre según la altura', 'The camera: how much it covers by height'),
    alt: t('De costado, la cámara con lente de 66° a una distancia h de las plantas y su cono, que cubre ≈ 1,04 · h de ancho; visto de arriba, el cuadro de ≈ 1,04 · h por ≈ 0,78 · h',
      'Side view of the camera with a 66° lens at a distance h from the plants and its cone, which covers ≈ 1.04 · h wide; from above, the frame of ≈ 1.04 · h by ≈ 0.78 · h') }, s);
});
