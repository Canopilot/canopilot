// El multímetro en tensión (paralelo) y en corriente (serie). Estilo C (ilustración plana). node tools/diagramas/04-multimetro.mjs
import {
  C, t, guardar, lienzo, pie, pieAlto, texto, panel, nota, fuente, caja, bornera, multimetro, punta, cablePlano, curva,
  sombraCable,
} from './estilo.mjs';

guardar('04-multimetro', 'aprender/img/04-multimetro', () => {
  const W = 900, H = 676 + pieAlto();
  let s = '';
  s += panel({ x: 16, y: 58, w: 428, h: 618, clave: t('Tensión:', 'Voltage:'), titulo: t('las puntas en paralelo', 'probes in parallel') });
  s += panel({ x: 456, y: 58, w: 428, h: 618, clave: t('Corriente:', 'Current:'), titulo: t('el circuito se abre', 'the circuit is opened'), sub: t('y el multímetro va en serie', 'and the multimeter goes in series') });

  // ===== izquierda: tensión =====
  {
    const fx = 40, fy = 112;
    s += fuente(fx, fy, { w: 196, h: 104, titulo: t('Fuente 5 V', '5 V supply'), ajuste: true });
    const b = bornera({ x: 92, y: fy + 85, n: 2, paso: 54, celda: [30, 22], etiquetas: [['+5 V', C.rojo], ['GND', C.ink]] });
    s += b.svg;
    const m = multimetro(282, 212, { lcd: t('5,1-5,2 V', '5.1-5.2 V'), modo: t('Modo V⎓', 'V⎓ mode'), sel: 2 });
    s += m.svg;
    const pR = punta(b.borne[0].x, fy + 87, 1, 'rojo'), pN = punta(b.borne[1].x, fy + 87, 1, 'negro');
    const yb = m.salida, V = m.borne.V, COM = m.borne.COM;
    s += sombraCable(
      cablePlano(curva(V.x, yb, pR.x, yb - 14, 96, 118) + ` L${pR.x} ${pR.y}`, 'rojo') +
      cablePlano(curva(COM.x, yb, pN.x, yb - 14, 62, 80) + ` L${pN.x} ${pN.y}`, 'negro') +
      pR.svg + pN.svg + m.ficha('COM', 'negro') + m.ficha('V', 'rojo'));
    s += nota({ x: 32, y: 586, w: 396, h: 56, lineas: [
      t('La fuente sigue andando: medís entre dos puntos,', 'The supply keeps running: you measure between two'),
      t('sin cortar nada. Negra en COM, roja en V.', 'points without cutting anything. Black in COM, red in V.')] });
  }

  // ===== derecha: corriente =====
  {
    const yP = 502, yG = 532;                  // cable de ida (abierto) y de vuelta
    const fx = 472, fy = 468, fw = 96, fh = 98;
    s += fuente(fx, fy, { w: fw, h: fh, titulo: t('Fuente', 'Supply'), compacta: true });
    const bF = bornera({ x: fx + fw - 17, y: yP, n: 2, paso: yG - yP, dir: 'v', trazos: [C.rojo, C.muted] });
    s += bF.fondo;
    const cx = 772, cw = 96;
    s += caja(cx, fy, cw, fh, 'blanco');
    s += texto(cx + 62, fy + 54, t('Carga', 'Load'), { tam: 14, peso: 700, ancla: 'middle' });
    const bC = bornera({ x: cx + 17, y: yP, n: 2, paso: yG - yP, dir: 'v', trazos: [C.rojo, C.muted] });
    s += bC.fondo;

    const tF = bF.borne[0].x, tC = bC.borne[0].x;
    const xa = 600, xb = 740;                  // dónde tocan las puntas
    s += sombraCable(
      cablePlano(`M${tF} ${yG} L${tC} ${yG}`, 'negro', 4) +
      cablePlano(`M${tF} ${yP} L${xa - 8} ${yP}`, 'rojo', 4) +
      cablePlano(`M${xb + 8} ${yP} L${tC} ${yP}`, 'rojo', 4));
    for (const x of [xa, xb]) s += `<line x1="${x - 8}" y1="${yP}" x2="${x + 8}" y2="${yP}" stroke="${C.naranja}" stroke-width="2.6" stroke-linecap="round"/>`;
    s += bF.frente + bC.frente;

    const m = multimetro(620, 122, { modo: t('Modo A⎓', 'A⎓ mode'), sel: 4 });
    s += m.svg;
    const pR = punta(xa, yP - 2.5, -1, 'rojo'), pN = punta(xb, yP - 2.5, -1, 'negro');
    const yb = m.salida, A = m.borne.A, COM = m.borne.COM;
    s += sombraCable(
      cablePlano(curva(A.x, yb, pR.x, pR.y, 26, -26), 'rojo') +
      cablePlano(curva(COM.x, yb, pN.x, pN.y, 26, -26), 'negro') +
      pR.svg + pN.svg + m.ficha('A', 'rojo') + m.ficha('COM', 'negro'));

    s += nota({ x: 472, y: 586, w: 396, h: 56, tipo: 'peligro', lineas: [
      t('En modo corriente, nunca en paralelo:', 'In current mode, never in parallel:'),
      t('es un corto y se quema el fusible del multímetro.', "it is a short and it blows the multimeter's fuse.")] });
    s += texto(476, 662, t('Después, la punta roja vuelve a V.', 'Afterwards, move the red probe back to V.'));
  }

  s += pie({
    ancho: W, alto: H,
    fuentes: t('Lección 04 · Multímetro; Randolph College. Los 5,1-5,2 V son la fuente central ajustada (HARDWARE §3).',
      'Lesson 04 · Multimeter; Randolph College. The 5.1-5.2 V is the central supply, adjusted (HARDWARE §3).'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('El multímetro: tensión en paralelo, corriente en serie', 'The multimeter: voltage in parallel, current in series'),
    alt: t('Cómo se conecta el multímetro', 'How to connect the multimeter'),
  }, s);
});
