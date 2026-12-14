// La válvula de CO₂ en serie con una salida de la Potencia y con el contacto de la alarma. Estilo B (esquema).
// node tools/diagramas/alarma-serie.mjs
import {
  C, RED, t, negrita, guardar, lienzo, pie, pieAlto, texto, nota, bloque, cable, punto, terminal, bobina, PIN,
} from './estilo.mjs';

// Contacto abierto (dibujado suelto) entre x1 y x2, a la altura y.
function contacto(x1, x2, y, col = C.muted) {
  const a = x1 + 4, b = x2 - 4;
  return `<path d="M${a} ${y}L${b - 4} ${y - 17}" stroke="${col}" stroke-width="2.6" stroke-linecap="round"/>\n` +
    punto(a, y, col, 3.8) + `<circle cx="${b}" cy="${y}" r="3.8" fill="${C.surf}" stroke="${col}" stroke-width="1.8"/>\n`;
}

guardar('alarma-serie', 'guias/img/alarma-serie', () => {
  const W = 820, H = 430 + pieAlto();
  const R = 176, ABAJO = 402;                 // fila del cable de ida y del de vuelta
  const XF = 80, YF = 300;                    // fuente
  const XV = 742, YV = 282;                   // válvula (arriba de la bobina)
  const LW = 2.4;

  const P = bloque({
    x: 170, y: 104, w: 220, h: 128, titulo: t('Potencia', 'Power node'), sub: t('(una salida)', '(one output)'),
    izq: [['COM', RED.carga, R]], der: [[t('NA', 'NO'), RED.carga, R]],
  });
  const A = { x: 450, y: 104, w: 220, h: 128 };
  const AL = bloque({ ...A, tono: 'sensor', titulo: t('Alarma de CO₂', 'CO₂ alarm'), sub: t('(contacto fail-safe)', '(fail-safe contact)') });
  let s = P.fondo + AL.fondo;

  // Contactos, adentro de cada bloque
  const pi = P.izq[0].x + PIN.ancho, pd = P.der[0].x - PIN.ancho;
  s += cable(`M${pi} ${R}H${pi + 22}M${pd - 22} ${R}H${pd}`, RED.carga, LW) + contacto(pi + 22, pd - 22, R);
  const ai = A.x, ad = A.x + A.w;
  s += cable(`M${ai} ${R}H${ai + 70}M${ad - 70} ${R}H${ad}`, RED.carga, LW) + contacto(ai + 70, ad - 70, R);

  // El lazo: fuente → COM → NA → alarma → válvula → vuelta
  s += cable(`M${XF} ${YF - 21}V${R}H${P.izq[0].x}`, RED.carga, LW);
  s += cable(`M${P.der[0].x} ${R}H${ai}`, RED.carga, LW);
  s += cable(`M${ad} ${R}H${XV}V${YV - 9}`, RED.carga, LW);
  s += cable(`M${XV} ${YV + 79}V${ABAJO}H${XF}V${YF + 21}`, RED.carga, LW);
  s += terminal(ai, R) + terminal(ad, R);

  // Fuente: la de la válvula
  s += `<circle cx="${XF}" cy="${YF}" r="21" fill="${C.surf}" stroke="${C.ink}" stroke-width="2"/>`;
  s += cable(`M${XF - 6} ${YF - 8}h12M${XF} ${YF - 14}v12M${XF - 6} ${YF + 9}h12`, C.ink, 2);
  s += texto(XF + 34, YF - 4, negrita(t('Alimentación', 'Valve')));
  s += texto(XF + 34, YF + 14, negrita(t('de la válvula', 'supply')));

  // Válvula: solenoide
  s += bobina(XV, YV, 5);
  s += texto(XV - 18, YV + 30, t('Válvula de CO₂', 'CO₂ valve'), { tam: 15, peso: 700, ancla: 'end' });
  s += texto(XV - 18, YV + 50, t('Normal cerrada,', 'Normally closed,'), { ancla: 'end', color: C.muted });
  s += texto(XV - 18, YV + 68, t('de resorte', 'spring return'), { ancla: 'end', color: C.muted });

  s += texto(420, ABAJO - 10, t('Vuelta', 'Return'), { color: C.muted, ancla: 'middle' });

  s += P.frente + AL.frente;

  // Cuándo cierra cada contacto
  const cuando = (cx, l1, l2) => texto(cx, 258, l1, { ancla: 'middle' }) + (l2 ? texto(cx, 277, l2, { ancla: 'middle' }) : '');
  s += cuando(280, t('Cerrado con Canopilot', 'Closed when Canopilot'), t('en ON', 'sends ON'));
  s += cuando(560, t('Cerrado con la alarma', 'Closed with the alarm'), t('alimentada y sin disparo', 'powered and not tripped'));

  s += nota({ x: 200, y: 310, w: 372, h: 58, lineas: [
    t('El contacto de la alarma tiene que aguantar', "The alarm contact must handle your valve's"),
    t('la tensión y la corriente de tu válvula.', 'voltage and current.')] });

  s += pie({
    ancho: W, alto: H,
    fuentes: t('La alarma de CO₂ independiente › Cómo se cablea; PINOUT de Potencia; HARDWARE §4.',
      'The independent CO₂ alarm › How to wire it; Power node PINOUT; HARDWARE §4.'),
  });
  return lienzo({
    ancho: W, alto: H, titulo: t('La alarma de CO₂, en serie con la válvula', 'The CO₂ alarm, in series with the valve'),
    alt: t('La válvula en serie con una salida de la Potencia y con el contacto de la alarma', 'The valve in series with a Power node output and with the alarm contact'),
  }, s);
});
