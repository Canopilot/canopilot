// Lección 09: la red de casa es la del router; los nodos en 2,4 GHz, la 8DI-8RO por WiFi o por cable, el celu en cualquier banda,
// la red de invitados afuera. Estilo C. Datos: aprender/09-redes-en-casa.md. node tools/diagramas/09-red-de-casa.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto } from './estilo.mjs';
import { tarjeta, enlace } from './pictogramas.mjs';

guardar('09-red-de-casa', 'aprender/img/09-red-de-casa', () => {
  const W = 800, yI = 76, yF = 170, hF = 70, cyF = yF + hF / 2, yBus = 290, yN = 318, hN = 78;
  const XR = 300, WR = 200, cxR = XR + WR / 2;
  const wN = 90, paso = 96, cxN = (i) => 24 + i * paso + wN / 2;
  const XP = 432, WP = 150, XC = 610, WC = 166;
  const notas = [
    [t('DHCP: el router da a cada equipo una IP libre. La del router casi siempre termina en 1.',
      "DHCP: the router gives each device a free IP. The router's own almost always ends in 1.")],
    [t('La reserva fija «a esta MAC, siempre esta IP»: el master la necesita.',
      'A reservation fixes "this MAC, always this IP": the master needs one.')],
    [t('El master encuentra cada nodo por su nombre (mDNS), aunque el router le cambie la IP.',
      'The master finds each node by its name (mDNS), even if the router changes its IP.')],
  ];
  const H = yN + hN + 44 + pieAlto(notas);
  const nodos = [['termometro', 'Clima', 'Climate'], ['gota', 'Riego', 'Irrigation'], ['copo', 'Aire', 'Aire'], ['camara', 'Cámara', 'Camera']];
  let s = '';

  // enlaces primero, las tarjetas arriba
  s += enlace(`M${cxR} ${yI + 64}V${yF}M224 ${cyF}H${XR}`);
  s += enlace(`M${XR + WR} ${cyF}H576`, 'aviso');
  s += enlace(`M${cxR} ${yF + hF}V${yBus}M${cxN(0)} ${yBus}H${XC + WC / 2}` +
    [...nodos.map((_, i) => cxN(i)), XP + WP / 2, XC + WC / 2].map((x) => `M${x} ${yBus}V${yN}`).join(''));
  s += texto((cxN(0) + cxN(3)) / 2, yBus - 10, t('WiFi 2,4 GHz', 'WiFi 2.4 GHz'), { peso: 600, ancla: 'middle' });
  s += texto(XP + WP / 2, yBus - 10, t('WiFi o cable de red', 'WiFi or network cable'), { peso: 600, ancla: 'middle' });
  s += texto(XC + WC / 2, yBus - 10, 'WiFi 5 GHz', { peso: 600, ancla: 'middle' });

  s += tarjeta(XR, yI, WR, 64, 'globo', 'Internet', [t('Avisos por Telegram', 'Telegram alerts'), t('y versiones nuevas', 'and new versions')]);
  s += tarjeta(24, yF, 200, hF, 'pc', 'Master', [t('PC, Pi o ESP32-S3', 'PC, Pi or ESP32-S3'), t('IP reservada', 'Reserved IP')]);
  s += tarjeta(XR, yF, WR, hF, 'router', 'Router', [t('Puerta de enlace', 'Gateway'), t('Reparte las IP (DHCP)', 'Hands out IPs (DHCP)')]);
  s += tarjeta(576, yF, 200, hF, 'casa', t('Red de invitados', 'Guest network'), [t('Ni master, ni nodos', 'No master, nodes'), t('ni celular', 'or phone')], { apagada: true });
  nodos.forEach(([k, es, en], i) => { s += tarjeta(24 + i * paso, yN, wN, hN, k, t(es, en), [], { vertical: true }); });
  s += tarjeta(XP, yN, WP, hN, 'rayo', t('Potencia', 'Power node'), ['8DI-8RO']);
  s += tarjeta(XC, yN, WC, hN, 'celu', t('Celular', 'Phone'), [t('Ve la web', 'Sees the master'), t('del master', 'web page')]);
  s += texto((cxN(0) + cxN(3)) / 2, yN + hN + 24, t('No ven la WiFi de 5 GHz', 'They do not see the 5 GHz WiFi'), { color: C.muted, ancla: 'middle' });

  s += pie({ ancho: W, alto: H, notas,
    fuentes: t('Lección 09 · Redes en casa › Teoría mínima; Instalar Canopilot › Antes de empezar; PINOUT de Potencia › Placas Waveshare.',
      'Lesson 09 · Home networks › Core theory; Installing Canopilot › Before you start; Power node PINOUT › Waveshare boards.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('La red de casa: todo pasa por el router', 'The home network: everything goes through the router'),
    alt: t('El router reparte las IP y es la puerta de enlace; el master, con IP reservada, los nodos por WiFi de 2,4 GHz, la Potencia 8DI-8RO por WiFi o por cable y el celular, también por 5 GHz, están en la misma red; la red de invitados queda afuera; internet sólo lleva los avisos y las versiones nuevas',
      'The router hands out IPs and is the gateway; the master, with a reserved IP, the nodes on 2.4 GHz WiFi, the 8DI-8RO Power node over WiFi or by cable and the phone, also on 5 GHz, are on the same network; the guest network stays out; internet only carries the alerts and new versions'),
  }, s);
});
