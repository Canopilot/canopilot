// El devkit al grabar: PC → cable USB de datos → chip puente → ESP32, dónde están BOOT, EN, VIN y 3V3, y el modo
// descarga. Estilo C (ilustración plana). node tools/diagramas/10-devkit.mjs
import { C, t, negrita, guardar, lienzo, pie, texto, nota, devkit, cablePlano, sombra, sombraCable, flecha } from './estilo.mjs';

// Punta de flecha en (x, y) mirando a `ang` grados (0 = derecha).
// Línea de llamada fina de una pieza a su rótulo.
const llamada = (d) => `<path d="${d}" fill="none" stroke="${C.muted}" stroke-width="1.2" stroke-linejoin="round"/>`;
// Anilla un botón como marcar() anilla los pines: halo blanco y aro de color.
const anillo = (p, r, col) => `<circle cx="${p.x}" cy="${p.y}" r="${r}" fill="none" stroke="${C.surf}" stroke-width="4.5"/>` +
  `<circle cx="${p.x}" cy="${p.y}" r="${r}" fill="none" stroke="${col}" stroke-width="2.4"/>`;

guardar('10-devkit', 'aprender/img/10-devkit', () => {
  const W = 880, H = 496;
  let s = '';

  // PC: notebook de frente
  s += sombra(`<rect x="32" y="140" width="128" height="86" rx="6" fill="${C.pizarra}"/>`);
  s += `<rect x="39" y="147" width="114" height="70" rx="3" fill="${C.noche}"/>`;
  for (const [y, w] of [[158, 70], [170, 92], [182, 54], [194, 80]]) s += `<rect x="48" y="${y}" width="${w}" height="5" rx="2.5" fill="${C.azul}" fill-opacity=".35"/>`;
  s += sombra(`<path d="M22 226H170L180 242H12Z" fill="${C.claro}" stroke="${C.borde}" stroke-width="1.2" stroke-linejoin="round"/>`);
  s += `<rect x="168" y="230" width="8" height="5" rx="1" fill="${C.ink}"/>`;
  s += texto(96, 266, 'PC', { tam: 14, peso: 700, ancla: 'middle' });
  s += texto(96, 285, t('Windows necesita', 'Windows needs'), { tam: 13, ancla: 'middle', color: C.muted });
  s += texto(96, 303, t('el driver del chip', "the chip's driver"), { tam: 13, ancla: 'middle', color: C.muted });

  // Devkit acostado: USB a la izquierda
  const D = devkit(310, 124, { rot: 90, marcar: { VIN: C.rojo, '3V3': C.naranja } });
  s += sombra(D.svg);
  s += anillo(D.en, 13, C.naranja) + anillo(D.boot, 13, C.naranja);

  // Cable USB de datos con su ficha
  const u = D.usb;                               // centro del conector de la placa
  s += sombraCable(cablePlano(`M176 233C214 233 226 ${u.y} 262 ${u.y}`, 'negro', 6));
  s += sombra(`<rect x="258" y="${u.y - 14}" width="26" height="28" rx="5" fill="${C.pizarra}"/>`);
  s += `<rect x="283" y="${u.y - 9}" width="${u.x - 6 - 283}" height="18" rx="2" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += texto(222, 186, t('Cable USB de datos', 'USB data cable'), { tam: 13, peso: 600, ancla: 'middle' });
  s += texto(276, u.y + 38, 'USB', { tam: 13, peso: 700, ancla: 'middle' });

  // Por dónde pasa: USB → chip puente → ESP32
  const ch = D.puente, mo = D.modulo;
  s += `<path d="M${u.x + 18} ${u.y}H${ch.x - 16}M${ch.x + 16} ${u.y}H${mo.x - 62}" stroke="${C.dia}" stroke-width="2.4" stroke-dasharray="5 4"/>`;
  s += flecha(ch.x - 18, u.y, 0, C.dia) + flecha(mo.x - 62, u.y, 0, C.dia);

  // Llamadas: arriba EN y VIN, abajo BOOT, 3V3 y el chip
  const en = D.en, boot = D.boot, vin = D.pin('VIN'), v33 = D.pin('3V3');
  s += llamada(`M${en.x} ${en.y - 14}V100H${en.x - 5}`) + texto(en.x - 9, 104, 'EN (RESET)', { tam: 13, peso: 700, ancla: 'end' });
  s += llamada(`M${vin.x} ${vin.y - 8}V100H${vin.x + 6}`) + texto(vin.x + 10, 104, 'VIN (5 V)', { tam: 13, peso: 700, color: C.rojo });
  s += llamada(`M${boot.x} ${boot.y + 14}V314H${boot.x - 5}`) + texto(boot.x - 9, 318, 'BOOT', { tam: 13, peso: 700, ancla: 'end' });
  s += llamada(`M${v33.x} ${v33.y + 8}V314H${v33.x + 6}`) + texto(v33.x + 10, 318, '3V3', { tam: 13, peso: 700, color: C.naranja });
  const xc = ch.x + 9;                           // pasa entre dos pines de la tira de abajo
  s += llamada(`M${xc} ${ch.y + 12}V336H${xc + 13}`);
  s += texto(xc + 17, 340, t('Chip puente USB-serie', 'USB-to-serial bridge chip'), { tam: 13, peso: 700 });
  s += texto(xc + 17, 358, t('CP2102, CH340 u otros', 'CP2102, CH340 or others'), { tam: 13, color: C.muted });

  // Modo descarga
  const bx = 652, by = 124, bw = 214;
  s += `<rect x="${bx}" y="${by}" width="${bw}" height="190" rx="12" fill="${C.bg}" stroke="${C.claro}"/>`;
  s += texto(bx + 16, by + 26, t('Modo descarga', 'Download mode'), { tam: 14, peso: 700 });
  s += texto(bx + 16, by + 47, t('Si tu placa no entra sola:', "If it doesn't enter alone:"), { tam: 13, color: C.muted });
  [[t('Mantené BOOT apretado', 'Hold BOOT'), 74], [t('Y apretá EN una vez', 'And press EN once'), 100]].forEach(([txt, dy], i) => {
    s += `<circle cx="${bx + 25}" cy="${by + dy - 4.5}" r="9" fill="${C.naranja}"/>`;
    s += texto(bx + 25, by + dy, String(i + 1), { tam: 12, peso: 700, color: C.surf, ancla: 'middle' });
    s += texto(bx + 42, by + dy, txt, { tam: 13, peso: 600 });
  });
  s += `<path d="M${bx + 16} ${by + 118}H${bx + bw - 16}" stroke="${C.claro}"/>`;
  s += texto(bx + 16, by + 140, negrita(t('Placas de referencia:', 'Reference boards:')), { tam: 13 });
  s += texto(bx + 16, by + 159, t('alcanza con BOOT apretado', 'holding BOOT is enough'), { tam: 13 });
  s += texto(bx + 16, by + 178, t('mientras conecta.', 'while it connects.'), { tam: 13 });

  // Primera vez por USB; las siguientes por WiFi
  s += nota({ x: 24, y: 388, w: 404, h: 56, lineas: [negrita(t('La primera vez: por USB', 'The first time: over USB')),
    t('con este cable, en modo descarga', 'with this cable, in download mode')] });
  s += nota({ x: 452, y: 388, w: 404, h: 56, lineas: [negrita(t('Las siguientes: por WiFi (OTA)', 'After that: over WiFi (OTA)')),
    t('a la IP del nodo, sin cable', "to the node's IP, no cable")] });

  s += pie({ ancho: W, alto: H, fuentes: t('Lección 10 · Grabar y leer logs; Espressif, conexión serie.', 'Lesson 10 · Flashing and reading logs; Espressif, serial connection.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('El devkit al grabar', 'The devkit when flashing'),
    alt: t('La PC se conecta por un cable USB de datos al chip puente del devkit y de ahí al ESP32; BOOT y EN al lado del USB, VIN y 3V3 en las puntas de las tiras',
      "The PC connects over a USB data cable to the devkit's bridge chip and on to the ESP32; BOOT and EN next to the USB, VIN and 3V3 at the ends of the pin rows"),
  }, s);
});
