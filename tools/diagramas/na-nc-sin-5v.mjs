// Sin 5 V el relé suelta: en COM-NA la carga se apaga, en COM-NC (CH8) sigue andando. Estilo C.
// node tools/diagramas/na-nc-sin-5v.mjs
import { C, t, negrita, guardar, lienzo, pie, pieAlto, texto, panel, nota, bornera, bobina, cablePlano, sombra, sombraCable, ranuras } from './estilo.mjs';

// Calefactor: caja con rejilla; prendido no se dibuja (acá siempre está apagado).
function calefactor(x, y) {
  return sombra(`<rect x="${x}" y="${y}" width="86" height="62" rx="8" fill="${C.surf2}" stroke="${C.borde}"/>`) +
    ranuras(x + 12, y + 14, 4, 3, 16, 6, 9) + `<circle cx="${x + 74}" cy="${y + 14}" r="3.5" fill="${C.borde}"/>`;
}
// Ventilador andando: aro, aspas y líneas de movimiento.
function ventilador(cx, cy) {
  let s = sombra(`<circle cx="${cx}" cy="${cy}" r="31" fill="${C.surf}" stroke="${C.verde}" stroke-width="2.5"/>`);
  for (let i = 0; i < 4; i++) s += `<ellipse cx="${cx + 13}" cy="${cy}" rx="13" ry="6.5" fill="${C.verde}" fill-opacity=".85" transform="rotate(${i * 90 + 20} ${cx} ${cy}) rotate(25 ${cx + 13} ${cy})"/>`;
  s += `<circle cx="${cx}" cy="${cy}" r="5" fill="${C.verde}"/>`;
  s += `<path d="M${cx - 18} ${cy - 38}a38 38 0 0 1 36 0M${cx - 24} ${cy - 45}a46 46 0 0 1 48 0" fill="none" stroke="${C.verde}" stroke-width="2" stroke-linecap="round"/>`;
  return s;
}

// Un panel: relé suelto, bornera COM/NA/NC y la carga cableada a COM y al contacto que se usa.
function lado(x0, { clave, titulo, sub, usa, carga }) {
  const nc = usa === 'NC';
  const on = nc ? C.verde : C.line;                      // color del camino de la corriente
  const R = { COM: 158, NA: 194, NC: 230 };
  const WX = x0 + 20, WY = 116, WW = 200, WH = 146;      // ventana del relé
  const PX = x0 + 132, KX = x0 + 172, BXr = x0 + 236;    // pivote, contactos, bornera
  const PY = (R.NA + R.NC) / 2;
  let s = panel({ x: x0, y: 58, w: 388, h: 340, clave, titulo, sub });

  // relé: carcasa azul con una ventana
  s += sombra(`<rect x="${WX}" y="${WY}" width="${WW}" height="${WH}" rx="10" fill="${C.azul}"/>`);
  s += `<rect x="${WX + 8}" y="${WY + 8}" width="${WW - 16}" height="${WH - 16}" rx="6" fill="${C.surf}"/>`;
  s += bobina(x0 + 48, R.COM - 2, 5);
  s += texto(x0 + 60, WY + WH - 16, t('Sin 5 V', 'No 5 V'), { peso: 700, color: C.danger, ancla: 'middle' });
  // contactos: COM baja al pivote; la hoja suelta toca NC
  const lin = (d, col, w = 2) => `<path d="${d}" fill="none" stroke="${col}" stroke-width="${w}" stroke-linecap="round" stroke-linejoin="round"/>`;
  s += lin(`M${BXr} ${R.COM}H${PX}V${PY}`, on);
  s += lin(`M${BXr} ${R.NA}H${KX}`, C.line);
  s += lin(`M${BXr} ${R.NC}H${KX}`, nc ? on : C.line);
  s += lin(`M${PX} ${PY}L${KX} ${R.NC}`, nc ? on : C.muted, 3);
  s += `<path d="M${x0 + 67} ${PY + 5}H${PX + 12}" stroke="${C.line}" stroke-width="1.5" stroke-dasharray="4 3"/>`;
  s += `<circle cx="${PX}" cy="${PY}" r="4" fill="${nc ? on : C.muted}"/>`;
  for (const k of ['NA', 'NC']) s += `<circle cx="${KX}" cy="${R[k]}" r="3.8" fill="#fff" stroke="${k === 'NC' && nc ? on : C.muted}" stroke-width="1.8"/>`;
  s += texto(BXr - 44, R.COM - 7, 'COM', { tam: 13, peso: 600, ancla: 'middle' });
  s += texto(BXr - 44, R.NA - 7, t('NA', 'NO'), { tam: 13, peso: 600, ancla: 'middle' });
  s += texto(BXr - 44, R.NC - 7, 'NC', { tam: 13, peso: 600, ancla: 'middle' });

  // carga, cableada a COM y al contacto usado
  const b = bornera({ x: BXr, y: R.COM, n: 3, paso: R.NA - R.COM, dir: 'v', celda: [22, 20], color: C.azul });
  const LX = x0 + 286, LY = 214;
  const yU = R[usa];
  const colC = nc ? 'verde' : 'gris';
  let cab = cablePlano(`M${x0 + 362} 108V${R.COM}H${BXr}`, colC, 4);                    // fase, a COM
  cab += cablePlano(`M${BXr} ${yU}H${x0 + 266}V${LY + 31}H${LX}`, colC, 4);            // contacto → carga
  cab += cablePlano(`M${LX + 76} ${LY + 31}H${x0 + 362}V${308}`, colC, 4);             // carga → neutro
  s += b.fondo + sombraCable(cab) + b.frente;
  s += nc ? ventilador(LX + 38, LY + 31) : calefactor(LX - 5, LY);
  s += texto(x0 + 356, 102, t('Fase', 'Live'), { color: C.muted, ancla: 'end' });
  s += texto(x0 + 356, 322, t('Neutro', 'Neutral'), { color: C.muted, ancla: 'end' });
  s += texto(x0 + 20, 292, carga, { tam: 15, peso: 700 });
  s += texto(x0 + 20, 312, nc ? t('Sigue andando', 'Keeps running') : t('Se apaga', 'Turns off'), { tam: 15, peso: 700, color: nc ? C.verde : C.danger });
  return s;
}

guardar('na-nc-sin-5v', 'Nodos/Potencia/diagramas/na-nc-sin-5v', () => {
  const W = 820, H = 410 + pieAlto();
  let s = '';
  s += lado(16, {
    clave: 'CH1-CH7:', titulo: t('En COM-NA', 'On COM-NO'), sub: t('(con el devkit, también CH9-CH12)', '(with the devkit, also CH9-CH12)'),
    usa: 'NA', carga: t('Un calefactor', 'A heater'),
  });
  s += lado(416, { clave: 'CH8:', titulo: t('En COM-NC', 'On COM-NC'), usa: 'NC', carga: t('La ventilación', 'Ventilation') });
  s += nota({ x: 32, y: 330, w: 356, h: 56, lineas: [
    t('Un calefactor prendido sin control', 'A heater left on without control'),
    t('es peor que uno apagado.', 'is worse than one that is off.')] });
  s += nota({ x: 432, y: 330, w: 356, h: 56, lineas: [
    t('Para lo que tiene que seguir andando', 'For what must keep running'),
    t('aunque el nodo se caiga.', 'even if the node goes down.')] });
  s += pie({
    ancho: W, alto: H,
    fuentes: t('Web de la Potencia; README de Potencia, «Qué pasa ante fallas».', 'Power node web page; Power node README, "What happens on failures".'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('Sin 5 V, el relé suelta: qué pasa con la carga', 'Without 5 V the relay releases: what happens to the load'),
    alt: t('Sin 5 V el relé suelta: en COM-NA la carga se apaga y en COM-NC, la de CH8, sigue andando',
      'Without 5 V the relay releases: on COM-NO the load turns off, and on COM-NC, CH8, it keeps running'),
  }, s);
});
