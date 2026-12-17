// Mapa del sistema: master, router, nodos, fuente central, celu y Telegram; quién habla con quién. Estilo C.
// node tools/diagramas/mapa-del-sistema.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto, fuente, caja, leyenda } from './estilo.mjs';
import { tarjeta, enlace } from './pictogramas.mjs';

// Punta de flecha llena en (x, y) mirando hacia ang (grados; 0 = derecha, 90 = abajo).
const flecha = (x, y, ang, col = C.gris) =>
  `<path d="M0 0L-10 -5.5L-10 5.5Z" fill="${col}" transform="translate(${x} ${y}) rotate(${ang})"/>`;

guardar('mapa-del-sistema', 'guias/img/mapa-del-sistema', () => {
  const W = 720, H = 470 + pieAlto();
  const yF = 146, hF = 64, cyF = yF + hF / 2;             // fila del master, el router y el celu
  const yN = 258, hN = 78, wN = 124, paso = 137;          // fila de los nodos
  const cx = (i) => 24 + i * paso + wN / 2;
  const yWifi = 236, y5 = 356, yFte = 378;
  // Los de la fuente central primero; el Aire, con su fuente USB, al final. La central va en la caja de la Potencia.
  const nodos = [['termometro', 'Clima', 'Climate'], ['rayo', 'Potencia', 'Power'], ['gota', 'Riego', 'Irrigation'],
    ['camara', 'Cámara', 'Camera'], ['copo', 'Aire', 'Air']];
  let s = '';

  // enlaces primero, las tarjetas arriba
  s += enlace(`M224 ${cyF}H264M456 ${cyF}H496`);
  s += enlace(`M360 ${yF + hF}V${yWifi}M${cx(0)} ${yWifi}H${cx(4)}` + [0, 1, 2, 3, 4].map((i) => `M${cx(i)} ${yWifi}V${yN}`).join(''));
  s += enlace(`M${cx(1)} ${yFte}V${yN + hN}M${cx(0)} ${y5}H${cx(3)}` + [0, 2, 3].map((i) => `M${cx(i)} ${y5}V${yN + hN}`).join(''), 'v5');
  s += `<circle cx="${cx(1)}" cy="${y5}" r="4" fill="${C.rojo}"/>`;
  s += enlace(`M${cx(4)} ${yFte}V${yN + hN}`, 'v5');
  s += enlace(`M124 ${yF}V101Q124 91 134 91H486`, 'aviso') + flecha(496, 91, 0);
  s += enlace(`M596 116V${yF - 10}`, 'aviso') + flecha(596, yF, 90);

  s += tarjeta(496, 66, 200, 50, 'avion', 'Telegram');
  s += tarjeta(24, yF, 200, hF, 'pc', 'Master', [t('PC, Pi o ESP32-S3', 'PC, Pi or ESP32-S3')]);
  s += tarjeta(264, yF, 192, hF, 'router', 'Router', [t('WiFi 2,4 GHz', 'WiFi 2.4 GHz')]);
  s += tarjeta(496, yF, 200, hF, 'celu', t('Celular', 'Phone'), [t('Web :8080/cp/', 'Web :8080/cp/')]);
  nodos.forEach(([k, es, en], i) => { s += tarjeta(24 + i * paso, yN, wN, hN, k, t(es, en), [], { vertical: true }); });
  s += fuente(cx(1) - 120, yFte, { w: 240, h: 60, titulo: t('Fuente central 5 V', 'Central 5 V supply') });
  s += texto(cx(1), yFte + 80, t('En la caja de la Potencia', "In the Power node's box"), { color: C.muted, ancla: 'middle' });
  s += caja(cx(4) - 55, yFte, 110, 40) + texto(cx(4), yFte + 25, t('Fuente USB', 'USB supply'), { peso: 600, ancla: 'middle' });

  s += leyenda([[C.azul, t('Datos', 'Data')], [C.rojo, '5 V'], [C.gris, t('Avisos', 'Warnings'), true]], { ancho: W, cols: 3, colW: 66, ultima: 84 });
  s += pie({ ancho: W, alto: H, fuentes: t('Instalar Canopilot › Antes de empezar; README de cada nodo; HARDWARE §3.', 'Installing Canopilot › Before you start; each node README; HARDWARE §3.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Canopilot: quién habla con quién', 'Canopilot: who talks to whom'),
    alt: t('El master, el celular y los nodos se hablan por el router WiFi de 2,4 GHz; el master manda los avisos por Telegram al celular; la fuente central, en la caja de la Potencia, da 5 V a Clima, Riego y Cámara, y el Aire va con su fuente USB',
      "The master, the phone and the nodes talk through the 2.4 GHz WiFi router; the master sends warnings to the phone over Telegram; the central supply, in the Power node's box, gives 5 V to the Climate sensor, the Irrigation node and the Camera node, and the Air node has its own USB supply"),
  }, s);
});
