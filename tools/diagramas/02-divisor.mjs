// El divisor del riel de 5 V de un Clima: 10 kΩ y 10 kΩ de VIN a GND, el medio en GPIO35. Estilo B (esquema).
// node tools/diagramas/02-divisor.mjs
import { C, RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto, tierra } from './estilo.mjs';
import { resistenciaV } from './piezas-esquema.mjs';


guardar('02-divisor', 'aprender/img/02-divisor', () => {
  const W = 760;
  const RV = 170, RM = 260, RG = 350;          // filas: VIN, medio (GPIO35), GND
  const X = 210, L = 52;                        // columna del divisor; largo de cada resistencia
  const notas = [[
    t('Dos resistencias iguales en serie: por las dos pasa la misma corriente y en el medio queda la mitad.',
      'Two equal resistors in series: the same current flows through both, and you get half in the middle.'),
    t('El nodo mide ese punto y publica «Riel 5V».', 'The node measures that point and publishes “Riel 5V”.'),
  ]];
  const H = 410 + pieAlto(notas);

  const E = bloque({
    x: 500, y: 96, w: 210, h: 272, tono: 'esp', titulo: 'ESP32 WROOM-32', sub: '(devkit)',
    izq: [['VIN', RED.v5, RV], ['GPIO35', RED.sig, RM], ['GND', RED.gnd, RG]],
  });
  const [VIN, G35, GND] = E.izq;
  const r1 = (RV + RM) / 2 - L / 2, r2 = (RM + RG) / 2 - L / 2;
  let s = E.fondo;

  // Cables: VIN → R1 → medio → R2 → GND
  s += cable(`M${VIN.x} ${RV}H${X}V${r1}`, RED.v5) + '\n';
  s += resistenciaV(X, r1, L) + '\n';
  s += cable(`M${X} ${r1 + L}V${r2}M${X} ${RM}H${G35.x}`, RED.sig) + '\n';
  s += resistenciaV(X, r2, L) + '\n';
  s += cable(`M${X} ${r2 + L}V${RG}H${GND.x}`, RED.gnd) + '\n';
  s += cable(`M${X} ${RG}v18`, RED.gnd) + '\n' + tierra(X, RG + 18) + '\n';
  s += punto(X, RM, RED.sig, 4) + '\n' + punto(X, RG, RED.gnd, 4) + '\n';
  s += E.frente;

  // Valores
  for (const y of [r1, r2]) s += texto(X + 18, y + L / 2 + 5, '10 kΩ · 1 %', { tam: 14, peso: 600 }) + '\n';
  s += texto(X + 70, RM - 12, t('2,5 V: la mitad', '2.5 V: half'), { tam: 15, peso: 700, color: RED.sig }) + '\n';

  // Corriente: una flecha al costado de la columna
  const FX = X - 46;
  s += cable(`M${FX} ${RV + 22}V${RG - 30}`, C.muted, 1.8) + '\n';
  s += `<path d="M${FX - 6} ${RG - 34}L${FX} ${RG - 22}L${FX + 6} ${RG - 34}Z" fill="${C.muted}"/>\n`;
  s += texto(FX - 12, RM - 4, t('0,25 mA', '0.25 mA'), { tam: 14, peso: 700, ancla: 'end' }) + '\n';
  s += texto(FX - 12, RM + 15, '5 V ÷ 20 kΩ', { tam: 13, color: C.muted, ancla: 'end' }) + '\n';

  s += leyenda([[RED.v5, '+5 V'], [RED.sig, t('Señal', 'Signal')], [RED.gnd, 'GND']], { ancho: W, cols: 3, colW: 84, ultima: 44 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Clima, «Medición del riel de 5 V».', 'Climate sensor PINOUT, “Measuring the 5 V rail”.'),
  });
  return lienzo({ ancho: W, alto: H, titulo: t('Divisor de tensión: el riel de 5 V de Clima', "Voltage divider: the Climate sensor's 5 V rail") }, s);
});
