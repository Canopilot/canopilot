// El mismo texto en Estado y en Ajustes. Sin destino no es una falla: no lleva triángulo.
function textoHistorial(storage) {
  const sg = storage || {};
  const destino = sg.kind === "disk" ? L("en el disco del master", "on the master's disk")
    : sg.kind === "sd" ? L("en la tarjeta SD del master", "on the master's SD card") : null;
  if (!destino) return L("No hay dónde guardar el historial: los datos quedan sólo en el gráfico corto.", "There is nowhere to save the history: the data stays only in the short chart.");
  if (sg.ok) return L("Los datos se guardan ", "The data is saved ") + destino + ".";
  return L("No se pudo guardar el historial ", "The history could not be saved ") + destino + (sg.last_error ? ": " + sg.last_error : ".");
}
// Tema del dispositivo: "oscuro" (el de fábrica), "sistema" (sigue al dispositivo) o "claro". Se guarda en este navegador, no en el master.
const TEMAS = {oscuro: L("Oscuro", "Dark"), sistema: L("Sistema", "System"), claro: L("Claro", "Light")};
const temaGuardado = () => { try { const t = localStorage.getItem("cp-tema"); return TEMAS[t] ? t : "oscuro"; } catch { return "oscuro"; } };
// Primero los números de la sala; al final, Más mediciones y Notas.
// Un orden que el usuario ya guardó no se pisa (normalizarPortada).
const TARJETAS_PORTADA = [
  ["mediciones", L("Mediciones", "Readings")], ["fase", L("Fase y luz", "Phase and light")],
  ["objetivo", L("En objetivo hoy", "On target today")], ["salidas", L("Equipos", "Devices")],
  ["atajos", L("Atajos", "Shortcuts")], ["avisos", L("Avisos", "Alerts")], ["riego", L("Riego", "Irrigation")],
  ["sensores", L("Más mediciones", "More readings")], ["notas", L("Notas", "Notes")], ["pendientes", L("Pendiente", "Pending")]
];
const preferenciasSinStorage = new Map();
function leerPreferencias(room) {
  try {
    let raw;
    try { raw = preferenciasSinStorage.get(room) || JSON.parse(localStorage.getItem(clavePreferencias(room)) || "{}"); }
    catch { raw = preferenciasSinStorage.get(room) || {}; }
    return {vistas: Array.isArray(raw.vistas) ? raw.vistas.filter((v) => v && typeof v.id === "string" && typeof v.nombre === "string" && Array.isArray(v.keys)) : [],
      portada: normalizarPortada(raw.portada), ultima: raw.ultima && typeof raw.ultima === "object" ? raw.ultima : null,
      // Salidas que Estado muestra siempre; null = nunca se eligió (van arriba las que tienen algo).
      salidasVista: Array.isArray(raw.salidasVista) ? raw.salidasVista.filter((k) => typeof k === "string") : null,
      // «Sólo monitorear»: Estado deja la guía de puesta en marcha. Por sala y para todos sus navegadores.
      monitorear: raw.monitorear === true};
  } catch { return {vistas: [], portada: portadaPorDefecto(), ultima: null, salidasVista: null, monitorear: false}; }
}
function escribirPreferencias(room, pref) {
  const anterior = leerPreferencias(room);
  const copia = {vistas: pref.vistas.slice(0, topeVistas()), portada: normalizarPortada(pref.portada), ultima: pref.ultima || undefined, salidasVista: pref.salidasVista ?? undefined,
    monitorear: pref.monitorear === true || undefined};
  let local = true;
  try { localStorage.setItem(clavePreferencias(room), JSON.stringify(copia)); preferenciasSinStorage.delete(room); }
  catch { preferenciasSinStorage.set(room, copia); local = false; }
  cambioPreferencias++;
  preferenciasPorEnviar ||= {};
  if (JSON.stringify(anterior.portada) !== JSON.stringify(copia.portada)) preferenciasPorEnviar.portada = copia.portada;
  if (JSON.stringify(anterior.salidasVista) !== JSON.stringify(pref.salidasVista)) preferenciasPorEnviar.salidas = pref.salidasVista;
  if (anterior.monitorear !== (pref.monitorear === true)) preferenciasPorEnviar.monitorear = pref.monitorear === true;
  clearTimeout(timerPreferencias);
  timerPreferencias = setTimeout(() => enviarPreferencias().catch(() => {
    toast(L("No se pudieron guardar las preferencias en el master. Se reintentará al volver.", "Preferences could not be saved in the master. They will be retried on return."));
  }), 350);
  return local;
}

let timerPreferencias = null, preferenciasPorEnviar = null, envioPreferencias = null, cambioPreferencias = 0;
// Se serializan los envíos. El POST de pantalla conserva las vistas, incluso si Gráficos las edita a la vez.
async function enviarPreferencias() {
  clearTimeout(timerPreferencias);
  if (envioPreferencias) await envioPreferencias;
  if (!preferenciasPorEnviar) return;
  const envio = preferenciasPorEnviar;
  preferenciasPorEnviar = null;
  envioPreferencias = (async () => {
    // Guardar ultima también pasa por acá, pero no revierte una pantalla elegida desde otro dispositivo.
    const actual = Object.keys(envio).length ? await api("views") : null;
    await api("views", actual ? {pantalla: {...actual.pantalla, ...envio}} : {});
    const estado = document.querySelector("[data-portada-status]");
    if (estado && envio.portada && !preferenciasPorEnviar) estado.textContent = L("Portada guardada en el master para todos los dispositivos.", "Home layout saved in the master for all devices.");
  })();
  try { await envioPreferencias; }
  catch (e) { preferenciasPorEnviar = {...envio, ...preferenciasPorEnviar}; throw e; }
  finally { envioPreferencias = null; }
  if (preferenciasPorEnviar) await enviarPreferencias();
}

let firmaPreferencias = null;
async function sincronizarPreferencias() {
  // Una lectura tardía no revierte una elección hecha mientras se esperaba la red.
  await enviarPreferencias();
  const cambio = cambioPreferencias;
  const [st, guardado] = await Promise.all([api("state"), api("views")]);
  if (cambio !== cambioPreferencias) return false;
  const room = st.room, pref = leerPreferencias(room);
  let raw = {};
  try { raw = JSON.parse(localStorage.getItem(clavePreferencias(room)) || "{}") || {}; } catch { /* sin caché */ }
  // Sólo el master vacío recibe las preferencias previas de este navegador, una vez.
  if (!guardado.pantalla && !guardado.views.length && !raw.sincronizada && (pref.vistas.length || raw.portada || Array.isArray(raw.salidasVista))) {
    guardado.pantalla = {portada: pref.portada, salidas: pref.salidasVista};
    await api("views", {views: pref.vistas, pantalla: guardado.pantalla});
    if (cambio !== cambioPreferencias) return false;
    pref.vistas = [];
  }
  const pantalla = guardado.pantalla || {};
  pref.portada = normalizarPortada(pantalla.portada);
  pref.salidasVista = Array.isArray(pantalla.salidas) ? pantalla.salidas.filter((k) => typeof k === "string") : null;
  pref.monitorear = pantalla.monitorear === true;
  // Caché para esta URL; ultima y el resto de la apariencia siguen en el dispositivo.
  try { localStorage.setItem(clavePreferencias(room), JSON.stringify({...pref, sincronizada: true})); preferenciasSinStorage.delete(room); }
  catch { preferenciasSinStorage.set(room, pref); }
  // true sólo si el master trajo algo distinto: volver a la pestaña sin cambios no rearma la pantalla.
  const firma = JSON.stringify([pref.portada, pref.salidasVista, pref.monitorear, guardado.views]), distinta = firma !== firmaPreferencias;
  firmaPreferencias = firma;
  return distinta;
}
