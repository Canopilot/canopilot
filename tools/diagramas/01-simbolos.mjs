// Los símbolos de los esquemas de Canopilot: unión, cruce, GND, rótulo, resistencia, capacitor con + y placa.
// Estilo B (esquema). node tools/diagramas/01-simbolos.mjs
import { C, RED, t, guardar, lienzo, pie, pieAlto, texto, bloque, cable, punto, tierra, rotulo } from './estilo.mjs';
import { resistenciaH } from './piezas-esquema.mjs';

// Capacitor con + en horizontal: placas en cx ± 5. No está en estilo.mjs.
const capacitor = (cx, cy, h = 30) =>
  cable(`M${cx - 5} ${cy - h / 2}v${h}M${cx + 5} ${cy - h / 2}v${h}`, C.muted, 2.6) + '\n' +
  cable(`M${cx - 22} ${cy - h / 2 + 2}h10M${cx - 17} ${cy - h / 2 - 3}v10`, C.muted, 1.8);

guardar('01-simbolos', 'aprender/img/01-simbolos', () => {
  const W = 780, X0 = 25, CW = 172, GAP = 14, CH = 164;
  const F1 = 66, F2 = F1 + CH + GAP;           // arriba de cada fila
  const notas = [[t('El color no es eléctrico: sólo ayuda a seguir un cable con la vista.',
    'Color is not electrical: it only helps you follow a wire with your eye.')]];
  const H = F2 + CH + 18 + pieAlto(notas);
  const col = (i) => X0 + i * (CW + GAP);
  let s = '';

  // Celda: fondo, símbolo centrado en (cx, cy) y dos renglones abajo.
  const celda = (x, y, w, nombre, que, dibujo) => {
    s += `<rect x="${x}" y="${y}" width="${w}" height="${CH}" rx="12" fill="${C.bg}"/>\n`;
    s += dibujo(x + w / 2, y + 62) + '\n';
    s += texto(x + w / 2, y + CH - 34, nombre, { tam: 15, peso: 700, ancla: 'middle' }) + '\n';
    s += texto(x + w / 2, y + CH - 14, que, { tam: 13, color: C.muted, ancla: 'middle' }) + '\n';
  };

  celda(col(0), F1, CW, t('Con punto', 'With a dot'), t('Se unen', 'They join'), (cx, cy) =>
    cable(`M${cx - 56} ${cy}h112M${cx} ${cy - 40}v80`, RED.sig) + punto(cx, cy, RED.sig, 5));
  celda(col(1), F1, CW, t('Sin punto', 'No dot'), t('No se tocan', 'They do not touch'), (cx, cy) =>
    cable(`M${cx - 56} ${cy}h112`, RED.sig) + cable(`M${cx} ${cy - 40}v80`, RED.scl));
  celda(col(2), F1, CW, 'GND', t('El negativo común', 'The common negative'), (cx, cy) =>
    cable(`M${cx} ${cy - 40}v52`, RED.gnd) + tierra(cx, cy + 12));
  celda(col(3), F1, CW, t('Rótulo', 'Label'), t('Mismo nombre: unidos', 'Same name: joined'), (cx, cy) =>
    cable(`M${cx - 46} ${cy - 22}h46M${cx - 46} ${cy + 22}h46`, RED.v3) +
    rotulo(cx, cy - 22, '3V3', RED.v3, 46, 'izq') + rotulo(cx, cy + 22, '3V3', RED.v3, 46, 'izq'));

  celda(col(0), F2, CW, t('Resistencia', 'Resistor'), t('Con su valor', 'With its value'), (cx, cy) =>
    cable(`M${cx - 66} ${cy + 6}h38M${cx + 28} ${cy + 6}h38`, RED.gnd) + resistenciaH(cx - 28, cy + 6) +
    texto(cx, cy - 16, '10 kΩ', { tam: 15, peso: 600, ancla: 'middle' }));
  celda(col(1), F2, CW, t('Capacitor con +', 'Capacitor with +'), t('Tiene polaridad', 'It has polarity'), (cx, cy) =>
    cable(`M${cx - 66} ${cy + 6}h61M${cx + 5} ${cy + 6}h61`, RED.gnd) + capacitor(cx, cy + 6) +
    texto(cx + 14, cy - 18, '1000 µF', { tam: 15, peso: 600 }));

  // Placa o módulo: ocupa dos celdas, con un bloque de verdad y el texto al costado.
  const bx = col(2), bw = 2 * CW + GAP;
  s += `<rect x="${bx}" y="${F2}" width="${bw}" height="${CH}" rx="12" fill="${C.bg}"/>\n`;
  const B = bloque({
    x: bx + 18, y: F2 + 14, w: 150, h: CH - 28, tono: 'sensor', titulo: t('Sensor', 'Sensor'), sub: 'I²C',
    der: [['3V3', RED.v3, F2 + 86], ['SDA', RED.sda, F2 + 120]],
  });
  s += B.fondo + B.der.map((p) => cable(`M${p.x} ${p.y}h34`, p.col)).join('\n') + '\n' + B.frente;
  const tx = bx + 218;
  s += texto(tx, F2 + 62, t('Placa o módulo', 'Board or module'), { tam: 15, peso: 700 }) + '\n';
  s += texto(tx, F2 + 86, t('El nombre de cada', 'The name of each'), { tam: 13, color: C.muted }) + '\n';
  s += texto(tx, F2 + 104, t('pin va adentro', 'pin goes inside'), { tam: 13, color: C.muted }) + '\n';

  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('Los esquemas de los nodos (Nodos/…/diagramas).', 'The node schematics (Nodos/…/diagramas).'),
  });
  return lienzo({ ancho: W, alto: H, titulo: t('Los símbolos de nuestros esquemas', 'The symbols in our schematics') }, s);
});
