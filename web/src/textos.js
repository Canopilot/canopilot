// ---- Idioma ----
// El elegido (cp-web:idioma, la misma preferencia del sitio y las guías de los nodos) o, la primera vez, el del
// navegador. Cada texto que se ve va como L("castellano", "inglés"): tools/idioma.py faltan avisa si falta uno.
// Cambiar de idioma recarga la página: los textos se arman una vez.
const IDIOMA = (() => {
  let i = null;
  try { i = JSON.parse(localStorage.getItem("cp-web:idioma")); } catch { /* sin almacenamiento */ }
  return i === "es" || i === "en" ? i : /^es\b/i.test(navigator.language || "") ? "es" : "en";
})();

const L = (es, en) => IDIOMA === "en" ? en : es;

const nombreFabrica = (n) => IDIOMA === "en" && FABRICA_EN[n] || n;

// «hace 5 min» / «5 min ago»: el orden cambia con el idioma.
const hace = (t) => L("hace ", "") + t + L("", " ago");

const avisoEnIdioma = (texto, key) => {
  if (IDIOMA !== "en" || typeof texto !== "string") return texto;
  // Sin key se trata de texto del guardia del sistema. Una regla, tarea o atajo puede tener una frase
  // idéntica a una plantilla: su identidad, y no el contenido, decide que se conserva como fue escrita.
  if (key !== undefined && !/^(?:sin-senal:|sin-dato:|sin-lectura:|discrepan:|manual-largo:|manual-perdido:|manual-sin-guardar$|a-tope:|nombre-repetido:|puerta:|co2-|riego-|inventario-|temp-alta$|temp-baja$|rh-alta$|luz-noche$|lamparas-no-prenden$|luz-apagada$|luz-mantenimiento$|sala-caida$|master-parado$|lampara-caida$|aire:sin_respuesta$|historial-sin-guardar$)/.test(key)) return texto;
  for (const {re, en} of TRADUCCIONES_AVISOS) if (re.test(texto)) return texto.replace(re, en);
  return texto;
};

// ---- Textos ----
const T = {
  camara: L("Cámara", "Camera"), control: L("Control", "Control"), ambiente: L("Ambiente", "Climate"), tareas: L("Tareas", "Tasks"),
  estado: L("Estado", "Status"), dispositivos: L("Equipos", "Devices"), fases: L("Fases", "Phases"), controladores: L("Ambiente", "Climate"), reglas: L("Reglas", "Rules"), aire: L("Aire", "Air conditioner"),
  graficos: L("Gráficos", "Charts"), atajos: L("Atajos", "Shortcuts"), ajustes: L("Ajustes", "Settings"), luces: L("Luces", "Lights"), "riego-config": L("Riego", "Irrigation"),
  sinHora: L("Sin hora del master", "Master clock not set"),
  horaEstimada: L("Hora estimada: el master arrancó sin SNTP y usa la última hora guardada más el tiempo encendido", "Estimated time: the master started without SNTP and uses the last saved time plus the uptime"),
  luz: L("Luces", "Lights"), prendidas: L("prendidas", "on"), apagadas: L("apagadas", "off"), desconocida: L("sin dato", "no data"), fase: L("Fase", "Phase"),
  sensores: L("Sensores", "Sensors"), salidas: L("Salidas", "Outputs"), riego: L("Riego", "Irrigation"), regando: L("Regando zona", "Irrigating zone"), enCola: L("en cola", "queued"),
  prender: L("Prender", "Turn on"), apagar: L("Apagar", "Turn off"), auto: L("Volver a automático", "Back to automatic"), manual: L("Manual", "Manual"), guardar: L("Guardar", "Save"),
  frio: L("Frío", "Cool"), calor: L("Calor", "Heat"), grados: "°C", sinOrdenes: L("Sin órdenes todavía", "No commands yet"), porMin: L("30 por defecto", "30 by default"),
  conDisco: L("Historial en disco activo", "History on disk active"),
  guardado: L("Guardado", "Saved"), guardando: L("Guardando…", "Saving…"), error: L("Error", "Error"), nuevo: L("Nuevo", "New"), confirmar: L("Dar de alta", "Add"),
  activar: L("Activar", "Activate"), activa: L("Activa", "Active"), cancelar: L("Cancelar", "Cancel"), minutos: L("Minutos", "Minutes"),
  zona: L("Zona", "Zone"), regar: L("Regar", "Irrigate"), parar: L("Parar riego", "Stop irrigation"),
  sinEquipos: L("Conectá tu equipo; va a aparecer acá.", "Connect your device; it will show up here."),
  uso24: L("uso 24\u00a0h", "24\u00a0h use"), arranquesHoy: L("arranques hoy", "starts today"), descargar: L("Descargar CSV", "Download CSV"),
  sinDatos: L("Todavía no hay datos. Revisá que los equipos estén conectados y tengan sus sensores asignados.", "No data yet. Check that the devices are connected and have their sensors assigned."),
  noResponde: L("No responde el master.", "The master does not respond.")
};

const nombreFase = (n) => Object.hasOwn(NOMBRES_FASE, n) ? NOMBRES_FASE[n] : inicial(n);
