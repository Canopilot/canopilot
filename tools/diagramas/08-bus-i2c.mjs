// Bus I²C de Clima: SDA en GPIO21, SCL en GPIO22, pull-ups de 4,7 kΩ a 3V3 y tres sensores con su dirección.
// Estilo B (esquema). node tools/diagramas/08-bus-i2c.mjs
import { RED, t, guardar, lienzo, pie, pieAlto, leyenda, texto, bloque, cable, punto, tierra, rotulo } from './estilo.mjs';
import { resistenciaV } from './piezas-esquema.mjs';


guardar('08-bus-i2c', 'aprender/img/08-bus-i2c', () => {
  const W = 880;
  const YS = 270, YC = 310;                     // las dos líneas del bus: SDA arriba, SCL abajo
  const XP = 172, RL = 46;                       // columna de los pull-ups; largo de la resistencia
  const SY = 90, SH = 112, SW = 194, PW = 38, PP = 44;  // sensores: arriba, alto, ancho; ancho y paso de sus pines
  const notas = [[
    t('Los chips sólo bajan SDA y SCL a GND; los pull-ups las suben a 3,3 V. Van sólo si ningún módulo los trae.',
      'The chips only pull SDA and SCL down to GND; the pull-ups bring them up to 3.3 V. Add them only if no module has them.'),
    t('Cada chip, una dirección: los dos SHT3x andan porque tienen ADDR distinto. Un cruce sin punto no es una unión.',
      'Each chip, one address: the two SHT3x work because their ADDR differs. A crossing without a dot is not a junction.'),
  ]];
  const H = 418 + pieAlto(notas);

  const E = bloque({
    x: 24, y: 194, w: 112, h: 150, tono: 'esp', titulo: 'ESP32', sub: '(devkit)',
    der: [['GPIO21', RED.sda, YS], ['GPIO22', RED.scl, YC]],
  });
  const sensores = [
    ['SHT3x', '0x44', t('ADDR a GND', 'ADDR to GND')],
    ['SHT3x', '0x45', t('ADDR a 3V3', 'ADDR to 3V3')],
    ['BH1750', '0x23', t('ADDR a GND', 'ADDR to GND')],
  ].map(([nom, dir, addr], i) => {
    const x = 248 + i * (SW + 12), p0 = x + 12 + PW / 2;
    return bloque({
      x, y: SY, w: SW, h: SH, tono: 'sensor', titulo: `${nom} · ${dir}`, sub: addr,
      abajo: [['VCC', RED.v3, p0, PW], ['GND', RED.gnd, p0 + PP, PW], ['SDA', RED.sda, p0 + 2 * PP, PW], ['SCL', RED.scl, p0 + 3 * PP, PW]],
    });
  });
  let s = E.fondo + sensores.map((b) => b.fondo).join('');

  // Bus: de los GPIO hasta la última bajada
  const fin = sensores.at(-1).abajo;
  s += cable(`M${E.der[0].x} ${YS}H${fin[2].x}`, RED.sda) + '\n';
  s += cable(`M${E.der[1].x} ${YC}H${fin[3].x}`, RED.scl) + '\n';

  // Bajadas de cada sensor: alimentación y bus (la de SCL cruza SDA sin punto)
  const yb = SY + SH, rot = [];
  for (const b of sensores) {
    const [vcc, gnd, sda, scl] = b.abajo;
    s += cable(`M${vcc.x} ${vcc.y}V${yb + 12}`, RED.v3) + '\n';
    rot.push(rotulo(vcc.x, yb + 23, '3V3', RED.v3, 40, 'centro'));
    s += cable(`M${gnd.x} ${gnd.y}V${yb + 14}`, RED.gnd) + '\n' + tierra(gnd.x, yb + 14) + '\n';
    s += cable(`M${sda.x} ${sda.y}V${YS}`, RED.sda) + '\n';
    s += cable(`M${scl.x} ${scl.y}V${YC}`, RED.scl) + '\n';
    if (b !== sensores.at(-1)) s += punto(sda.x, YS, RED.sda, 4) + '\n' + punto(scl.x, YC, RED.scl, 4) + '\n';
  }

  // Pull-ups: el de SDA sube a 3V3, el de SCL baja a 3V3
  const r1 = YS - 18 - RL, r2 = YC + 18;
  s += cable(`M${XP} ${YS}V${r1 + RL}`, RED.sda) + '\n' + cable(`M${XP} ${r1}V${r1 - 16}`, RED.v3) + '\n';
  s += cable(`M${XP} ${YC}V${r2}`, RED.scl) + '\n' + cable(`M${XP} ${r2 + RL}V${r2 + RL + 16}`, RED.v3) + '\n';
  s += resistenciaV(XP, r1, RL) + '\n' + resistenciaV(XP, r2, RL) + '\n';
  s += punto(XP, YS, RED.sda, 4) + '\n' + punto(XP, YC, RED.scl, 4) + '\n';

  s += E.frente + sensores.map((b) => b.frente).join('') + rot.join('\n') + '\n';
  s += rotulo(XP, r1 - 27, '3V3', RED.v3, 40, 'centro') + '\n';
  s += rotulo(XP, r2 + RL + 27, '3V3', RED.v3, 40, 'centro') + '\n';
  const k = t('4,7 kΩ', '4.7 kΩ');
  s += texto(XP + 16, r1 + RL / 2 + 5, k, { tam: 14, peso: 600 }) + '\n';
  s += texto(XP + 16, r2 + RL / 2 + 5, k, { tam: 14, peso: 600 }) + '\n';

  s += leyenda([[RED.sda, 'SDA'], [RED.scl, 'SCL'], [RED.v3, '3V3'], [RED.gnd, 'GND']], { ancho: W, colW: 84, ultima: 44 });
  s += pie({
    ancho: W, alto: H, notas,
    fuentes: t('PINOUT de Clima, «I²C · todos los sensores a 3V3».', 'Climate sensor PINOUT, “I²C · all sensors at 3V3”.'),
  });
  return lienzo({ ancho: W, alto: H, titulo: t('Bus I²C con sus pull-ups (Clima)', 'I²C bus with its pull-ups (Climate sensor)') }, s);
});
