const ROLES = ["", "luz", "luz_sensor", "deshumidificador", "humidificador", "aire", "calefactor", "extractor", "ventilador",
  "bomba", "zona1", "zona2", "zona3", "zona4", "zona5", "zona6", "zona7", "zona8", "flujo", "co2_valvula", "otro"];
// ---- Salidas puras: sin DOM ni fetch. La pantalla de equipos las usa para armar y reabrir los enlaces de cada salida. ----
const OPCION_NO_USO = "@no_uso";
// Tipo de fila de una entidad; null si no se enlaza como salida (ajuste, number/, o no es switch/light/fan/climate).
function tipoFilaSalida(entity, driver, ajustes) {
  if ((ajustes && ajustes.has(entity)) || entity.startsWith("number/") || !esSalidaEntidad(entity, driver)) return null;
  if (entity === "switch/Valvula CO2") return "gas";
  if (entity === "switch/Lámparas") return "lamparas";
  if (entity === "switch/Luces" || entity.startsWith("light/")) return "luz";
  return "comun";
}
// Las mismas salidas que ofrece Configurar salidas. También sirve para enlazar el editor desde otra pantalla.
function salidasConfigurablesDeEquipo(d) {
  const ajustes = new Set((d.settings || []).map((s) => s.entity));
  const links = d.links || [];
  const ausentes = new Set([...(d.inventory?.missing || []), ...links.filter((l) => l.present === false).map((l) => l.entity)]);
  return [...new Set([...(d.seen || []), ...links.map((l) => l.entity)])].filter((e) =>
    typeof e === "string" && !ausentes.has(e) && tipoFilaSalida(e, d.driver, ajustes) !== null);
}
function esSalidaDeIluminacion(enlace, driver, powerKey) {
  const {key, role, entity} = enlace;
  if (key === "luz" || key === powerKey || role === "luz") return true;
  if (entity) {
    const tipo = tipoFilaSalida(entity, driver);
    return tipo === "luz" || tipo === "lamparas";
  }
  // Las salidas de iluminación pueden seguir en el historial después de retirar el nodo.
  return ["luz", "luces", "luces_dim", "lamparas"].includes(variableDe(key));
}
// Roles que admite cada tipo de fila. Nunca luz_sensor, flujo ni co2: el CO₂ de salida es co2_valvula. Aire no: va sólo en un equipo Aire
// por IR, y el master publica dónde (admitted_roles).
function rolesSalida(familia, fila) {
  if (familia === "potencia") {
    if (fila === "comun") return ["luz", "deshumidificador", "humidificador", "calefactor", "extractor", "ventilador", "otro"];
    if (fila === "luz") return ["luz", "otro"];
    if (fila === "gas") return ["co2_valvula"];
    return [];
  }
  // Un nodo Aire tiene una sola salida útil: la que maneja el aire por IR. El resto de la sala no la usa.
  if (familia === "aire") return fila === "comun" ? ["aire"] : [];
  if (familia === "riego" && fila === "comun") return ["bomba", "zona1", "zona2", "zona3", "zona4", "zona5", "zona6", "zona7", "zona8", "otro"];
  return [];
}
// Familia del equipo: manda el proyecto del firmware; si no hay, el kind (sólo en equipos ya confirmados).
function familiaDe(d) {
  const proyecto = d?.firmware?.project;
  if (proyecto === "canopilot.potencia") return "potencia";
  if (proyecto === "canopilot.riego") return "riego";
  // El nodo Aire se reconoce por su firmware o, sin él, por la consigna que sólo ese nodo publica.
  if (proyecto === "canopilot.aire" || (d?.settings || []).some((s) => s.entity === "number/Consigna")) return "aire";
  const kind = typeof d?.kind === "string" ? d.kind.toLowerCase() : "";
  return d?.status !== "new" && (kind === "potencia" || kind === "riego" || kind === "aire") ? kind : null;
}
// Roles que GET /devices publicó para esta entidad y familia (admitted_roles). Sin el objeto, cada pantalla sigue con su lista.
// En una señal la lista es la de la clave "". En una salida, la de la familia; sin familia elegida, la unión de las que el master publica.
function rolesAdmitidos(d, entity, familia) {
  const tabla = d && d.admitted_roles && d.admitted_roles[entity];
  if (!tabla || Array.isArray(tabla)) return [];
  const roles = (lista) => Array.isArray(lista) ? lista.filter((r) => typeof r === "string" && r) : [];
  if (Array.isArray(tabla[""])) return roles(tabla[""]);
  if (familia) return roles(tabla[familia]);
  return [...new Set([...roles(tabla.potencia), ...roles(tabla.riego)])];
}
// Aire va sólo en un equipo Aire por IR. Una guardada en otra salida el master la publica, pero no la
// admite ni la usa para controlar. Sin admitted_roles (master viejo) no se afirma nada.
function salidasAireNoAdmitidas(d) {
  if (!d?.admitted_roles || typeof d.admitted_roles !== "object" || Array.isArray(d.admitted_roles)) return [];
  return (d.links || []).filter((l) => l.role === "aire" && !rolesAdmitidos(d, l.entity).includes("aire"));
}
// El master recuerda con qué proyecto conoció al equipo (firmware.known_project). Si hoy reporta otro, lo reflashearon con otro tipo
// en la misma IP y sus puntos viejos ya no existen. Sin uno de los dos proyectos no se puede afirmar nada.
function reflasheoDe(d) {
  const fw = d?.firmware;
  if (d?.status === "new" || !fw || typeof fw.project !== "string" || typeof fw.known_project !== "string") return null;
  if (!fw.project || !fw.known_project || fw.project === fw.known_project) return null;
  return {antes: tipoDeProyecto(fw.known_project), ahora: tipoDeProyecto(fw.project)};
}
