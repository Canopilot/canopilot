// Entrar desde afuera: el celu y el master en la misma red privada de Tailscale, sin abrir puertos. Estilo C.
// node tools/diagramas/tailscale.mjs
import { C, t, guardar, lienzo, pie, pieAlto, texto } from './estilo.mjs';
import { icono, tarjeta } from './pictogramas.mjs';

guardar('tailscale', 'guias/img/tailscale', () => {
  const W = 720, H = 336 + pieAlto();
  const yT = 176, xR = 392;                                 // altura del túnel; el router, en la pared de la casa
  let s = '';

  s += `<path d="M${xR} 132L544 72L696 132V320H${xR}Z" fill="${C.surf}" stroke="${C.borde}" stroke-width="1.5" stroke-linejoin="round"/>`;
  s += texto(544, 116, t('Casa', 'Home'), { peso: 600, color: C.muted, ancla: 'middle' });

  s += `<path d="M200 ${yT}H492" stroke="${C.accSoft}" stroke-width="18" stroke-linecap="round"/>`;
  s += `<path d="M200 ${yT}H492" stroke="${C.acc}" stroke-width="2.6"/>`;
  s += texto(286, yT - 18, t('Red privada Tailscale', 'Tailscale private network'), { peso: 600, color: C.acc, ancla: 'middle' });
  s += texto(286, yT + 26, t('Misma cuenta en los dos', 'Same account on both'), { color: C.muted, ancla: 'middle' });

  s += tarjeta(24, yT - 34, 176, 68, 'celu', t('Celular', 'Phone'), [t('App Tailscale', 'Tailscale app')]);
  s += tarjeta(492, yT - 34, 188, 68, 'pc', 'Master', [t('PC o Pi', 'PC or Pi'), t('con Tailscale', 'with Tailscale')]);
  s += `<circle cx="${xR}" cy="${yT}" r="21" fill="${C.surf}" stroke="${C.borde}" stroke-width="1.2"/>` + icono('router', xR, yT, 1, C.pizarra);
  s += `<rect x="${xR - 62}" y="${yT + 30}" width="124" height="42" fill="${C.surf}"/>`;   // corta la pared detrás del rótulo
  s += texto(xR, yT + 46, 'Router', { peso: 600, ancla: 'middle' });
  s += texto(xR, yT + 64, t('Sin abrir puertos', 'No open ports'), { color: C.muted, ancla: 'middle' });
  s += tarjeta(492, 250, 188, 56, 'chip', t('Master ESP32-S3', 'ESP32-S3 master'), [t('Sólo en casa', 'Home only')], { apagada: true });

  s += texto(24, 268, t('Anda aunque tu proveedor', 'It works even if your provider'), { color: C.muted });
  s += texto(24, 287, t('no te dé IP pública (CGNAT).', 'gives you no public IP (CGNAT).'), { color: C.muted });

  s += pie({ ancho: W, alto: H, fuentes: t('Entrar desde afuera de casa.', 'Getting in from outside home.') });
  return lienzo({
    ancho: W, alto: H, titulo: t('Entrar desde afuera con Tailscale', 'Getting in from outside with Tailscale'),
    alt: t('El celular y el master, con Tailscale y la misma cuenta, se ven por una red privada sin abrir puertos del router; el master ESP32-S3 sólo anda desde casa',
      'The phone and the master, with Tailscale and the same account, see each other over a private network without opening router ports; the ESP32-S3 master only works from home'),
  }, s);
});
