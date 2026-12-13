// El tablero de la Potencia por dentro: baja tensión arriba, 220 V abajo, y lo que queda a caballo. Estilo C.
// node tools/diagramas/tablero-zonas.mjs
import {
  C, t, guardar, lienzo, pie, pieAlto, texto, caja, bornera, devkit, led, ranuras, cablePlano, curva, sombra,
  sombraCable, llamada, oscurecer,
} from './estilo.mjs';

const escala = (x, y, k, svg) => `<g transform="translate(${x} ${y}) scale(${k})">${svg}</g>`;

// Prensacables en una pared: dir 'izq' (sale hacia la izquierda) o 'abajo'.
function prensacables(x, y, dir) {
  const v = dir === 'abajo';
  const r = (a, b, w, f, rx) => (v ? `<rect x="${x - w / 2}" y="${y + a}" width="${w}" height="${b}" rx="${rx}" fill="${f}"/>`
    : `<rect x="${x - a - b}" y="${y - w / 2}" width="${b}" height="${w}" rx="${rx}" fill="${f}"/>`);
  return r(0, 8, 24, C.gris, 2) + r(8, 9, 18, C.muted, 4);
}

// Módulo de relés visto de arriba, liviano (moduloReles a esta escala pesa ~30 KB): la tira de pines arriba, los relés
// en fila y una bornera COM-NA-NC por relé abajo. { svg, ancho, alto, pin: {x, y} de la tira, borne(c): {x, y} del COM }.
function modulo(x, y, n, nombre) {
  const P = 34, w = 16 + n * P, h = 118, osc = oscurecer(C.azul, 0.3);
  let s = `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="6" fill="${C.pizarra}"/>`;
  s += `<rect x="${x + 10}" y="${y + 5}" width="${(n + 2) * 8 + 2}" height="10" rx="2" fill="${C.ink}"/>`;
  for (let i = 0; i < n + 2; i++) s += `<rect x="${x + 13 + i * 8}" y="${y + 8}" width="4" height="4" fill="${C.borde}"/>`;
  s += `<rect x="${x + 22 + (n + 2) * 8}" y="${y + 5}" width="26" height="10" rx="2" fill="${C.ink}"/><rect x="${x + 25 + (n + 2) * 8}" y="${y + 6}" width="12" height="8" rx="1.5" fill="${C.muted}"/>`;
  s += `<text x="${x + w / 2}" y="${y + 32}" text-anchor="middle" font-size="13" font-weight="600" fill="#fff">${nombre}</text>`;
  const bornes = [];
  for (let c = 0; c < n; c++) {
    const cx = x + 8 + c * P + P / 2;
    s += `<rect x="${cx - 13}" y="${y + 40}" width="26" height="42" rx="3" fill="${C.azul}"/><rect x="${cx - 9}" y="${y + 46}" width="3" height="30" rx="1.5" fill="#fff" fill-opacity=".3"/>`;
    s += `<rect x="${cx - 15}" y="${y + 92}" width="30" height="18" rx="3" fill="${osc}"/>`;
    for (const d of [-9, 0, 9]) s += `<circle cx="${cx + d}" cy="${y + 101}" r="3.4" fill="url(#metal)"/>`;
    bornes.push({ x: cx - 9, y: y + 101 });
  }
  return { svg: s, ancho: w, alto: h, pin: { x: x + 13 + 2.5 * 8, y: y + 10 }, borne: (c) => bornes[c - 1] };
}

guardar('tablero-zonas', 'guias/img/tablero-zonas', () => {
  const W = 880, H = 528 + pieAlto();
  const BX = 176, BY = 62, BW = 680, BH = 410;       // caja
  const IX = BX + 14, IW = BW - 28;                   // fondo
  const Z1 = BY + 14, S1 = 246, S2 = 290, Z2 = BY + BH - 14;   // zonas y separación
  let s = '';

  // ===== caja y zonas =====
  s += caja(BX, BY, BW, BH);
  s += `<rect x="${IX}" y="${Z1}" width="${IW}" height="${S1 - Z1}" rx="8" fill="${C.infoSoft}" stroke="${C.azul}" stroke-opacity=".35"/>`;
  s += `<rect x="${IX}" y="${S2}" width="${IW}" height="${Z2 - S2}" rx="8" fill="${C.dangerSoft}" stroke="${C.rojo}" stroke-opacity=".35"/>`;
  s += `<rect x="${IX}" y="${S1 + 6}" width="${IW}" height="${S2 - S1 - 12}" fill="${C.surf2}"/>`;
  s += `<path d="M${IX} ${S1 + 6}h${IW}M${IX} ${S2 - 6}h${IW}" stroke="${C.line}" stroke-width="1.4" stroke-dasharray="6 4"/>`;
  s += texto(IX + 16, Z1 + 24, t('Baja tensión: 5 V y 3,3 V', 'Low voltage: 5 V and 3.3 V'), { tam: 14, peso: 700, color: C.info });
  s += texto(IX + 16, S2 + 24, '220 V', { tam: 14, peso: 700, color: C.danger });

  // ===== baja tensión =====
  const bt = bornera({ x: IX + 22, y: 124, n: 5, paso: 23, dir: 'v', celda: [20, 19] });
  s += bt.svg;
  ['5 V', 'GND', 'DIM+', 'DIM−', t('Puerta', 'Door')].forEach((l, i) => { s += texto(IX + 40, bt.borne[i].y + 4.5, l, { peso: 600 }); });
  const DX = 292, DY = 116;                           // ESP32, devkit a 1/2
  // capacitor de 1000 µF
  {
    const x = 470, y = 122;
    s += sombra(`<rect x="${x}" y="${y}" width="24" height="44" rx="5" fill="${C.azul}"/><rect x="${x + 15}" y="${y + 2}" width="6" height="40" rx="2" fill="#fff" fill-opacity=".35"/><ellipse cx="${x + 12}" cy="${y + 3}" rx="10" ry="3" fill="${C.borde}"/>`);
    s += `<path d="M${x + 7} ${y + 44}v10M${x + 17} ${y + 44}v10" stroke="${C.gris}" stroke-width="2"/>`;
    s += texto(x + 32, y + 30, '1000 µF', { peso: 600 });
  }
  // placa perforada: 2N2222 y resistencias
  {
    const x = 588, y = 120, w = 120, h = 80;
    let p = `<rect x="${x}" y="${y}" width="${w}" height="${h}" rx="4" fill="${C.dia}" stroke="${C.naranja}" stroke-opacity=".6"/>`;
    p += `<pattern id="agujeros" x="${x + 5}" y="${y + 5}" width="10" height="10" patternUnits="userSpaceOnUse"><circle cx="5" cy="5" r="1.6" fill="${C.borde}"/></pattern>`;
    p += `<rect x="${x + 5}" y="${y + 5}" width="${w - 10}" height="${h - 10}" fill="url(#agujeros)"/>`;
    p += `<path d="M${x + 24} ${y + 52}h20v-12a10 10 0 0 0 -20 0z" fill="${C.ink}"/>`;
    const res = (rx, ry, bandas) => `<path d="M${rx - 6} ${ry}h56" stroke="${C.gris}" stroke-width="2"/><rect x="${rx + 6}" y="${ry - 6}" width="32" height="12" rx="5" fill="${C.surf2}" stroke="${C.borde}"/>` +
      bandas.map((col, k) => `<rect x="${rx + 12 + k * 6}" y="${ry - 6}" width="3" height="12" fill="${col}"/>`).join('');
    p += res(x + 62, y + 30, [C.warn, C.ink, C.rojo]) + res(x + 62, y + 56, [C.warn, C.ink, C.naranja]);
    s += sombra(p);
    s += texto(x + w / 2, y - 10, t('Placa perforada', 'Perfboard'), { ancla: 'middle', peso: 600 });
  }

  // ===== a caballo de la separación: módulos y fuente =====
  const MY = 226;
  const m8 = modulo(280, MY, 8, t('Módulo de 8 relés', '8-relay module'));
  const m4 = modulo(586, MY, 4, t('Módulo de 4', '4-relay module'));
  // cables de baja tensión: del ESP32 a la tira de los IN, por arriba de los módulos
  s += sombraCable(
    cablePlano(curva(m8.pin.x, DY + 70, m8.pin.x, m8.pin.y, 20, -20), 'azul', 4) +
    cablePlano(`M${DX + 150} ${DY + 70} C${DX + 170} ${DY + 70} ${DX + 166} 214 ${DX + 196} 214 H${m4.pin.x - 14} Q${m4.pin.x} 214 ${m4.pin.x} ${m4.pin.y}`, 'azul', 4));
  s += sombra(escala(DX, DY, 0.5, devkit(0, 0, { rot: 90 }).svg));
  s += texto(DX + 82, DY + 104, t('ESP32 (devkit)', 'ESP32 (devkit)'), { ancla: 'middle', peso: 600 });
  s += sombra(m8.svg + m4.svg);
  // fuente central: 5 V arriba, 220 V abajo
  const FX = 748, FY = 214, FW = 90, FH = 138;
  {
    s += caja(FX, FY, FW, FH);
    s += texto(FX + FW / 2, FY + 56, t('Fuente', 'Central'), { ancla: 'middle', peso: 700 });
    s += texto(FX + FW / 2, FY + 74, t('central', 'supply'), { ancla: 'middle', peso: 700 });
    s += led(FX + 16, FY + 92) + ranuras(FX + 30, FY + 86, 2, 3, 10, 4, 8);
    s += bornera({ x: FX + 31, y: FY + 16, n: 2, paso: 28, celda: [20, 18] }).svg;
    s += bornera({ x: FX + 31, y: FY + FH - 16, n: 2, paso: 28, celda: [20, 18] }).svg;
    s += texto(FX + FW / 2, FY - 10, '5 V', { ancla: 'middle', peso: 700, color: C.info });
    s += texto(FX + FW / 2, FY + FH + 22, '220 V', { ancla: 'middle', peso: 700, color: C.danger });
  }

  // ===== 220 V =====
  const PX = IX + 18, PY = 374;                       // protecciones
  {
    let p = `<rect x="${PX}" y="${PY}" width="30" height="56" rx="3" fill="${C.surf}" stroke="${C.borde}"/><rect x="${PX + 9}" y="${PY + 16}" width="12" height="24" rx="2" fill="${C.ink}"/><rect x="${PX + 10.5}" y="${PY + 17.5}" width="9" height="10" rx="1.5" fill="${C.surf2}"/>`;
    for (const k of [0, 1]) {
      const fx = PX + 40 + k * 28;
      p += `<rect x="${fx}" y="${PY}" width="24" height="56" rx="3" fill="${C.surf2}" stroke="${C.borde}"/><rect x="${fx + 4}" y="${PY + 10}" width="16" height="36" rx="5" fill="${C.pizarra}"/>`;
    }
    s += sombra(p);
    s += texto(PX, PY - 10, t('Protecciones', 'Protection'), { peso: 600 });
  }
  // borneras de las cargas: tres cargas, fase-neutro-tierra
  const bx0 = 410, bp = 24, by = 412;
  const bc = bornera({ x: bx0, y: by, n: 9, paso: bp, celda: [20, 20] });
  const grupo = [0, 1, 2].map((g) => bc.borne[3 * g + 1].x);   // centro de cada carga
  let c220 = '';
  [m8.borne(2), m8.borne(6), m4.borne(3)].forEach((p, i) => { const d = bc.borne[3 * i]; c220 += cablePlano(curva(p.x, p.y, d.x, d.y, 34, -34), 'gris', 3); });
  for (const x of grupo) c220 += cablePlano(`M${x} ${by}V${BY + BH + 4}`, 'gris', 3);
  c220 += cablePlano(`M${PX + 15} ${PY + 56}V${BY + BH + 4}`, 'gris', 3);
  s += sombraCable(c220);
  s += bc.svg;
  s += texto(bx0 + 8 * bp + 24, by - 4, t('Borneras de las cargas:', 'Load terminals:'), { peso: 600 });
  s += texto(bx0 + 8 * bp + 24, by + 15, t('fase, neutro y tierra', 'live, neutral and earth'), { color: C.muted });

  // ===== entradas =====
  for (const y of [132, 168, 204]) s += prensacables(BX, y, 'izq');
  for (const x of [PX + 15, ...grupo]) s += prensacables(x, BY + BH, 'abajo');
  s += texto(24, 150, t('Baja tensión:', 'Low voltage:'), { peso: 700, color: C.info });
  s += texto(24, 169, t('5 V a los nodos,', '5 V to the nodes,'), { color: C.info });
  s += texto(24, 188, t('DIM y puerta', 'DIM and door'), { color: C.info });
  s += texto(PX - 2, BY + BH + 40, t('220 V: alimentación y cargas', '220 V: supply and loads'), { peso: 700, color: C.danger });
  // separación
  s += llamada(IX + 4, (S1 + S2) / 2, 156, (S1 + S2) / 2);
  s += texto(24, 258, t('Separación:', 'Separation:'), { peso: 700 });
  s += texto(24, 277, t('tabique, canal o', 'a divider, a duct'), { color: C.muted });
  s += texto(24, 296, t('espacio sin cables', 'or a cable-free gap'), { color: C.muted });

  s += pie({
    ancho: W, alto: H,
    fuentes: t('guía Armar el tablero, §2. Ubicación de ejemplo, no a escala.', 'Build the panel guide, §2. Example layout, not to scale.'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('El tablero por dentro: dos zonas que no se mezclan', 'Inside the panel: two zones that do not mix'),
    alt: t('Las dos zonas del tablero: baja tensión y 220 V, con los módulos a caballo y las entradas separadas',
      'The two zones of the panel: low voltage and 220 V, with the modules straddling them and the inputs kept apart'),
  }, s);
});
