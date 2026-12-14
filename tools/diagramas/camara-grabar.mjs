// Grabar la Cámara AI-Thinker: encajada en la base ESP32-CAM-MB, que trae el USB, con un cable USB de datos a la PC.
// Estilo C (ilustración plana). Datos: guias/armar-la-camara.md (Etapa 1) y Nodos/Camara/README.md (Grabar).
// No se dibujan botones ni pines: las guías no dan su ubicación. node tools/diagramas/camara-grabar.mjs
import { C, t, negrita, guardar, lienzo, pie, pieAlto, texto, nota, cablePlano, sombra, sombraCable, llamada } from './estilo.mjs';

// Tira de zócalos hembra de n agujeros, horizontal desde (x, y).
function zocalo(x, y, n, paso = 15) {
  let s = `<rect x="${x}" y="${y}" width="${n * paso + 4}" height="14" rx="2" fill="${C.ink}"/>`;
  for (let i = 0; i < n; i++) s += `<rect x="${x + 6 + i * paso}" y="${y + 4}" width="6" height="6" rx="1" fill="${C.pizarra}"/>`;
  return s;
}

guardar('camara-grabar', 'guias/img/camara-grabar', () => {
  const W = 840;
  const BX = 340, BY = 146, BW = 290, BH = 156;             // base ESP32-CAM-MB
  const KX = BX + 34, KY = BY + 26, KW = 226, KH = 104;      // ESP32-CAM encajada arriba
  const UY = BY + BH / 2;                                    // altura del USB de la base
  const notas = [
    [t('Un cable que sólo carga no graba: la PC no ve ningún puerto.', 'A charge-only cable will not flash: the PC sees no port.')],
    [t('En la sala, la AI-Thinker va sin la base.', 'In the room, the AI-Thinker goes without the base.')],
    [t('Las otras placas traen USB: el cable va directo a la placa.', 'The other boards have USB: the cable goes straight to the board.')],
  ];
  const H = 470 + pieAlto(notas);
  let s = '';

  // PC: notebook de frente (como en 10-devkit)
  s += sombra(`<rect x="32" y="140" width="128" height="86" rx="6" fill="${C.pizarra}"/>`);
  s += `<rect x="39" y="147" width="114" height="70" rx="3" fill="${C.noche}"/>`;
  for (const [y, w] of [[158, 70], [170, 92], [182, 54], [194, 80]]) s += `<rect x="48" y="${y}" width="${w}" height="5" rx="2.5" fill="${C.azul}" fill-opacity=".35"/>`;
  s += sombra(`<path d="M22 226H170L180 242H12Z" fill="${C.claro}" stroke="${C.borde}" stroke-width="1.2" stroke-linejoin="round"/>`);
  s += `<rect x="168" y="230" width="8" height="5" rx="1" fill="${C.ink}"/>`;
  s += texto(96, 266, 'PC', { tam: 14, peso: 700, ancla: 'middle' });
  s += texto(96, 285, t('con ESPHome', 'with ESPHome'), { tam: 13, ancla: 'middle', color: C.muted });

  // Base: placa con el USB a la izquierda y dos tiras de zócalos donde entra la cámara
  s += sombra(`<rect x="${BX}" y="${BY}" width="${BW}" height="${BH}" rx="8" fill="${C.pizarra}"/>`);
  s += zocalo(KX + 14, BY + 12, 8) + zocalo(KX + 14, BY + BH - 26, 8);
  s += `<rect x="${BX - 12}" y="${UY - 12}" width="26" height="24" rx="3" fill="url(#metal)" stroke="${C.gris}"/>`;

  // ESP32-CAM encajada: placa azul, módulo con blindaje y la cámara con su lente
  s += sombra(`<rect x="${KX}" y="${KY}" width="${KW}" height="${KH}" rx="6" fill="${C.azul}"/>`);
  s += `<rect x="${KX + 96}" y="${KY + 14}" width="${KW - 110}" height="${KH - 28}" rx="4" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += `<rect x="${KX + 18}" y="${KY + 26}" width="58" height="52" rx="5" fill="${C.ink}"/>`;
  s += `<circle cx="${KX + 47}" cy="${KY + 52}" r="19" fill="${C.pizarra}" stroke="${C.gris}" stroke-width="2"/>`;
  s += `<circle cx="${KX + 47}" cy="${KY + 52}" r="9" fill="${C.noche}"/><circle cx="${KX + 43}" cy="${KY + 48}" r="3" fill="${C.surf}" fill-opacity=".5"/>`;

  // Cable USB de datos con su ficha
  s += sombraCable(cablePlano(`M176 233C230 233 250 ${UY} ${BX - 44} ${UY}`, 'negro', 6));
  s += sombra(`<rect x="${BX - 48}" y="${UY - 14}" width="26" height="28" rx="5" fill="${C.pizarra}"/>`);
  s += `<rect x="${BX - 23}" y="${UY - 8}" width="12" height="16" rx="2" fill="url(#metal)" stroke="${C.gris}"/>`;
  s += texto(236, 196, t('Cable USB de datos', 'USB data cable'), { tam: 13, peso: 600, ancla: 'middle' });

  // Llamadas: la cámara arriba, la base abajo
  s += llamada(KX + KW - 30, KY, KX + KW - 30, 104) + `<path d="M${KX + KW - 30} 104H${KX + KW + 30}" stroke="${C.muted}" stroke-width="1.2"/>`;
  s += texto(KX + KW + 34, 100, 'ESP32-CAM AI-Thinker', { tam: 13, peso: 700 });
  s += texto(KX + KW + 34, 118, t('sin USB propio', 'no USB of its own'), { tam: 13, color: C.muted });
  s += llamada(BX + BW - 30, BY + BH, BX + BW - 30, 336) + `<path d="M${BX + BW - 30} 336H${BX + BW + 30}" stroke="${C.muted}" stroke-width="1.2"/>`;
  s += texto(BX + BW + 34, 332, t('Base ESP32-CAM-MB', 'ESP32-CAM-MB base'), { tam: 13, peso: 700 });
  s += texto(BX + BW + 34, 350, t('trae el USB', 'has the USB port'), { tam: 13, color: C.muted });

  s += nota({ x: 24, y: 384, w: 384, h: 56, lineas: [negrita(t('La primera vez: por USB', 'The first time: over USB')),
    t('con ESPHome, en la base', 'with ESPHome, on the base')] });
  s += nota({ x: 432, y: 384, w: 384, h: 56, lineas: [negrita(t('Las siguientes: por WiFi (OTA)', 'After that: over WiFi (OTA)')),
    t('la IP del nodo en lugar del COM', "the node's IP instead of the COM port")] });

  s += pie({ ancho: W, alto: H, notas,
    fuentes: t('Armar la Cámara › Etapa 1; README de Cámara › Grabar; Lección 10 · Grabar y leer logs.', 'Assembling the Camera node › Stage 1; Camera node README › Flashing; Lesson 10 · Flashing and reading logs.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('La Cámara al grabar', 'The Camera when flashing'),
    alt: t('La ESP32-CAM AI-Thinker, encajada en la base ESP32-CAM-MB, se conecta a la PC por un cable USB de datos de la base; las siguientes veces se graba por WiFi',
      'The AI-Thinker ESP32-CAM, seated on the ESP32-CAM-MB base, connects to the PC over a USB data cable on the base; after that it is flashed over WiFi'),
  }, s);
});
