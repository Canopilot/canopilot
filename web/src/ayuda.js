// Ayuda por rótulo de campo, en los dos idiomas: field() la busca con el rótulo que se ve.
const HELP = {};
for (const [rotulo, texto] of [
  [{es: "Fuente", en: "Source"}, L("Elegir los puntos que miden la variable y cómo combinarlos: promedio, uno solo, mínimo, máximo o diferencia A−B. Un ambiente activo necesita una fuente elegida; sin datos vigentes no controla.",
    "Pick the points that measure the variable and how to combine them: average, a single one, minimum, maximum or difference A−B. An active climate needs a chosen source; without current data it does not control.")],
  [{es: "Cuenta", en: "Combine"}, L("Promedio, mínimo y máximo combinan los puntos marcados. Diferencia A−B resta el segundo punto marcado al primero; el orden importa. Principal con respaldo usa el primero marcado y, si se queda sin dato, el siguiente; si miden el mismo aire (mismo tubo) y está marcado, avisa cuando difieren de más (Ajustes › Avisos).",
    "Average, minimum and maximum combine the ticked points. Difference A−B subtracts the second ticked point from the first; the order matters. Main with backup uses the first ticked one and, if it runs out of data, the next; if they measure the same air (same tube) and you tick it, it warns when they differ too much (Settings › Alerts).")],
  [{es: "Banda", en: "Band"}, L("Ancho total centrado en el objetivo, en la unidad de la variable. Objetivo 60\u00a0% y banda 5: bordes 57,5–62,5\u00a0%, incluidos. Para bajar prende desde 62,5\u00a0% y apaga en 57,5\u00a0%; para subir hace lo inverso. Dentro mantiene el estado. CO₂ inicia pulsos en el borde inferior.",
    "Total width centered on the target, in the variable's unit. Target 60\u00a0% and band 5: edges 57.5–62.5\u00a0%, included. To lower, it turns on from 62.5\u00a0% and off at 57.5\u00a0%; to raise, it does the reverse. Inside it keeps its state. CO₂ starts pulses at the lower edge.")],
  [{es: "Diferencia", en: "Difference"}, L("La banda es el ancho total centrado en el objetivo: cada borde queda a media banda. Objetivo 1,0 y banda 0,2: 0,9–1,1.",
    "The band is the total width centered on the target: each edge is half a band away. Target 1.0 and band 0.2: 0.9–1.1.")],
  [{es: "Sentido", en: "Direction"}, L("Hacia dónde empuja la salida lo sabe el master: el deshumidificador baja la HR y sube el VPD; el humidificador, al revés. Se elige sólo donde depende de algo que no sabe: el modo del aire (frío o calor) o, en el extractor, el aire de afuera (si afuera está más seco o más fresco, baja).",
    "The master knows which way the output pushes: the dehumidifier lowers RH and raises VPD; the humidifier, the other way round. It is chosen only where it depends on something it does not know: the air conditioner mode (cool or heat) or, for the exhaust fan, the outside air (if outside is drier or cooler, it lowers).")],
  [{es: "Función", en: "Function"}, L("Para qué se usa esta señal en el cultivo. En un sensor, indica qué mide, por ejemplo luz o CO₂. En una salida, indica qué equipo maneja, por ejemplo un extractor o una bomba. Los ambientes y las protecciones usan esa función para reconocerla.",
    "What you use this signal for in your grow. For a sensor, it says what it measures, such as light or CO₂. For an output, it says which device it operates, such as an exhaust fan or pump. Climates and protections use that function to recognize it.")],
  [{es: "Pulso mínimo s", en: "Minimum pulse s"}, L("Segundos que abre la válvula de CO₂ cuando está cerca del objetivo. Sin pulso máximo, es el pulso de siempre. Nunca inyecta con extracción; con luces apagadas, sólo si está marcado «Inyectar también de noche».",
    "Seconds the CO₂ valve opens when it is close to the target. Without a maximum pulse, it is the usual pulse. It never injects with the exhaust on; with the lights off, only if «Inject at night too» is ticked.")],
  [{es: "Pulso máximo s", en: "Maximum pulse s"}, L("Segundos que abre cuando la sala está en el aire de afuera (400\u00a0ppm) o más abajo. Entre los dos, el pulso crece con la distancia al objetivo: a mitad de camino, mitad. Vacío = pulso fijo. No puede pasar del «Pulso máximo del equipo» (30\u00a0s de fábrica, hasta 600).",
    "Seconds it opens when the room is at outside air (400\u00a0ppm) or lower. In between, the pulse grows with the distance to the target: halfway, half. Empty = fixed pulse. It cannot exceed the «Device maximum pulse» (30\u00a0s by default, up to 600).")],
  [{es: "Espera de mezcla s", en: "Mixing wait s"}, L("Segundos de espera después de cada pulso para que el CO₂ se mezcle y el sensor mida el cambio, antes de decidir el próximo.",
    "Seconds of waiting after each pulse so the CO₂ mixes and the sensor measures the change, before deciding the next one.")],
  [{es: "Condiciones", en: "Conditions"}, L("Todas las condiciones deben cumplirse cuando ocurre el evento. Sin condiciones, alcanza con el evento de Cuando. No disparan la regla por sí solas.",
    "All the conditions must hold when the event happens. With no conditions, the When event is enough. They do not fire the rule on their own.")],
  [{es: "Minutos antes (−) o después (+)", en: "Minutes before (−) or after (+)"}, L("Desplaza el evento de luz en minutos: −60 es una hora antes; 15, un cuarto de hora después.",
    "Shifts the light event in minutes: −60 is one hour before; 15, a quarter of an hour after.")],
  [{es: "Sostenido min", en: "Sustained min"}, L("Tiempo continuo que el sensor debe permanecer del lado del umbral para disparar el evento.",
    "Continuous time the sensor must stay on that side of the threshold to fire the event.")],
  [{es: "Por min", en: "For min"}, L("Duración de la acción de la regla. Cero (o vacío) envía una orden puntual; una duración positiva la mantiene durante esos minutos.",
    "Duration of the rule action. Zero (or empty) sends a one-off command; a positive duration keeps it for those minutes.")],
  [{es: "Humedad por", en: "Humidity by"}, L("Cada franja fija la temperatura y UNA humedad: VPD (kPa) o HR (%). La otra se calcula a esa temperatura y no se edita, porque fijar las tres se contradice.",
    "Each band sets the temperature and ONE humidity: VPD (kPa) or RH (%). The other is worked out at that temperature and is not edited, because setting all three contradicts itself.")],
  [{es: "Valor", en: "Value"}, L("Umbral en la unidad del sensor elegido: °C, % de humedad, kPa de VPD o ppm de CO₂.",
    "Threshold in the unit of the chosen sensor: °C, % of humidity, kPa of VPD or ppm of CO₂.")],
  [{es: "Comparación", en: "Comparison"}, L("Por encima o por debajo del umbral. En Cuando dispara el evento; en Si se evalúa al ocurrir el evento.",
    "Above or below the threshold. In When it fires the event; in If it is checked when the event happens.")]
]) HELP[rotulo.es] = HELP[rotulo.en] = texto;
let helpId = 0;
const enlaceSitio = (clave) => AYUDA_SITIO[clave]
  ? h("a", {class: "ayuda-sitio", href: SITIO + AYUDA_SITIO[clave][0], target: "_blank", rel: "noopener"}, AYUDA_SITIO[clave][1] + " →") : null;
function ayuda(texto, nombre, clave = nombre) {
  const id = "ayuda-" + (++helpId);
  const link = enlaceSitio(clave);
  const tooltip = h("span", {id, class: "tooltip", role: "tooltip"}, texto, link ? " " : null, link);
  const wrap = h("span", {class: "help-wrap"});
  const b = h("button", {class: "help", type: "button", "aria-label": L("Ayuda: ", "Help: ") + nombre, "aria-expanded": "false", "aria-controls": id, "aria-describedby": id}, "?");
  const colocar = () => {  // con el tooltip ya visible, para medirlo: abajo del ?, o arriba si abajo no entra
    const r = b.getBoundingClientRect(), alto = tooltip.offsetHeight;
    tooltip.style.position = "fixed";
    tooltip.style.left = Math.max(12, Math.min(innerWidth - 232, r.left - 100)) + "px";
    const top = r.bottom + 6 + alto <= innerHeight - 12 ? r.bottom + 6 : r.top - alto - 6;
    tooltip.style.top = Math.max(12, Math.min(innerHeight - alto - 12, top)) + "px";  // siempre adentro de la pantalla
  };
  let abiertaPorHover = false;
  const cerrar = () => { abiertaPorHover = false; wrap.classList.remove("abierta"); b.setAttribute("aria-expanded", "false"); if (ayudaAbierta && ayudaAbierta.wrap === wrap) ayudaAbierta = null; };
  const abrir = () => {
    // La ayuda no puede quedar abierta dentro de un plegable que la oculta.
    for (let padre = wrap.parentElement; padre; padre = padre.parentElement) {
      if (padre.tagName === "DETAILS" && !padre.open && !padre.querySelector(":scope > summary")?.contains(wrap)) padre.open = true;
    }
    if (ayudaAbierta && ayudaAbierta.wrap !== wrap) ayudaAbierta.cerrar();
    wrap.classList.add("abierta");
    colocar();
    b.setAttribute("aria-expanded", "true");
    ayudaAbierta = {wrap, cerrar};
  };
  let estabaAbierta;  // lo que había al apoyar el dedo: el foco que llega antes del click ya la abrió
  const abierta = () => wrap.classList.contains("abierta");
  b.addEventListener("pointerenter", (e) => { if (e.pointerType !== "touch") { if (!abierta()) abiertaPorHover = true; abrir(); } });
  b.addEventListener("pointerleave", (e) => { if (e.pointerType !== "touch" && document.activeElement !== b) cerrar(); });
  b.addEventListener("pointerdown", () => { estabaAbierta = abierta() && !abiertaPorHover; });
  b.addEventListener("focus", abrir);
  b.addEventListener("blur", (e) => { if (!wrap.contains(e.relatedTarget)) cerrar(); });
  b.addEventListener("click", (e) => {
    e.preventDefault();
    const antes = estabaAbierta === undefined ? abierta() : estabaAbierta;
    estabaAbierta = undefined;
    abiertaPorHover = false;
    if (antes) cerrar(); else abrir();
  });
  wrap.append(b, tooltip);
  return wrap;
}
const help = (label, message = HELP[label]) => ayuda(message, label, label);
