// Clasificador puro del alta. Mira seen, unidades, enlaces y exposes ya expuestos.
// No lee el nombre anunciado, el rótulo ni la posición del relé, no guarda y no manda órdenes.
// La temperatura y la humedad comparten clave sólo si el camino técnico dice que son el mismo punto.

const VARIABLES_POR_UNIDAD = {"\u00b0C": "temp", "\u00b0F": "temp", "C": "temp", "F": "temp", "ppm": "co2", "lx": "lux", "%": "percent"};

function clasificarAlta(device) {
  const vacio = (incompleto) => ({proposals: [], ambiguities: incompleto ? [{code: "metadata_incompleta", entities: []}] : [], unrecognized: []});
  if (!device || typeof device !== "object" || Array.isArray(device)) return vacio(true);
  if (!Array.isArray(device.seen) || !["esphome", "shelly", "tasmota", "zigbee2mqtt"].includes(device.driver)) return vacio(true);

  const id = typeof device.id === "string" ? device.id : "";
  const units = device.units && typeof device.units === "object" && !Array.isArray(device.units) ? device.units : {};
  const links = Array.isArray(device.links) ? device.links : [];
  const exposes = Array.isArray(device.exposes) ? device.exposes : [];
  const ajustes = new Set((Array.isArray(device.settings) ? device.settings : []).map((s) => s && s.entity).filter((e) => typeof e === "string"));
  const porExpose = new Map(), exposeConflicto = new Map();
  for (const item of exposes) {
    if (!item || typeof item.property !== "string" || !item.property) continue;
    const previo = porExpose.get(item.property);
    const unidad = typeof item.unit === "string" ? item.unit : "";
    if (!previo) { porExpose.set(item.property, item); continue; }
    const anterior = typeof previo.unit === "string" ? previo.unit : "";
    if (anterior && unidad && anterior !== unidad) exposeConflicto.set(item.property, [anterior, unidad].sort());
  }
  const enlazadas = new Map();
  for (const link of links) {
    if (!link || typeof link.entity !== "string" || !link.entity || enlazadas.has(link.entity)) continue;
    enlazadas.set(link.entity, link);
  }
  const ocupadas = new Set();
  if (id) {
    const prefijo = id + "/";
    for (const link of enlazadas.values()) {
      if (typeof link.key === "string" && link.key.startsWith(prefijo)) ocupadas.add(link.key.slice(prefijo.length));
    }
  }

  const vistas = new Set(), entidades = [];
  for (const entity of device.seen) {
    if (typeof entity !== "string" || !entity || vistas.has(entity)) continue;
    vistas.add(entity);
    entidades.push(entity);
  }
  for (const property of [...porExpose.keys()].sort()) {
    if (vistas.has(property)) continue;
    vistas.add(property);
    entidades.push(property);
  }
  entidades.sort();

  const propuestas = [], ambiguedades = [], sinReconocer = [], sensores = [];
  const variableDeUnidad = (unit) => VARIABLES_POR_UNIDAD[unit] || "";
  const variableDeClave = (key) => {
    if (typeof key !== "string") return "";
    const variable = key.slice(key.lastIndexOf("/") + 1);
    return variable === "temp" || variable === "rh" || variable === "co2" || variable === "lux" ? variable : "";
  };
  const comparar = (a, b) => a < b ? -1 : a > b ? 1 : 0;
  const interpretar = (entity, expose) => {
    if (device.driver === "esphome") {
      const partes = entity.split("/");
      if (partes.length < 2 || partes.length > 3 || partes.some((p) => !p)) return {kind: "unknown", point: ""};
      const point = partes.length === 3 ? partes[1] : "";
      if (partes[0] === "switch" || partes[0] === "light" || partes[0] === "fan" || partes[0] === "climate") return {kind: "output", point};
      if (partes[0] === "sensor") return {kind: "sensor", point};
      return {kind: "unknown", point};
    }
    if (device.driver === "tasmota") {
      if (/^POWER\d*$/.test(entity)) return {kind: "output", point: ""};
      const punto = entity.lastIndexOf(".");
      if (punto > 0 && punto < entity.length - 1) return {kind: "sensor", point: entity.slice(0, punto)};
      return {kind: "unknown", point: ""};
    }
    if (device.driver === "shelly") {
      if (/^switch:\d+$/.test(entity)) return {kind: "output", point: ""};
      if (/^switch:\d+\/(?:apower|energy)$/.test(entity)) return {kind: "sensor", point: ""};
      return {kind: "unknown", point: ""};
    }
    if (expose && expose.output === true) return {kind: "output", point: ""};
    if (expose && (expose.type === "binary" || expose.value_on)) return {kind: "unknown", point: ""};
    const punto = entity.lastIndexOf(".");
    if (punto > 0 && punto < entity.length - 1) return {kind: "sensor", point: entity.slice(0, punto)};
    return {kind: "sensor", point: ""};
  };

  for (const entity of entidades) {
    if (entity.startsWith("number/") || ajustes.has(entity)) continue;
    if (exposeConflicto.has(entity)) {
      ambiguedades.push({code: "unidades_contradictorias", entities: [entity], units: exposeConflicto.get(entity)});
      continue;
    }
    const tieneUnidad = Object.prototype.hasOwnProperty.call(units, entity);
    const unidadDato = tieneUnidad ? units[entity] : null;
    if (tieneUnidad && typeof unidadDato !== "string") {
      sinReconocer.push({entity, code: "metadata_incompleta"});
      continue;
    }
    const expose = porExpose.get(entity);
    const unidadExpose = expose && typeof expose.unit === "string" ? expose.unit : "";
    if (unidadDato && unidadExpose && unidadDato !== unidadExpose) {
      ambiguedades.push({code: "unidades_contradictorias", entities: [entity], units: [unidadDato, unidadExpose].sort()});
      continue;
    }
    if (unidadDato === "" && unidadExpose) {
      ambiguedades.push({code: "unidades_contradictorias", entities: [entity], units: [unidadExpose]});
      continue;
    }
    const unidad = unidadDato || unidadExpose || "";
    const forma = interpretar(entity, expose);
    const link = enlazadas.get(entity);
    const porUnidad = variableDeUnidad(unidad);
    const porClave = variableDeClave(link && link.key);
    const claveAgrupable = porClave === "rh" ? "percent" : porClave;
    if (porUnidad && claveAgrupable && porUnidad !== claveAgrupable) {
      ambiguedades.push({code: "unidades_contradictorias", entities: [entity], units: unidad ? [unidad] : []});
      continue;
    }
    if (forma.kind === "output") {
      if (porUnidad) ambiguedades.push({code: "unidades_contradictorias", entities: [entity], units: unidad ? [unidad] : []});
      else if (!link) sinReconocer.push({entity, code: "salida_generica"});
      continue;
    }
    if (forma.kind !== "sensor") {
      if (!link) sinReconocer.push({entity, code: "desconocida"});
      continue;
    }
    const variable = porUnidad || claveAgrupable;
    if (!variable) {
      if (!link) sinReconocer.push({entity, code: unidad ? "desconocida" : "metadata_incompleta"});
      continue;
    }
    sensores.push({entity, point: forma.point, variable, linked: !!link});
  }

  const grupos = new Map();
  for (const sensor of sensores) {
    const clave = sensor.point + "\0" + sensor.variable;
    if (!grupos.has(clave)) grupos.set(clave, []);
    grupos.get(clave).push(sensor);
  }
  for (const lista of grupos.values()) lista.sort((a, b) => comparar(a.entity, b.entity));
  const delPunto = (point, variable) => grupos.get(point + "\0" + variable) || [];
  const humedadDelPunto = new Set();
  for (const point of [...new Set(sensores.map((s) => s.point))].sort()) {
    if (!point) continue;
    const temps = delPunto(point, "temp"), humedades = delPunto(point, "percent");
    if (temps.length === 1 && humedades.length === 1) humedadDelPunto.add(humedades[0].entity);
  }
  const proponer = (sensor, variable) => {
    if (sensor.linked) return;
    const key = sensor.point ? sensor.point + "/" + variable : variable;
    if (ocupadas.has(key)) ambiguedades.push({code: "clave_ocupada", entities: [sensor.entity], key});
    else propuestas.push({entity: sensor.entity, variable, point: sensor.point, key});
  };
  for (const [clave, lista] of grupos) {
    const variable = clave.slice(clave.indexOf("\0") + 1);
    const point = clave.slice(0, clave.indexOf("\0"));
    if (variable === "percent") {
      if (lista.length > 1) ambiguedades.push({code: "sensores_repetidos", entities: lista.map((s) => s.entity), point, variable});
      else if (humedadDelPunto.has(lista[0].entity)) proponer(lista[0], "rh");
      else if (!lista[0].linked) ambiguedades.push({code: "porcentaje_sin_punto", entities: [lista[0].entity], point});
      continue;
    }
    if (lista.length > 1) ambiguedades.push({code: "sensores_repetidos", entities: lista.map((s) => s.entity), point, variable});
    else proponer(lista[0], variable);
  }

  propuestas.sort((a, b) => comparar(a.entity, b.entity));
  sinReconocer.sort((a, b) => comparar(a.entity, b.entity) || comparar(a.code, b.code));
  ambiguedades.sort((a, b) => comparar(a.code, b.code) || comparar(a.entities.join("\0"), b.entities.join("\0")) || comparar(a.point || "", b.point || "") || comparar(a.variable || "", b.variable || ""));
  return {proposals: propuestas, ambiguities: ambiguedades, unrecognized: sinReconocer};
}
