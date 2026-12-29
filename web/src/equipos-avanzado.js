// ---- Avanzado: ajustes del nodo (number de ESPHome) ----
// Usa validator()/RULE: un texto es error (rojo, bloquea el Guardar de esa fila) y {warn} es ámbar (deja guardar).
const limitesDelNodo = (s) => (n) => {
  if (n === null) return null;
  if (s.min !== null && s.min !== undefined && n < s.min) return L("Mínimo ", "Minimum ") + s.min + (s.unit ? "\u00a0" + s.unit : "");
  if (s.max !== null && s.max !== undefined && n > s.max) return L("Máximo ", "Maximum ") + s.max + (s.unit ? "\u00a0" + s.unit : "");
  if ((s.min === null || s.min === undefined) && n < 0) return L("No puede ser negativo", "It cannot be negative");
  return null;
};
// El cebado se suma a los minutos pedidos: si eso pasa del máximo abierta del nodo, la zona se corta antes de terminar.
const excedeMaximo = (minutos, cebadoS, maxAbiertaS) => maxAbiertaS > 0 && minutos * 60 + cebadoS > maxAbiertaS;
const MAXIMO_ZONA_SUGERIDO_S = 120;
const COMPRESOR_PISO_S = 180;
const ROLES_COMPRESOR = ["deshumidificador", "aire"];
// "Salida 2 min apagado" -> {salida: 2, campo: "min apagado"}; "Zona max abierta" -> {campo: "zona max abierta"}.
function campoAjuste(nombre) {
  const m = /^salida (\d+) (.+)$/i.exec(nombre);
  return m ? {salida: Number(m[1]), campo: m[2].toLowerCase()} : {campo: nombre.toLowerCase()};
}
// Reglas de dominio de un ajuste; `hermano(nombre)` da el valor escrito en otro ajuste del mismo equipo (o null),
// `compresor()` dice si la salida es de un compresor (rol deshumidificador o aire).
function reglaDominio(nombre, hermano, compresor) {
  const {salida, campo} = campoAjuste(nombre);
  return (n) => {
    if (n === null) return null;
    if (campo === "zona max abierta") {
      if (n === 0) return L("0 bloquea la zona: no abre nunca. Ingresar el máximo de segundos que puede estar abierta.", "0 blocks the zone: it never opens. Enter the maximum seconds it can stay open.");
      const min = Math.max(30, hermano("zona min abierta") ?? 0);
      if (n < min) return L("Tiene que ser al menos el mínimo abierta (", "It must be at least the minimum open (") + min + "\u00a0s).";
    }
    if (campo === "zona min abierta") {
      const max = hermano(campo.replace("min", "max"));
      if (max === 0) return L("Primero configurar el máximo de la zona.", "Set the zone maximum first.");
      if (max !== null && n > max) return L("No puede superar el máximo de la zona (", "It cannot exceed the zone maximum (") + max + "\u00a0s).";
    }
    if (salida && campo === "min apagado" && compresor() && n < COMPRESOR_PISO_S)
      return L("Un compresor (deshumidificador o aire) necesita ", "A compressor (dehumidifier or air conditioner) needs ") + COMPRESOR_PISO_S + L("\u00a0s apagado como mínimo.", " s off at least.");
    if (salida && campo === "max prendido" && n > 0) {
      const min = hermano("salida " + salida + " min prendido");
      if (min !== null && n < min) return L("Con tope, tiene que ser al menos el mínimo prendido (", "With a cap, it must be at least the minimum on (") + min + "\u00a0s).";
    }
    if (salida && campo === "descanso") {
      const min = hermano("salida " + salida + " min apagado");
      if (min !== null && n < min) return L("El descanso no puede ser menor que el mínimo apagado (", "The rest cannot be less than the minimum off (") + min + L("\u00a0s): ingresar ", " s): enter ") + min + L(" o más.", " or more.");
    }
    return null;
  };
}
// Duty máximo de una salida: prendido hasta el tope de marcha y descanso (el mayor entre el descanso y el mínimo apagado).
function dutyMaximo(maxPrendidoS, descansoS, minApagadoS) {
  if (!(maxPrendidoS > 0)) return null;
  const descanso = Math.max(descansoS || 0, minApagadoS || 0);
  return {duty: maxPrendidoS / (maxPrendidoS + descanso), descanso};
}
// Tope de marcha por duty: el usuario elige un % y una ventana, y la web lo pasa a los dos números del nodo. El descanso
// no baja del mínimo apagado.
const DUTY_ALTO = 95;
function dutyANumeros(pct, ventanaMin, minApagadoS) {
  const v = ventanaMin * 60;
  return {max: Math.round(v * pct / 100), descanso: Math.max(Math.round(v * (100 - pct) / 100), minApagadoS || 0)};
}
// Inverso: si los números del nodo salen de un % entero y una ventana en minutos enteros, los devuelve.
function numerosADuty(maxS, descansoS, minApagadoS) {
  if (!(maxS > 0) || !(descansoS >= 0)) return null;
  const total = maxS + descansoS;
  if (total % 60 !== 0) return null;
  const pct = Math.round(maxS / total * 100);
  if (pct < 1 || pct > 99) return null;
  const r = dutyANumeros(pct, total / 60, minApagadoS);
  return r.max === maxS && r.descanso === descansoS ? {pct, ventana: total / 60} : null;
}
const GRUPOS_AJUSTES = [[L("Zonas", "Zones"), /^zona/i], [L("Bomba", "Pump"), /^bomba/i], [L("Lámparas", "Lamps"), /lámparas/i], [L("Luces", "Lights"), /^rampa luces$/i]];
const ETIQUETAS_SALIDA = {"min prendido": L("Mínimo prendido", "Minimum on"), "min apagado": L("Mínimo apagado", "Minimum off"), "max prendido": L("Marcha acumulada", "Accumulated running"), descanso: L("Descanso", "Rest")};
// Claves del firmware, sin unidad ni rótulo traducido. Los canales comparten la misma explicación.
const AYUDAS_AJUSTES_EQUIPO = {
  "CO2 tope por hora": L("Segundos totales de válvula abierta en cualquier período de 60 minutos; no es la duración de cada pulso.", "Total seconds with the valve open in any 60-minute period; this is not the length of each pulse."),
  "CO2 pulso máximo": L("Lo más que queda abierta la válvula en cada apertura, aunque el master no la cierre. El pulso del ambiente de CO₂ no puede pasar de esto.", "The longest the valve stays open on each opening, even if the master does not close it. The CO₂ climate pulse cannot exceed this."),
  "Puerta corta CO2": L("Marcada, abrir la puerta cierra la válvula y bloquea nuevas aperturas hasta cerrarla. Sin lectura de puerta tampoco permite abrir.", "When ticked, opening the door closes the valve and blocks further openings until the door is closed. No door reading also blocks opening."),
  "Invertir puerta": L("Invierte la lectura para adaptarla al contacto de puerta. En Potencia WROOM, con pull-up externo, al invertirla un cable cortado puede leerse como puerta cerrada. Verificar la lectura con la puerta abierta y cerrada.", "Reverses the reading to match the door contact. On Potencia WROOM, with its external pull-up, reversing it can make a broken wire read as a closed door. Check the reading with the door open and closed."),
  "Escalonar lámparas": L("Enciende el grupo Lámparas de a una, con la espera configurada entre lámparas. Sin marcar no hay espera.", "Turns on the Lamps group one lamp at a time, with the configured delay between lamps. Unticking removes that delay."),
  "Salida N en Lámparas": L("Incluye o excluye este canal del grupo de alimentación Lámparas. No equivale a la función Luz.", "Includes or excludes this channel from the Lamps power supply group. This is separate from the Light function."),
  "Rampa luces": L("Duración de las transiciones de brillo al encender y apagar. También se usa para órdenes de brillo del master que no indiquen su propia transición.", "Length of brightness transitions when turning on and off. Also used for brightness commands from the master that do not specify their own transition.")
};
const AYUDA_TOPE_MARCHA = L("Tiempo fija la marcha acumulada máxima y el descanso. Duty convierte porcentaje y ventana en esos tiempos: 90 % y 60 min dan 54 min de marcha y 6 min de descanso. El mínimo apagado puede aumentar el descanso. No garantiza una cuota de encendido en cada ventana móvil.", "Time sets the maximum accumulated running and rest. Duty converts a percentage and window into those times: 90% and 60 min give 54 min of running and 6 min of rest. Minimum off can increase the rest. It does not guarantee an on-time allowance in each rolling window.");
const NOTA_MARCHA_ACUMULADA = L("La marcha se suma entre encendidos y se reinicia al completar el Descanso con la salida continuamente apagada. 0 significa sin tope.", "Running time adds up across activations and resets after the output stays off continuously for the Rest time. 0 means no cap.");

// Espera a que /devices muestre el valor nuevo del ajuste: recién ahí el nodo lo confirmó.
async function esperarAjusteEquipo(id, entity, valor, intentos = 20) {
  for (let i = 0; i < intentos; ++i) {
    const {devices} = await api("devices");
    if (devices.find((e) => e.id === id)?.settings?.find((a) => a.entity === entity)?.value === valor) return;
    await new Promise((r) => setTimeout(r, 200));
  }
  throw new Error(L("El equipo todavía no confirmó el valor.", "The device has not confirmed the value yet."));
}
// Manda los ajustes en orden, esperando cada uno. Corta en el primero que falla: devuelve {aplicados, fallo: {cambio, error}}.
// loEscribeElMaster: ese valor lo manda el master al guardar las salidas; acá sólo se espera, hasta 15 s.
async function escribirAjustesEquipo(id, cambios) {
  const aplicados = [];
  for (const c of cambios) {
    try {
      if (!c.loEscribeElMaster) await api("devices/setting", {device: id, entity: c.entity, value: c.value});
      await esperarAjusteEquipo(id, c.entity, c.value, c.loEscribeElMaster ? 75 : undefined);
      aplicados.push(c);
    } catch (error) { return {aplicados, fallo: {cambio: c, error}}; }
  }
  return {aplicados, fallo: null};
}
// Ajustes que en una Potencia viven en otra pieza (bornera, bloque Luz o fila Puerta) y no se repiten en Avanzado.
function ajusteFueraDeAvanzado(d, s) {
  if (!esPotencia(d)) return false;
  const vistas = d.seen || [];
  if (/^switch\/Salida \d+ NC$/.test(s.entity)) return true;
  if (vistas.includes("binary_sensor/Puerta") && (s.entity === "switch/Invertir puerta" || s.entity === "switch/Puerta corta CO2")) return true;
  if (!conBloqueLuz(d, vistas)) return false;
  return /^switch\/Salida \d+ en Lámparas$/.test(s.entity) || AJUSTE_ESCALONAR.test(s.name || "") || AJUSTE_ESPERA_LAMPARAS.test(s.name || "");
}

function avanzado(d, room, conexion, claves, soloGrupos = false) {
  const settings = (d.settings || []).filter((s) => !ajusteFueraDeAvanzado(d, s));
  const filas = new Map();  // nombre en minúsculas -> input
  const validadores = [];
  const avisos = [];        // se recalculan con cada cambio (duty)
  const sincronizadores = [];  // en modo duty, escriben los dos números del nodo antes de validar
  const revalidar = () => { sincronizadores.forEach((f) => f()); validadores.forEach((x) => x.refresh()); avisos.forEach((f) => f()); };
  const informado = (nombre) => settings.find((s) => s.name.toLowerCase() === nombre)?.value ?? null;
  const hermano = (nombre) => { const i = filas.get(nombre); return i ? fval(i) : informado(nombre); };
  // Salida N -> cómo se llama en la sala (sale de su clave o rol, nunca la clave cruda) y su rol.
  const enlaceSalida = (n) => d.links.find((l) => l.entity === "switch/Salida " + n);
  const rolDe = (n) => (enlaceSalida(n) || {}).role || "";

  // Cada grupo (una salida, Zonas, Bomba, Otros) tiene su propio validator y un solo Guardar: un rojo bloquea sólo a su grupo,
  // y Guardar manda, en orden, los ajustes del grupo que cambiaron.
  // Lo sin guardar: cada entrada se compara con su base (lo último guardado).
  const todosLosGrupos = [];
  const nuevoGrupo = () => { const g = {v: validator(), entradas: []}; validadores.push(g.v); todosLosGrupos.push(g); return g; };
  const valorDe = (input) => input.type === "checkbox" ? (input.checked ? 1 : 0) : input.tagName === "SELECT" ? input.value : fval(input);
  const campoDe = (g, s, input, regla, etiqueta) => {
    if (typeof s.entity === "string" && s.entity) input.dataset.campo = s.entity;
    g.entradas.push({s, input, base: valorDe(input)});
    input.addEventListener("input", () => { limpiarMarcaAjuste(input); if (g.boton) g.boton.textContent = T.guardar; revalidar(); });
    input.addEventListener("change", () => limpiarMarcaAjuste(input));
    const canonico = (s.entity?.split("/").slice(1).join("/") || s.name).replace(/^(Salida )\d+( en Lámparas)$/, "$1N$2");
    const textoAyuda = AYUDAS_AJUSTES_EQUIPO[canonico];
    // Un switch de configuración es un tilde (1 prendido, 0 apagado): sin número que validar.
    if (input.type === "checkbox") {
      const label = h("label", {class: "chk"}, input, inicial(etiqueta || s.name), textoAyuda ? ayuda(textoAyuda, inicial(etiqueta || s.name)) : null);
      return label;
    }
    if (input.tagName === "SELECT") return field(etiqueta || s.name, input, textoAyuda);
    g.v.check(input, regla);
    return field((etiqueta || s.name) + (s.unit ? " (" + s.unit + ")" : ""), input, textoAyuda);
  };
  const limpiarMarcaAjuste = (input) => {
    input.removeAttribute("data-ajuste-fallo");
    input.closest("div")?.querySelector(":scope > [data-ajuste-fallo='nota']")?.remove();
  };
  const marcarFalloAjuste = (input, mensaje) => {
    limpiarMarcaAjuste(input);
    input.setAttribute("data-ajuste-fallo", "");
    const caja = input.closest("div") || input.parentElement;
    caja.append(h("p", {class: "nota warn", "data-ajuste-fallo": "nota"}, L("No se aplicó: ", "Not applied: ") + mensaje));
  };
  const esperarAjusteZona = (s, valor) => esperarAjusteEquipo(d.id, s.entity, valor);
  const botonDe = (g, antes) => {
    const boton = g.v.guard(h("button", {}, T.guardar));
    g.boton = boton;
    boton.addEventListener("click", async () => {
      if (antes) antes();
      if (!g.v.refresh()) return;
      // Lo deshabilitado (la espera con el escalonado apagado) no se manda.
      const cambios = g.entradas.filter((e) => !e.input.disabled && valorDe(e.input) !== e.base);
      if (!cambios.length) { toast(L("No hay cambios para guardar", "There are no changes to save")); return; }
      const minZona = cambios.find((e) => e.s.name.toLowerCase() === "zona min abierta");
      const maxZona = cambios.find((e) => e.s.name.toLowerCase() === "zona max abierta");
      const primero = minZona && maxZona ? (valorDe(maxZona.input) > maxZona.base ? maxZona : minZona) : null;
      if (primero) cambios.unshift(...cambios.splice(cambios.indexOf(primero), 1));
      const aplicados = [];
      for (const e of cambios) {
        limpiarMarcaAjuste(e.input);
        try {
          const valor = valorDe(e.input);
          await api("devices/setting", {device: d.id, entity: e.s.entity, value: valor});
          if (e === primero || e === maxZona) await esperarAjusteZona(e.s, valor);
          e.base = valor;
          aplicados.push(e.s.name);
        } catch (err) {
          marcarFalloAjuste(e.input, err.message);
          const aplicado = aplicados.length ? L("Se aplicaron: ", "Applied: ") + aplicados.join(", ") + ". " : "";
          toast(aplicado + L("No se aplicó: ", "Not applied: ") + e.s.name + ". " + err.message);
          return;
        }
      }
      toast(L("Se aplicaron: ", "Applied: ") + aplicados.join(", "));
      if (maxZona) boton.textContent = L("Guardado", "Saved");
    });
    return boton;
  };

  // Botón de configuración (kind button): un press, no un valor, así que no entra en Guardar. Calibrar CO2 pregunta antes si
  // el sensor está al aire libre; los demás piden confirmación. El valor viaja en 1 y el nodo no lo usa.
  const acciones = [];
  const accionDe = (s) => {
    const nota = h("p", {class: "mute"});
    nota.hidden = true;
    const mostrar = (texto) => { nota.textContent = texto; nota.hidden = false; };
    const apretar = async (alOk) => {
      try { await api("devices/setting", {device: d.id, entity: s.entity, value: 1}); alOk(); }
      catch (err) { toast(err.message); }
    };
    let pregunta = null;
    const boton = h("button", {type: "button", class: "ghost"}, s.name);
    boton.addEventListener("click", () => {
      if (pregunta) return;
      if (s.name !== "Calibrar CO2") {
        confirmarAqui(boton, L("¿Apretar «", "Press «") + s.name + L("» en el nodo?", "» on the node?"), L("Apretar", "Press")).then((ok) => { if (ok) apretar(() => toast(L("Pedido enviado", "Request sent"))); });
        return;
      }
      const si = h("button", {type: "button"}, L("Sí", "Yes")), no = h("button", {type: "button", class: "ghost"}, "No");
      const cerrar = () => { pregunta.remove(); pregunta = null; };
      si.addEventListener("click", () => {
        cerrar();
        apretar(() => mostrar(L("Pedido enviado. Si la lectura no baja a ~400 ppm en un minuto, el nodo la rechazó: tiene que estar entre 350 y 550 ppm y estable 3 min (20 con MH-Z19).", "Request sent. If the reading does not drop to ~400 ppm within a minute, the node rejected it: it has to be between 350 and 550 ppm and steady for 3 min (20 with MH-Z19).")));
      });
      no.addEventListener("click", () => {
        cerrar();
        mostrar(L("Llevarlo al exterior o ventilar bien la sala, esperar a que la lectura se estabilice y volver a tocar.", "Take it outside or air the room out thoroughly, wait for the reading to settle and press again."));
      });
      pregunta = h("div", {}, h("p", {class: "mute"}, L("¿El sensor está al aire libre?", "Is the sensor in the open air?")), h("div", {class: "row"}, si, no));
      boton.after(pregunta);
    });
    return h("div", {class: "sub", "data-campo": s.name === "Calibrar CO2" ? CAMPO_CALIBRAR_CO2 : null}, boton, nota);
  };

  const grupos = new Map(GRUPOS_AJUSTES.map(([t]) => [t, {g: nuevoGrupo(), campos: []}]));
  const otros = {g: nuevoGrupo(), campos: []};
  const salidas = new Map();  // N -> ajustes de la salida por nombre de campo
  for (const s of settings) {
    // Lo sincroniza el master por rol; escribirlo reemplaza los cuatro tiempos propios del nodo.
    if (/^number\/Salida \d+ piso apagado$/i.test(s.entity)) continue;
    if (soloGrupos && (s.kind === "button" || !(GRUPOS_AJUSTES.some(([t, re]) => (t === GRUPOS_AJUSTES[0][0] || t === GRUPOS_AJUSTES[1][0]) && re.test(s.name)) || s.name === "Flotantes instalados"))) continue;  // pantalla Riego: Zonas, Bomba y flotantes, sin acciones
    if (s.kind === "button") { acciones.push(accionDe(s)); continue; }
    if (s.kind === "switch") {
      const tilde = h("input", {type: "checkbox", checked: s.value === 1});
      filas.set(s.name.toLowerCase(), tilde);
      const grupo = GRUPOS_AJUSTES.find(([, re]) => re.test(s.name));
      const destino = grupo ? grupos.get(grupo[0]) : otros;
      destino.campos.unshift(campoDe(destino.g, s, tilde));  // el tilde va arriba de los números del grupo
      destino.tildes = (destino.tildes || []).concat(tilde);
      continue;
    }
    // El puerto de la válvula se elige con la función «Válvula de CO₂» en el CH (Configurar salidas).
    if (s.kind === "select" && s.name === "Puerto de la válvula CO2") continue;
    if (s.kind === "select") {
      const input = h("select", {}, h("option", {value: "", disabled: true}, L("Elegir una opción", "Choose an option")),
        ...(s.options || []).map((o) => h("option", {value: o}, o)));
      input.value = s.value ?? "";
      if (input.selectedIndex < 0) input.value = "";
      if (!(s.options || []).length) input.disabled = true;
      otros.campos.push(campoDe(otros.g, s, input));
      continue;
    }
    const esMaxZona = s.name.toLowerCase() === "zona max abierta";
    if (esMaxZona && !soloGrupos) {
      grupos.get(GRUPOS_AJUSTES[0][0]).campos.push(h("p", {class: "mute"},
        L("Máximo de la zona: ", "Zone maximum: ") + (s.value == null ? L("sin dato", "no data") : dur(s.value)),
        " ", h("a", {class: "btn ghost chico", href: enlaceMaximoZona(d.id)}, L("Cambiar máximo", "Change maximum"))));
      continue;
    }
    const sugerido = esMaxZona && s.value === 0 ? Math.max(MAXIMO_ZONA_SUGERIDO_S, informado("zona min abierta") ?? 30) : null;
    const input = num(sugerido ?? s.value, s.step || "any");
    if (s.min !== null && s.min !== undefined) input.min = s.min;
    if (s.max !== null && s.max !== undefined) input.max = s.max;
    filas.set(s.name.toLowerCase(), input);
    const {salida} = campoAjuste(s.name);
    const regla = RULE.varias(RULE.requerido(L("Ingresar un número", "Enter a number")), limitesDelNodo(s),
      reglaDominio(s.name, hermano, () => ROLES_COMPRESOR.includes(rolDe(salida))));
    if (salida) {
      if (!salidas.has(salida)) salidas.set(salida, {});
      salidas.get(salida)[campoAjuste(s.name).campo] = {s, input, regla};
      continue;
    }
    const grupo = GRUPOS_AJUSTES.find(([, re]) => re.test(s.name));
    const destino = grupo ? grupos.get(grupo[0]) : otros;
    destino.campos.push(campoDe(destino.g, s, input, regla));
    if (esMaxZona) destino.campos.push(h("p", {class: "mute"},
      L("Este máximo se comparte entre todas las zonas de ", "This maximum is shared by all zones of ") + nombreEquipo(d) + "."));
    if (sugerido !== null) {
      destino.g.entradas.at(-1).base = s.value;
      destino.campos.push(h("p", {class: "mute"}, L("Máximo sugerido: ", "Suggested maximum: ") + dur(sugerido) + L(" · Guardar lo aplica al equipo.", " · Save applies it to the device.")));
    }
    destino.numeros = (destino.numeros || []).concat(input);
  }
  // Lámparas: la espera entre lámparas sólo cuenta si el escalonado está tildado (apagado, las lámparas prenden juntas).
  const lamparas = grupos.get(L("Lámparas", "Lamps"));
  for (const tilde of lamparas.tildes || []) {
    const esperas = lamparas.numeros || [];
    const aplicar = () => { esperas.forEach((i) => { i.disabled = !tilde.checked; }); revalidar(); };
    tilde.addEventListener("change", aplicar);
    esperas.forEach((i) => { i.disabled = !tilde.checked; });
  }

  // Protecciones de una salida: mínimo prendido, mínimo apagado, tope de marcha (por tiempo o por duty) y descanso,
  // dentro de un Avanzado propio, cerrado de fábrica, con un solo Guardar.
  const bloqueSalida = (n, campos) => {
    const g = nuevoGrupo();
    const c = (nombre) => campos[nombre];
    const filasSalida = ["min prendido", "min apagado"].filter(c).map((nombre) => campoDe(g, c(nombre).s, c(nombre).input, c(nombre).regla, ETIQUETAS_SALIDA[nombre]));
    const tope = c("max prendido"), descanso = c("descanso");
    let modo = null, cajaTiempo = null, cajaDuty = null;
    let descansoEscrito = () => hermano("salida " + n + " descanso") || 0;
    const sincronizar = () => sincronizadores.forEach((f) => f());
    if (tope && descanso) {
      const minApagado = () => hermano("salida " + n + " min apagado") || 0;
      const inicial = numerosADuty(fval(tope.input), fval(descanso.input), minApagado());
      modo = select({tiempo: L("Tiempo máximo", "Maximum time"), duty: L("Duty máximo (%)", "Maximum duty (%)")}, inicial ? "duty" : "tiempo");
      const pct = num(inicial ? inicial.pct : 90, "1");
      const ventana = num(inicial ? inicial.ventana : 60, "1");
      const enDuty = () => modo.value === "duty";
      const derivados = () => {
        const p = fval(pct), w = fval(ventana);
        return p !== null && w !== null && p >= 1 && p <= 99 && w > 0 ? dutyANumeros(p, w, minApagado()) : null;
      };
      // El descanso pedido (antes de subirlo al mínimo apagado): en duty sale del % y la ventana.
      descansoEscrito = () => {
        const p = fval(pct), w = fval(ventana);
        return enDuty() && p !== null && w !== null ? Math.round(w * 60 * (100 - p) / 100) : (fval(descanso.input) || 0);
      };
      sincronizadores.push(() => {
        const r = enDuty() ? derivados() : null;
        if (r) { tope.input.value = String(r.max); descanso.input.value = String(r.descanso); }
      });
      const reglaPct = RULE.varias(RULE.requerido(L("Ingresar el porcentaje", "Enter the percentage")), RULE.entre(1, 99, "\u00a0%"),
        () => {
          const r = derivados();
          const minP = hermano("salida " + n + " min prendido");
          return r && minP !== null && r.max < minP
            ? L("El tiempo prendido que sale (", "The resulting on time (") + r.max + L("\u00a0s) es menor que el mínimo prendido (", " s) is less than the minimum on (") + minP + L("\u00a0s): subir el % o la ventana.", " s): raise the % or the window.") : null;
        },
        RULE.avisar((x) => x > DUTY_ALTO, L("Más de ", "More than ") + DUTY_ALTO + L("\u00a0%: la salida casi no descansa", " %: the output hardly rests")));
      const reglaVentana = RULE.varias(RULE.requerido(L("Ingresar la ventana en minutos", "Enter the window in minutes")), RULE.mayorQue(0, L("La ventana tiene que ser mayor que 0", "The window must be greater than 0")),
        () => {
          const r = derivados();
          if (!r) return null;
          if (tope.s.max !== null && tope.s.max !== undefined && r.max > tope.s.max) return L("Con esa ventana el tiempo prendido (", "With that window, the on time (") + r.max + L("\u00a0s) pasa del límite del nodo (", " s) goes over the node's limit (") + tope.s.max + L("\u00a0s): reducirla.", " s): make it smaller.");
          if (descanso.s.max !== null && descanso.s.max !== undefined && r.descanso > descanso.s.max) return L("Con esa ventana el descanso (", "With that window, the rest (") + r.descanso + L("\u00a0s) pasa del límite del nodo (", " s) goes over the node's limit (") + descanso.s.max + L("\u00a0s): reducirla.", " s): make it smaller.");
          return null;
        });
      g.v.check(pct, reglaPct);
      g.v.check(ventana, reglaVentana);
      for (const i of [pct, ventana]) i.addEventListener("input", revalidar);
      cajaDuty = h("div", {class: "grid2"}, field(L("Duty máximo (%)", "Maximum duty (%)"), pct), field(L("Ventana (min)", "Window (min)"), ventana));
      cajaTiempo = h("div", {}, campoDe(g, tope.s, tope.input, tope.regla, ETIQUETAS_SALIDA["max prendido"]),
        campoDe(g, descanso.s, descanso.input, descanso.regla, ETIQUETAS_SALIDA.descanso));
      const mostrar = () => { cajaDuty.hidden = !enDuty(); cajaTiempo.hidden = enDuty(); };
      modo.addEventListener("change", () => { mostrar(); revalidar(); });
      mostrar();
    }
    const resto = Object.keys(campos).filter((k) => !ETIQUETAS_SALIDA[k]).map((k) => campoDe(g, campos[k].s, campos[k].input, campos[k].regla));
    const nota = h("p", {class: "mute", id: "duty-salida-" + n});
    avisos.push(() => {
      const on = hermano("salida " + n + " max prendido");
      const r = dutyMaximo(on, hermano("salida " + n + " descanso"), hermano("salida " + n + " min apagado"));
      nota.classList.remove("nota", "warn");
      if (!r) {
        nota.hidden = false;
        nota.textContent = NOTA_MARCHA_ACUMULADA + " " + L("Sin tope de marcha acumulada: el duty no queda acotado.", "No cap on accumulated running: the duty is not bounded.");
        return;
      }
      nota.hidden = false;
      const aprox = "≈ " + Math.round(r.duty * 100) + "\u00a0%";
      nota.textContent = r.descanso > descansoEscrito()
        ? L("El descanso sube a ", "The rest goes up to ") + r.descanso + L("\u00a0s por el mínimo apagado → ", " s because of the minimum off → ") + aprox
        : aprox + L(" con ", " with ") + segs(on) + L(" prendido y ", " on and ") + segs(r.descanso) + L(" de descanso", " of rest");
      nota.textContent += " · " + NOTA_MARCHA_ACUMULADA;
      if (r.duty > DUTY_ALTO / 100) { nota.classList.add("nota", "warn"); nota.textContent += L(" · más de ", " · more than ") + DUTY_ALTO + L("\u00a0%: la salida casi no descansa.", " %: the output hardly rests."); }
    });
    const resumen = sumFlecha(L("Avanzado", "Advanced")), resumenTxt = resumen.firstChild;
    avisos.push(() => {
      const errores = g.v.errors;
      resumenTxt.textContent = errores ? L("Avanzado · hay ", "Advanced · ") + (errores === 1 ? L("un valor", "one value") : errores + L(" valores", " values")) + L(" para corregir", " to fix") : L("Avanzado", "Advanced");
      resumen.classList.toggle("mal", errores > 0);
    });
    return h("details", {class: "avanzado-salida", id: "salida-" + n}, resumen,
      h("div", {class: "sub"}, filasSalida, modo ? [field(L("Tope de marcha", "Running cap"), modo, AYUDA_TOPE_MARCHA), cajaTiempo, cajaDuty] : null, resto, nota, botonDe(g, sincronizar)));
  };

  const secciones = [];
  for (const [titulo, {g, campos}] of grupos) if (campos.length) secciones.push(h("div", {}, h("h3", {}, titulo), h("div", {class: "sub"}, campos, g.entradas.length ? botonDe(g) : null)));
  for (const [n, campos] of [...salidas].sort((a, b) => a[0] - b[0])) {
    const enlace = enlaceSalida(n);
    const funcion = enlace ? funcionDeSalida(enlace) : "";
    const titulo = "CH" + n + (funcion ? " · " + funcion : "");
    secciones.push(h("div", {}, h("h3", {}, titulo), bloqueSalida(n, campos)));
  }
  if (otros.campos.length) secciones.push(h("div", {}, h("h3", {}, L("Otros", "Others")), h("div", {class: "sub"}, otros.campos, botonDe(otros.g))));

  const el = h("details", {class: "avanzado"}, sumFlecha(L("Avanzado", "Advanced")),
    h("details", {class: "protecciones", open: true}, sumFlecha(L("Protecciones", "Protections")), secciones.length ? secciones : h("p", {class: "mute"}, L("El equipo no informa ajustes de protección.", "The device does not report protection settings."))),
    acciones.length ? h("div", {}, h("h3", {}, L("Acciones", "Actions")), acciones) : null,
    conexion ? h("details", {class: "conexion"}, sumFlecha(L("Conexión", "Connection")), conexion) : null,
    claves ? h("details", {class: "claves"}, sumFlecha(L("Claves", "Keys")), claves) : null);
  if (soloGrupos) el.setAttribute("data-abrir", "");
  el._refresh = revalidar;  // después de dibujar: los inputs recién montados se validan (Zona max 0 nace en rojo)
  // Lo que Guardar todavía no mandó: cada ajuste distinto de su base. Guardar el grupo lo vuelve a su base.
  el._pendientes = () => [
    ...todosLosGrupos.flatMap((g) => g.entradas.filter((e) => !e.input.disabled && valorDe(e.input) !== e.base).map((e) => [e.s.entity, valorDe(e.input)]))];
  return el;
}

