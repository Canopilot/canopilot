// UART del sensor de CO₂ (MH-Z19 o S8) al ESP32: TX y RX cruzados. Estilo B (esquema). node tools/diagramas/08-uart.mjs
import { C, RED, t, negrita, guardar, lienzo, pie, leyenda, texto, nota, bloque, cable, flecha } from './estilo.mjs';

// Punta de flecha en (x, y) mirando a `ang` grados (0 = derecha).

guardar('08-uart', 'aprender/img/08-uart', () => {
  const W = 760, H = 548;
  const Y5 = 180, YG = 230, YA = 280, YB = 330;   // 5 V, GND y las dos líneas de datos
  const DE_SENSOR = RED.sig, DE_ESP = RED.aux;
  let s = '';

  const E = bloque({
    x: 40, y: 100, w: 220, h: 270, tono: 'esp', titulo: 'ESP32-WROOM-32', sub: '(devkit)',
    der: [['VIN', RED.v5, Y5], ['GND', RED.gnd, YG], ['GPIO32', DE_ESP, YA], ['GPIO33', DE_SENSOR, YB]],
  });
  const S = bloque({
    x: 500, y: 100, w: 220, h: 270, tono: 'sensor', titulo: t('MH-Z19B/C o S8', 'MH-Z19B/C or S8'), sub: t('Sensor de CO₂', 'CO₂ sensor'),
    izq: [['5 V', RED.v5, Y5], ['GND', RED.gnd, YG], ['TX', DE_SENSOR, YA], ['RX', DE_ESP, YB]],
  });
  s += E.fondo + S.fondo;
  // Qué hace cada GPIO del lado del ESP32
  s += texto(E.der[2].cx - 42, YA + 5, 'TX', { tam: 13, peso: 700, color: DE_ESP, ancla: 'end' }) + '\n';
  s += texto(E.der[3].cx - 42, YB + 5, 'RX', { tam: 13, peso: 700, color: DE_SENSOR, ancla: 'end' }) + '\n';

  // Alimentación: 5 V desde VIN y GND
  s += cable(`M${E.der[0].x} ${Y5}H${S.izq[0].x}`, RED.v5, 2.4) + '\n';
  s += cable(`M${E.der[1].x} ${YG}H${S.izq[1].x}`, RED.gnd, 2.4) + '\n';
  // Datos: se cruzan sin tocarse (sin punto)
  const xa = 330, xb = 430;
  s += cable(`M${E.der[2].x} ${YA}H${xa}L${xb} ${YB}H${S.izq[3].x}`, DE_ESP, 2.6) + '\n';
  s += cable(`M${S.izq[2].x} ${YA}H${xb}L${xa} ${YB}H${E.der[3].x}`, DE_SENSOR, 2.6) + '\n';
  s += flecha(300, YA, 0, DE_ESP) + flecha(470, YB, 0, DE_ESP) + flecha(462, YA, 180, DE_SENSOR) + flecha(292, YB, 180, DE_SENSOR) + '\n';
  s += texto(380, 262, t('9600 baudios', '9600 baud'), { tam: 13, peso: 600, ancla: 'middle' }) + '\n';
  s += texto(380, 360, t('El TX de uno va al RX del otro', "One's TX goes to the other's RX"), { tam: 13, ancla: 'middle' }) + '\n';

  s += E.frente + S.frente;

  s += nota({ x: 40, y: 398, w: 680, h: 56, tipo: 'peligro', lineas: [
    t('Medí el TX del sensor antes de conectarlo: nunca 5 V en un GPIO.', "Measure the sensor's TX before connecting it: never 5 V on a GPIO."),
    t('El sensor se alimenta con 5 V, pero sus líneas son de 3,3 V.', 'The sensor is powered from 5 V, but its lines are 3.3 V.')] }) + '\n';
  s += texto(40, 484, `${negrita(t('Con un ESP32-C3:', 'With an ESP32-C3:'))} ${t('el TX del sensor va a GPIO1 y su RX a GPIO0.', "the sensor's TX goes to GPIO1 and its RX to GPIO0.")}`, { tam: 13 }) + '\n';

  s += leyenda([[RED.v5, '+5 V'], [RED.gnd, 'GND'], [DE_SENSOR, 'Sensor → ESP32'], [DE_ESP, 'ESP32 → sensor']],
    { ancho: W, colW: 152, ultima: 122 });
  s += pie({ ancho: W, alto: H, fuentes: t('Lección 08 · Buses; Armar el Clima › Etapa 8; hoja del MH-Z19B (Winsen).',
    'Lesson 08 · Buses; Assembling the Climate sensor › Stage 8; MH-Z19B datasheet (Winsen).') });
  return lienzo({
    ancho: W, alto: H, titulo: t('UART: TX y RX se cruzan', 'UART: TX and RX cross'),
    alt: t('El TX del sensor de CO₂ va a GPIO33 y su RX a GPIO32, cruzados; el sensor se alimenta con 5 V desde VIN',
      "The CO₂ sensor's TX goes to GPIO33 and its RX to GPIO32, crossed; the sensor is powered from 5 V via VIN"),
  }, s);
});
