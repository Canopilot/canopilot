// Riego (#riego): nota, ahora (regar, detener) y hoy. Riego config (#riego-config): zonas (programas, calibración, instalación), ajustes de bomba y zonas, y probar.
// Programas y fases se piden al entrar. Estado y equipos se releen en cada tick: el máximo, la mudez y la válvula efectiva
// siguen al master. Con el foco en un campo no se rehacen los inputs; el bloqueo sí se vuelve a aplicar.
async function pantallaRiego(gen = generation) { return pantallaRiegoVista(gen, "riego"); }
async function pantallaRiegoConfig(gen = generation) { return pantallaRiegoVista(gen, "riego-config"); }
async function pantallaRiegoVista(gen, vista) {
  const config = vista === "riego-config";
  const pedido = new URLSearchParams(location.hash.split("?")[1] || "");
  const [{devices}, programas, {phases}, room] = await Promise.all([api("devices"), api("irrigation/programs"), api("phases"), api("room")]);
  if (gen !== generation) return;
  let salidaDe = elegirZonas(devices, null);
  const ancla = anclaDesdeRuta(rutaActual);
  const ajusteInstalado = ["flow_ml_min", "prime_s"].includes(ancla?.campo) && salidaDe.has(Number(ancla.objeto));
  const instalacion = config && (rutaActual === "riego-config/instalacion" || pedido.get("campo") === "zona-max" || pedido.get("parte") === "calibracion" || ajusteInstalado);
  const pestana = !config ? "hoy" : instalacion ? "instalacion" : "programas";
  const navegacion = h("nav", {class: "riego-pestanas pestanas-vista", "aria-label": L("Secciones de Riego", "Irrigation sections")},
    [["hoy", "#riego", L("Hoy", "Today")], ["programas", "#riego-config", L("Programas", "Programs")],
      ["instalacion", "#riego-config/instalacion", L("Instalación", "Installation")]].map(([id, href, titulo]) =>
      h("a", {href, class: "btn", "aria-current": id === pestana ? "page" : null}, titulo)));
  const esRiego = (l) => ROL_RIEGO.test(l.role || "");
  let catalogo = devices;
  let clavesRiego = new Set(catalogo.flatMap((d) => (d.links || []).filter(esRiego).map((l) => l.key)));
  const tomarCatalogo = (dev, s) => {
    catalogo = Array.isArray(dev) ? dev : (dev?.devices || []);
    salidaDe = elegirZonas(catalogo, s?.irrigation?.outputs);
    clavesRiego = new Set(catalogo.flatMap((d) => (d.links || []).filter(esRiego).map((l) => l.key)));
  };
  const co2 = new Set(devices.flatMap((d) => d.links.filter((l) => l.role === "co2_valvula").map((l) => l.key)));
  const zonasNum = () => [...salidaDe.keys()];
  // Preparación por zona (GET /irrigation/zones): se relee con el estado en cada tick. null = master sin la ruta.
  let zonasRiego = null;
  const leerZonasRiego = () => api("irrigation/zones").catch(() => null);
  const prepZona = (n) => preparacionZona(zonasRiego, n);
  // Una zona nueva nace de asignar su válvula: «Agregar zona» y «Asignar» llevan a Configurar salidas del equipo de riego.
  const destinoAsignar = () => {
    const nodos = catalogo.filter((d) => familiaDe(d) === "riego"), u = nodos.length === 1 ? nodos[0] : null;
    return !u ? "#dispositivos" : hashAncla("dispositivos", u.id) + (salidasConfigurablesDeEquipo(u).length ? "?configurar-salidas=" + encodeURIComponent(u.id) : "");
  };
  // Programa guardado por zona (o el de fabrica): incluye las zonas con programa aunque no tengan salida, para que el POST no las pise.
  const enServidor = new Map((programas.zones || []).map((p) => [p.zone, p]));
  const guardados = new Map([...new Set([...zonasNum(), ...enServidor.keys()])].map((n) => [n, enServidor.get(n) || programaDefecto(n)]));
  // El general sigue siendo el fallback. Una fase ausente no tiene programa propio.
  const porFase = new Map(Object.entries(programas.phase_programs || {}).map(([nombre, p]) => [nombre,
    new Map((p.zones || []).map((q) => [q.zone, q]))]));
  let porFaseActivo = programas.programs_by_phase === true, alcance = "", faseActual = "";
  const guardadosDe = (fase = "") => fase ? (porFase.get(fase) || guardados) : guardados;
  const programaDe = (n, fase = "") => guardadosDe(fase).get(n) || programaDefecto(n);
  const programaGeneral = (n) => programaDe(n);
  // Sin programa: el master dice que la zona nunca se programó (programmed: false) o no la trae. Una zona guardada apagada con
  // el bloque de fábrica tiene programa: lo distingue el master, la web no lo deduce de los valores.
  const sinProgramaGuardado = (q, n) => q.programmed === false || (q.programmed === undefined && !enServidor.has(n));
  // En una fase sólo cambian pulsos, unidad y activación: la instalación no forma parte de su borrador.
  const comparable = (q, fase) => {
    const p = canonico(q);
    if (fase) { delete p.flow_ml_min; delete p.prime_s; }
    return p;
  };
  const clavePrograma = (fase, n) => JSON.stringify([fase, n]);
  const prefijoDraft = (fase, n) => fase ? `fase-riego:${encodeURIComponent(fase)}:zona:${n}:` : `zona:${n}:`;
  const limpiarDraft = (fase, n) => {
    const pre = prefijoDraft(fase, n);
    for (const k of Object.keys(drafts)) if (k.startsWith(pre)) delete drafts[k];
  };
  // Zonas mostradas: las que tienen salida o programa activo, y las que se agregan con "Agregar zona" (hasta 8). La 1 no es fija.
  const mostradasPorFase = new Map();
  const mostradas = () => {
    if (!mostradasPorFase.has(alcance)) mostradasPorFase.set(alcance,
      new Set([...zonasNum(), ...[...guardadosDe(alcance).values()].filter((p) => p.enabled).map((p) => p.zone)]));
    return mostradasPorFase.get(alcance);
  };
  const caudal = (n) => Number(programaGeneral(n).flow_ml_min) || 0;
  const cebadoGuardado = (n) => Number(programaGeneral(n).prime_s) || 0;
  // Los ajustes se arman una vez: el tick no los rehace, así lo que se tipeó y no se guardó sobrevive.
  const ajustes = devices.filter((d) => d.links.some(esRiego)).map((d) => ({d, el: avanzado(d, room, null, null, true)}));
  // Una sola barra para todas las zonas: cada tarjeta registra su programa (armar) y la barra guarda las que tienen cambios.
  const vig = vigilar(null, {});
  const formularios = new Map();
  // La barra y el Guardar de cada zona mandan la lista entera. Si se cruzan, el último pisa al otro y los dos dicen guardado.
  let guardandoPrograma = false;
  const tomarGuardado = () => {
    if (guardandoPrograma) {
      toast(L("Hay un guardado de riego en curso.", "An irrigation save is already in progress."));
      return false;
    }
    guardandoPrograma = true;
    return true;
  };
  // El POST lleva la foto fresca del master y, encima, sólo las zonas de este pedido.
  // Una zona que no se editó sale como está ahora en el master, no como estaba al abrir la pantalla.
  const cuerpoProgramas = (fresco, nuevos, activo) => {
    // programmed viaja tal como lo dio el master; la zona que se guarda en Programas queda programada.
    const mapaDe = (zones) => new Map((zones || []).map((p) => [p.zone, typeof p.programmed === "boolean" ? {...canonico(p), programmed: p.programmed} : canonico(p)]));
    const programada = (q, previo) => !instalacion ? {...q, programmed: true} : typeof previo?.programmed === "boolean" ? {...q, programmed: previo.programmed} : q;
    const copiar = (mapa) => new Map([...mapa].map(([z, p]) => [z, {...p, blocks: (p.blocks || []).map((b) => ({...b}))}]));
    const general = mapaDe(fresco.zones);
    const fases = new Map(Object.entries(fresco.phase_programs || {}).map(([nombre, p]) => [nombre, mapaDe(p.zones)]));
    for (const [id, q] of nuevos) if (!formularios.get(id).fase) general.set(formularios.get(id).n, programada(q, general.get(formularios.get(id).n)));
    for (const [id, q] of nuevos) {
      const f = formularios.get(id);
      if (!f.fase) continue;
      if (!fases.has(f.fase)) fases.set(f.fase, copiar(general));
      fases.get(f.fase).set(f.n, programada(q, fases.get(f.fase).get(f.n)));
    }
    if (activo && !porFaseActivo) {
      for (const {name} of phases) if (!fases.has(name)) fases.set(name, copiar(general));
    }
    const zones = [...general.values()].sort((a, b) => a.zone - b.zone);
    const fisicos = new Map(zones.map((p) => [p.zone, p]));
    const zonaFase = (p) => ({...p, flow_ml_min: fisicos.get(p.zone)?.flow_ml_min || 0, prime_s: fisicos.get(p.zone)?.prime_s || 0});
    return {zones, programs_by_phase: activo,
      phase_programs: Object.fromEntries([...fases].map(([nombre, mapa]) => [nombre, {zones: [...mapa.values()].sort((a, b) => a.zone - b.zone).map(zonaFase)}]))};
  };
  const guardarProgramas = async (ids, activo = porFaseActivo) => {
    if (!tomarGuardado()) return;
    modoFase.disabled = true;
    pintarDisponibilidadMaster(modoFase);
    try {
      const nuevos = new Map(ids.map((id) => [id, formularios.get(id).armar()]));
      const fresco = await api("irrigation/programs");
      if (gen !== generation) return;
      const cuerpo = cuerpoProgramas(fresco, nuevos, activo);
      await api("irrigation/programs", cuerpo);
      if (gen !== generation) return;
      const cambioModo = activo !== porFaseActivo;
      porFaseActivo = activo;
      vig.guardado("programs_by_phase", JSON.stringify(activo));
      // La base local debe ser exactamente la foto enviada, incluso si se guardan general y fallback juntos.
      guardados.clear(); cuerpo.zones.forEach((q) => guardados.set(q.zone, q));
      porFase.clear(); Object.entries(cuerpo.phase_programs).forEach(([nombre, p]) => porFase.set(nombre, new Map(p.zones.map((q) => [q.zone, q]))));
      for (const [id, q] of nuevos) {
        const f = formularios.get(id);
        const foto = JSON.stringify(comparable(q, f.fase));
        vig.guardado(id, foto);
        // Un cambio posterior al toque conserva su borrador y queda pendiente.
        if (JSON.stringify(comparable(f.armar(), f.fase)) === foto) limpiarDraft(f.fase, f.n);
      }
      if (cambioModo) await draw();
      toast(!cambioModo && ids.length === 1 ? nombreZona(formularios.get(ids[0]).n) + L(": programa guardado", ": program saved") : L("Programas guardados", "Programs saved"));
    } catch (e) { toast(e.message); }
    finally {
      guardandoPrograma = false;
      if (modoFase._sinMaster) modoFase._sinMaster.disabled = false;
      modoFase.disabled = false;
      pintarDisponibilidadMaster(modoFase);
    }
  };
  const guardarTodas = () => guardarProgramas([...formularios.keys()].filter((id) => vig.sucio(id)), modoFase.checked);
  const barraCambios = barraGuardar(vig, guardarTodas, () => [...formularios.keys()].filter((id) => vig.sucio(id)).map((id) => {
    const f = formularios.get(id);
    return f.vr.refresh() && f.completo();
  }).every(Boolean));
  const selectorFase = select(Object.fromEntries([["", L("General", "General")], ...phases.map((p) => [p.name, nombreFase(p.name)])]), "");
  selectorFase.dataset.programaFase = "";
  const selectorCampo = field(L("Editando", "Editing"), selectorFase);
  selectorCampo.hidden = !porFaseActivo;
  selectorFase.addEventListener("change", () => { alcance = selectorFase.value; claveZonas = null; draw(); });
  const modoFase = requiereMaster(h("input", {type: "checkbox", checked: porFaseActivo, "data-programa-por-fase": ""}));
  vig.poner("programs_by_phase", () => modoFase.checked);
  modoFase.addEventListener("change", () => {
    const activo = modoFase.checked;
    alcance = activo ? (phases.find((p) => p.name === faseActual)?.name || phases[0]?.name || "") : "";
    selectorFase.value = alcance;
    selectorCampo.hidden = !activo;
    claveZonas = null;
    draw().catch((e) => toast(e.message));
  });
  const vigencia = h("div", {class: "riego-vigencia"});
  const opcionesPrograma = h("div", {class: "card", "data-riego": "programa"}, h("h2", {}, L("Programa", "Program")), vigencia,
    h("label", {class: "chk"}, modoFase, L("Programa por fase", "Program by phase")),
    h("p", {class: "mute"}, L("Apagado usa el general. Los programas de cada fase se conservan.", "When off, the general program is used. Each phase's programs are retained.")), selectorCampo);

  // Una tarjeta por zona mostrada, creada al primer uso y reusada en cada tick: el tick sólo actualiza su resumen, sus avisos y su estado.
  const tarjetas = new Map();
  const tarjetaDe = (n) => {
    const id = clavePrograma(alcance, n);
    if (!tarjetas.has(id)) tarjetas.set(id, tarjetaZona(n, alcance));
    return tarjetas.get(id);
  };
  const tarjetaZona = (n, fasePrograma) => {
    const idPrograma = clavePrograma(fasePrograma, n), preZona = prefijoDraft(fasePrograma, n);
    const guardados = guardadosDe(fasePrograma);
    const programaDe = (zona) => guardadosDe(fasePrograma).get(zona) || programaDefecto(zona);
    const viva = () => salidaDe.get(n) || null;
    const p = {...programaDe(n), ...(fasePrograma ? {flow_ml_min: programaGeneral(n).flow_ml_min, prime_s: programaGeneral(n).prime_s} : {})};
    const vr = validator();
    const prime = kept(preZona + "cebado", num(p.prime_s ?? 0, 1)); prime.dataset.campo = "prime_s";
    const flow = kept(preZona + "caudal", num(p.flow_ml_min ?? 0, 1)); flow.dataset.campo = "flow_ml_min";
    const activo = kept(preZona + "programa", select({si: L("Sí", "Yes"), no: "No"}, p.enabled ? "si" : "no")); activo.dataset.campo = "enabled";
    const unidad = kept(preZona + "unidad", select({s: L("segundos", "seconds"), ml: "ml"}, p.unit || "s")); unidad.dataset.campo = "unit";
    const titulo = h("h3", {}, nombreZona(n));
    const resumen = h("p", {class: "mute", "data-resumen": "programa"});
    const avisos = h("div", {});
    // Sin salida: el programa se guarda y no riega; el aviso lo dice y Regar y Probar quedan deshabilitados.
    const sinSalidaAviso = h("p", {class: "notice"}, L("Falta asignar ", "Still to assign ") + nombreZona(n) + L(": el programa se guarda pero no riega. ", ": the program is saved but does not irrigate. "), h("a", {class: "btn ghost chico", href: destinoAsignar()}, L("Asignar en Equipos", "Assign in Devices")));
    const ponerSinSalida = (hayValvula) => {
      if (hayValvula) sinSalidaAviso.remove();
      else if (!sinSalidaAviso.isConnected && !el.contains(sinSalidaAviso)) fila.after(sinSalidaAviso);
    };
    // ml sólo es usable con caudal: con caudal 0 la opción queda deshabilitada y el motivo a la vista (nodo propio: avisos lo reemplaza en pintar).
    const sinCaudal = h("p", {class: "mute"});
    const sincronizarMl = () => {
      const sin = !(Number(flow.value) > 0);
      [...unidad.options].find((o) => o.value === "ml").disabled = sin;
      sinCaudal.textContent = sin ? L("Sin caudal: ml no se puede usar hasta medirlo en Calibración.", "No flow rate: ml cannot be used until it is measured in Calibration.") : "";
    };
    sincronizarMl();
    flow.addEventListener("input", sincronizarMl);
    flow.addEventListener("change", sincronizarMl);
    vr.check(prime, RULE.noNegativo(L("El cebado no puede ser negativo", "The priming cannot be negative")));
    vr.check(flow, RULE.noNegativo(L("El caudal no puede ser negativo", "The flow rate cannot be negative")));
    vr.check(unidad, (u) => activo.value === "si" && u === "ml" && !(Number(flow.value) > 0) ? L("Con ml hace falta el caudal de la zona (se mide en Calibración)", "With ml the zone's flow rate is needed (measure it in Calibration)") : null, {text: true});
    // Una zona que nunca se programó (lo dice el master), con válvula o sin ella, arranca en blanco: el programa de fábrica no
    // pasa por elegido y Guardar pide cantidad y horario.
    const deFabrica = programaDefecto(n).blocks[0];
    const altaSinPrograma = !instalacion && sinProgramaGuardado(p, n);
    const bloqueVacio = {count: "", amount: "", start_min: "", every_min: ""};
    // Cada bloque tiene su id: un bloque quitado no deja valores colgados en la siguiente alta.
    const bloques = [];
    const completo = () => instalacion || bloques.every(({cant, riegos, desde, cada}) =>
      [cant, riegos, desde, cada].every((input) => input.value !== ""));
    let siguienteId = 0;
    const bloquesBox = h("div", {});
    // Bloque nuevo: arranca 60 min después del final del último (inicio + riegos × cada). Si pasa de 23.9 h (máximo del campo desde, 1434 min), arranca a la hora del último. Superponer no se bloquea: pintar avisa.
    const inicioNuevo = () => {
      const u = bloques[bloques.length - 1];
      const ini = Math.round(Number(u.desde.value) * 60), cada = Math.round(Number(u.cada.value) * 60), k = Number(u.riegos.value);
      if (!u.desde.value || !u.cada.value || !u.riegos.value || ![ini, cada, k].every(Number.isFinite)) return deFabrica.start_min;
      const fin = ini + k * cada + 60;
      return fin > 1434 ? ini : fin;
    };
    const botonAgregarBloque = h("button", {type: "button", class: "ghost", onclick: () => {
      if (bloques.length >= 8) return;
      const b = altaSinPrograma ? bloqueVacio : {...deFabrica, start_min: inicioNuevo()};
      const x = crearBloque(b);
      cargarBloque(x, b);
      bloques.push(x);
      renderBloques();
    }}, L("Agregar bloque", "Add block"));
    const enHoras = (min) => min === "" ? "" : min / 60;
    // Al copiar o agregar, reemplazar también el borrador que pueda haber quedado para ese id.
    const cargarBloque = (x, b) => {
      [[x.cant, b.amount], [x.riegos, b.count], [x.desde, enHoras(b.start_min)], [x.cada, enHoras(b.every_min)]]
        .forEach(([input, valor]) => { input.value = String(valor); input.dispatchEvent(new Event("input")); });
    };
    const crearBloque = (b) => {
      const id = siguienteId++, pre = preZona + `bloque:${id}:`;
      const cant = kept(pre + "cantidad", num(b.amount, 1));
      const riegos = kept(pre + "riegos", num(b.count, 1));
      const desde = kept(pre + "desde", num(enHoras(b.start_min), 0.25));
      const cada = kept(pre + "cada", num(enHoras(b.every_min), 0.25));
      for (const input of [cant, riegos, desde, cada]) input.required = true;
      vr.check(cant, RULE.varias(RULE.requerido(L("Ingresar cuánto regar", "Enter how much to irrigate")), RULE.mayorQue(0, L("Tiene que ser mayor que 0", "It must be greater than 0"))));
      vr.check(riegos, RULE.varias(RULE.requerido(L("Ingresar cuántos riegos", "Enter how many irrigations")), RULE.entre(1, 48, L(" riegos", " irrigations"))));
      vr.check(desde, RULE.varias(RULE.requerido(L("Ingresar desde cuándo", "Enter from when")), RULE.entre(0, 23.9, " h")));
      vr.check(cada, RULE.varias(RULE.requerido(L("Ingresar cada cuántas horas", "Enter every how many hours")), RULE.mayorQue(0, L("Tiene que ser mayor que 0", "It must be greater than 0"))));
      const tituloBloque = h("h4", {}, L("Bloque", "Block"));
      const quitar = h("button", {type: "button", class: "danger", onclick: () => {
        if (bloques.length === 1) return;
        bloques.splice(bloques.indexOf(bloque), 1);
        renderBloques();
      }}, L("Quitar bloque", "Remove block"));
      const bloque = {cant, riegos, desde, cada, tituloBloque, quitar,
        el: h("div", {"data-bloque": String(id)}, tituloBloque,
          field(L("Cantidad (s o ml por riego)", "Amount (s or ml per irrigation)"), cant),
          h("h4", {}, L("Horario", "Schedule")),
          h("div", {class: "grid3"}, field(L("Desde (h tras prender la luz)", "From (h after lights on)"), desde), field(L("Cada (h)", "Every (h)"), cada), field(L("Riegos", "Irrigations"), riegos)),
          h("div", {class: "action"}, quitar))};
      return bloque;
    };
    const renderBloques = () => {
      bloques.forEach((x, i) => {
        x.tituloBloque.textContent = L("Bloque ", "Block ") + (i + 1);
        x.quitar.disabled = bloques.length === 1;
        x.quitar.className = x.quitar.disabled ? "ghost" : "danger";
        x.cant.dataset.campo = "block:" + i + ":amount";
        x.riegos.dataset.campo = "block:" + i + ":count";
        x.desde.dataset.campo = "block:" + i + ":start_min";
        x.cada.dataset.campo = "block:" + i + ":every_min";
      });
      bloquesBox.replaceChildren(...bloques.map((x) => x.el));
      botonAgregarBloque.disabled = bloques.length >= 8;
      repintar();
      vr.refresh();
    };
    // Copiar programa: unidad y bloques de otra zona, como borrador. Guardar lo manda; cebado, caudal y Activo son de esta zona y no se copian.
    // Una zona sin programa no es origen: copiaría el bloque de fábrica.
    const otras = [...guardados.keys()].filter((z) => z !== n && !sinProgramaGuardado(programaDe(z), z)).sort((a, b) => a - b);
    const copiarDe = h("select", {"aria-label": L("Zona de origen", "Source zone")}, otras.map((z) => h("option", {value: String(z)}, nombreZona(z))));
    const copiarBoton = h("button", {type: "button", class: "ghost", disabled: otras.length === 0, onclick: () => copiarPrograma(Number(copiarDe.value))}, L("Copiar programa de…", "Copy program from…"));
    const copiarFila = h("div", {class: "action"}, copiarDe, copiarBoton);
    const copiarPrograma = (origen) => {
      const src = programaDe(origen);
      unidad.value = src.unit === "ml" ? "ml" : "s";
      unidad.dispatchEvent(new Event("input"));
      // kept() puede traer un borrador viejo del mismo id: el valor copiado se escribe encima y queda como tipeado.
      const bloquesDe = (src.blocks?.length ? src.blocks : programaDefecto(origen).blocks).slice(0, 8);
      bloques.splice(0, bloques.length, ...bloquesDe.map((b) => {
        const x = crearBloque(b);
        cargarBloque(x, b);
        return x;
      }));
      renderBloques();
      toast(nombreZona(n) + L(": programa copiado de ", ": program copied from ") + nombreZona(origen) + L(" como borrador · Guardar lo aplica", " as a draft · Save applies it"));
    };
    // Un Guardar por zona: manda las zonas guardadas (también las que no tienen salida) y ésta; una zona agregada y todavía no guardada no se manda.
    // armar: el programa de esta zona tal como está en pantalla, en forma canónica y sin borradores. La barra y el Guardar por zona lo mandan.
    const armar = () => canonico(instalacion ? {...programaDe(n), flow_ml_min: flow.value, prime_s: prime.value} : {zone: n, enabled: activo.value === "si", unit: unidad.value,
      flow_ml_min: fasePrograma ? programaGeneral(n).flow_ml_min : flow.value, prime_s: fasePrograma ? programaGeneral(n).prime_s : prime.value,
      blocks: bloques.map((x) => ({count: x.riegos.value, amount: x.cant.value, start_min: Math.round(Number(x.desde.value) * 60), every_min: Math.round(Number(x.cada.value) * 60)}))});
    const guardar = h("button", {type: "button", class: "guardar", onclick: async () => {
      if (completo() && (!instalacion || vig.sucio(idPrograma))) await guardarProgramas([idPrograma]);
    }}, instalacion ? L("Guardar zona", "Save zone") : L("Guardar", "Save"));
    vr.guard(guardar);
    const segRegar = () => Math.min(60, segundosDisponiblesZona(viva(), cebadoGuardado(n)) ?? 60);
    const regar1 = orderButton("riego", L("Regar 1 min", "Irrigate 1 min"), () => {
      const segundos = segRegar();
      if (!(segundos > 0)) return;
      return enviarRiegoConfirmado("irrigate", {zone: n, seconds: segundos}, draw,
        (r) => segundos === 60 ? (r?.queued ? L("Riego de 1 min en cola", "1 min irrigation queued") : L("Riego de 1 min pedido", "1 min irrigation requested"))
          : L("Riego de ", "Irrigation of ") + dur(segundos) + (r?.queued ? L(" en cola", " queued") : L(" pedido", " requested")));
    });
    const motivoZona = h("p", {class: "mute", "data-bloqueo-regar": "", hidden: true});
    const aplicarBloqueoZona = (estado) => {
      const z = viva();
      aplicarBloqueoRegar(regar1, motivoZona, null, z, estado, !z?.l);
      const segundos = segRegar();
      // Sin tope que lo achique sigue diciendo «Regar 1 min»; con tope, los segundos que de verdad pide.
      regar1.textContent = segundos === 60 ? L("Regar 1 min", "Irrigate 1 min") : segundos > 0 ? T.regar + " " + dur(segundos) : T.regar;
      if (segundos === 0 && !z?.maxCero) {
        regar1.disabled = true;
        motivoZona.hidden = false;
        motivoZona.textContent = L("El cebado alcanza el máximo de la zona.", "Priming reaches the zone maximum.");
      }
    };
    // El riego manual vive en Hoy, salvo la medición de caudal en Calibración.
    const subFila = h("span", {class: "fila-sub", hidden: instalacion});
    const fila = h("div", {class: "fila"}, h("div", {class: "fila-texto"}, titulo, subFila));
    // Regar y su nota van en una fila de acciones debajo del nombre: en 390 px no comparten renglón con el texto.
    regar1.classList.add("ghost");
    const accionesZona = h("div", {class: "acciones"}, regar1, motivoZona);
    // Cotidiano primero. Calibración (caudal) e instalación (cebado y el puntero a Probar salidas) van en pliegues aparte.
    const partePrograma = h("div", {"data-parte": "programa"},
      h("h4", {}, L("Programa", "Program")),
      bloquesBox, h("div", {class: "action"}, botonAgregarBloque), copiarFila,
      h("h4", {}, L("Activación", "Activation")),
      h("div", {class: "grid3"}, field(L("Activo", "Active"), activo), field(L("Unidad", "Unit"), unidad)),
      sinCaudal, h("h4", {}, L("Resumen", "Summary")), resumen, h("div", {class: "action"}, guardar));
    const parteCalibracion = h(instalacion ? "div" : "details", {class: instalacion ? "" : "secundario", "data-parte": "calibracion"},
      instalacion ? null : sumFlecha(L("Calibración", "Calibration")),
      field(L("Caudal (ml/min por gotero)", "Flow rate (ml/min per dripper)"), flow, L("Fijar el cebado, poner un vaso medidor bajo un gotero, tocar Regar 1 min y anotar los ml.", "Set the priming, put a measuring cup under a dripper, press Irrigate 1 min and write down the ml.")), instalacion ? null : accionesZona);
    const parteInstalacion = h(instalacion ? "div" : "details", {class: instalacion ? "" : "secundario", "data-parte": "instalacion"},
      instalacion ? null : sumFlecha(L("Instalación y pruebas", "Installation and tests")),
      field(L("Cebado (s)", "Priming (s)"), prime, L("Tiempo desde que se abre la zona y prende la bomba hasta que sale agua por los goteros. Se suma a cada riego.", "Time from when the zone opens and the pump turns on until water comes out of the drippers. It is added to each irrigation.")),
      instalacion ? null : h("p", {class: "mute"}, L("Las pruebas de válvula y de bomba están en Probar salidas.", "Valve and pump tests are under Test outputs.")));
    parteCalibracion.hidden = parteInstalacion.hidden = !!fasePrograma;
    const editor = h("details", {class: "editor", "data-abrir": ""}, sumFlecha(L("Editar programa", "Edit program")),
      partePrograma, parteCalibracion, parteInstalacion);
    // Preparación de la zona: la misma función que Hoy; pintar la refresca con cada estado.
    const prep = h("div", {"data-caja-prep": ""});
    const el = h("div", {class: "zona-programa", "data-zona": String(n)}, fila, prep, avisos, editor);
    if (instalacion) {
      editor.hidden = true;
      accionesZona.insertBefore(guardar, motivoZona);
      el.append(h("div", {class: "grid2 riego-cantidad"}, parteCalibracion, parteInstalacion), accionesZona);
    }
    ponerSinSalida(!!viva()?.l);
    // s: estado de la salida y avisos, con la fase de luz actual y el máximo de la zona. Con varios bloques, el resumen los suma.
    let ultimo = null;
    const pintar = (s, fase, nombres) => {
      ultimo = [s, fase, nombres];
      prep.replaceChildren(...[prepZona(n)].filter(Boolean));
      // Caudal y cebado pertenecen a la instalación, compartida por todas las fases.
      if (fasePrograma) {
        flow.value = programaGeneral(n).flow_ml_min || 0;
        prime.value = programaGeneral(n).prime_s || 0;
        sincronizarMl();
      }
      const zViva = viva();
      const l = zViva?.l || null;
      const maxS = zViva ? zViva.maxS : 0;
      ponerSinSalida(!!l);
      parteCalibracion.hidden = parteInstalacion.hidden = !!fasePrograma || (!instalacion && !!l);
      aplicarBloqueoZona(s);
      const o = l ? s.outputs.find((x) => x.key === l.key) : null;
      titulo.textContent = instalacion ? nombreZona(n) : l ? (nombres.get(l.key) || nombreZona(n)) + (o ? " · " + (o.on ? L("prendida", "on") : L("apagada", "off")) : L(" · sin dato", " · no data")) : nombreZona(n);
      const u = unidad.value, cebado = Number(prime.value) || 0;
      const on = fase ? minutoDelDia(fase.lights_on) : null;
      const planes = bloques.map((x) => {
        const c = Number(x.cant.value), k = Number(x.riegos.value);
        const minutos = Math.round(Number(x.desde.value) * 60), cadaMin = Math.round(Number(x.cada.value) * 60);
        const valido = x.desde.value !== "" && Number.isFinite(c) && c > 0 && Number.isInteger(k) && k >= 1 && k <= 48 && cadaMin >= 1 && minutos >= 0 && minutos <= 1439;
        return {c, k, minutos, cadaMin, valido};
      });
      const valido = planes.every((b) => b.valido);
      const offsets = valido && on !== null ? planes.flatMap((b) => Array.from({length: b.k}, (_, i) => b.minutos + i * b.cadaMin)).sort((a, b) => a - b) : [];
      const porSensor = (s.light?.mode || room.light_mode) === "sensor";
      const sinLuz = fase?.light_minutes === 0;
      const encendido = activo.value === "si";
      const dentro = offsets.filter((m) => !Number.isFinite(fase?.light_minutes) || m < fase.light_minutes);
      const horas = [...new Set(dentro.map((m) => (on + m) % 1440))];
      // Cuenta de esta pantalla, no una proyección del equipo: el master no recibe un pedido nuevo para armar el horario.
      const partes = valido ? [planes.map((b) => b.k + L(" riegos de ", " irrigations of ") + cantidadTxt(b.c, u === "ml")).join(" + "),
        "total " + cantidadTxt(planes.reduce((t, b) => t + b.k * b.c, 0), u === "ml") + L("/día", "/day")] : [];
      if (horas.length && encendido && !porSensor) partes.push(L("primero ", "first ") + horaDelDia(horas[0]) + L(", último ", ", last ") + horaDelDia(horas[horas.length - 1]));
      const riegosDia = planes.reduce((t, b) => t + b.k, 0);
      const txtBloques = bloques.length === 1 ? L("1 bloque", "1 block") : bloques.length + L(" bloques", " blocks");
      const txtRiegos = riegosDia === 1 ? L("1 riego por día", "1 irrigation per day") : riegosDia + L(" riegos por día", " irrigations per day");
      const sinPrograma = !encendido ? (valido ? L("Programa apagado. Los bloques quedan guardados.", "Program off. The blocks stay saved.")
        : L("Programa apagado.", "Program off."))
        : porSensor ? L("Sin riego programado: las luces van por sensor.", "No scheduled irrigation: lights are sensor-driven.")
          : sinLuz ? L("Sin riego programado: la fase tiene 0 h de luz.", "No scheduled irrigation: the phase has 0 h of light.") : "";
      resumen.textContent = sinPrograma || (partes.length ? L("Estimación: ", "Estimate: ") + partes.join(" · ") : "");
      subFila.textContent = !encendido ? L("Programa apagado", "Program off") + " · " + txtBloques
        : sinPrograma || txtBloques + (valido ? " · " + txtRiegos : "");
      const fuera = encendido && !sinLuz && !porSensor && dentro.length !== offsets.length;
      // Dos bloques se superponen si sus rangos [inicio, último riego] se cruzan (extremos incluidos). Sólo avisa el primer par; Guardar sigue habilitado.
      const ini = (b) => b.minutos, fin = (b) => b.minutos + (b.k - 1) * b.cadaMin;
      const validos = planes.map((b, i) => [b, i]).filter(([b]) => b.valido);
      const cruce = validos.flatMap(([a, i], x) => validos.slice(x + 1).map(([b, j]) => [a, b, i, j])).find(([a, b]) => ini(a) <= fin(b) && ini(b) <= fin(a));
      const solape = cruce ? L("El bloque ", "Block ") + (cruce[2] + 1) + L(" se superpone con el ", " overlaps with block ") + (cruce[3] + 1) + L(". Estimación de esta pantalla.", ". Estimate from this screen.") : null;
      // La Zona max abierta se compara en segundos: con ml se pasa a segundos con el caudal de la zona (ml * 60 / ml por min, como el equipo). Sin caudal no se compara.
      const caudalZona = Number(flow.value) || 0;
      const segundos = (b) => u === "ml" ? b.c * 60 / caudalZona : b.c;
      const exceso = valido && (u === "s" || caudalZona > 0) ? planes.find((b) => excedeMaximo(segundos(b) / 60, cebado, maxS)) : null;
      const sinComparar = valido && u === "ml" && !(caudalZona > 0) && maxS > 0;
      // Máximo 0 s o sin dato: el aviso con su botón va fuera de la lista de textos (esa lista se envuelve en <p>), en una fila de acciones.
      const avisoMax = avisoMaximo(salidaDe.get(n), s, true);
      avisos.replaceChildren(...(avisoMax ? [avisoMax] : []), ...[
        exceso ? L("Cantidad + cebado (", "Amount + priming (") + dur(segundos(exceso) + cebado) + L(") supera «Máximo de la zona» (", ") exceeds «Zone maximum» (") + dur(maxS) + L("). Estimación de esta pantalla.", "). Estimate from this screen.") : null,
        sinComparar ? L("Con ml no se puede comparar con «Máximo de la zona» (", "With ml it cannot be compared with «Zone maximum» (") + dur(maxS) + L("): medir el caudal de la zona en Calibración. Estimación de esta pantalla.", "): measure the zone's flow rate in Calibration. Estimate from this screen.") : null,
        fuera ? L("Algún riego cae fuera de la luz de la fase actual. Estimación de esta pantalla.", "Some irrigation falls outside the light period of the current phase. Estimate from this screen.") : null,
        solape,
      ].filter(Boolean).map((t) => h("p", {class: "notice"}, t)));
    };
    // Los avisos dependen de lo que se tipea: se recalculan al cambiar cualquier campo, no sólo en el próximo redibujo.
    const repintar = () => { if (ultimo) pintar(...ultimo); };
    el.addEventListener("input", repintar);
    el.addEventListener("change", repintar);
    const bloquesGuardados = altaSinPrograma ? [bloqueVacio] : p.blocks?.length ? p.blocks : [deFabrica];
    bloquesGuardados.forEach((b) => bloques.push(crearBloque(b)));
    renderBloques();
    // La zona entra a la barra: poner toma lo que se ve (con borradores) y guardado fija la base en lo del servidor, así lo tipeado sin guardar queda pendiente.
    vig.poner(idPrograma, () => comparable(armar(), fasePrograma));
    vig.guardado(idPrograma, JSON.stringify(comparable({...p, zone: n, blocks: bloquesGuardados}, fasePrograma)));
    formularios.set(idPrograma, {armar, completo, vr, n, fase: fasePrograma});
    // El editor se abre si algún borrador cambia lo guardado. Un valor igual, aunque tipeado distinto, no cuenta.
    const guardado = [[prime, p.prime_s ?? 0], [flow, p.flow_ml_min ?? 0], [activo, p.enabled ? "si" : "no"], [unidad, p.unit || "s"],
      ...bloquesGuardados.flatMap((b, i) => [[bloques[i].cant, b.amount], [bloques[i].riegos, b.count], [bloques[i].desde, enHoras(b.start_min)], [bloques[i].cada, enHoras(b.every_min)]])];
    const distintoGuardado = (input, base) => drafts[input.dataset.draft] !== undefined && distinto(input.value, base);
    editor.open = guardado.some(([input, base]) => distintoGuardado(input, base));
    if (!instalacion) {
      parteCalibracion.open = distintoGuardado(flow, p.flow_ml_min ?? 0);
      parteInstalacion.open = distintoGuardado(prime, p.prime_s ?? 0);
    }
    return {el, vr, pintar: (s, fase, nombres) => pintar(s, fasePrograma ? phases.find((p) => p.name === fasePrograma) : fase, nombres)};
  };
  // Zonas: la lista se rehace sólo cuando cambia (agregar una zona); el tick sólo actualiza cada tarjeta.
  const tarjetaZonas = h("div", {class: "card", "data-riego": "zonas"});
  const calibracion = h("div", {class: "card", "data-calibracion": ""});
  // Sin válvula no hay zona nueva: un programa así se guardaría sin regar.
  const botonAgregar = h("a", {class: "agregar", "data-agregar-zona": ""}, L("Agregar zona", "Add zone"));
  let claveZonas = null;
  const sincronizarZonas = () => {
    const ns = [...mostradas()].sort((a, b) => a - b);
    const instaladas = ns.filter((n) => salidaDe.has(n));
    const sinSalida = ns.filter((n) => !salidaDe.has(n));
    const clave = JSON.stringify([alcance, instaladas, sinSalida]);
    const tarjetasMostradas = ns.map(tarjetaDe);
    if (clave !== claveZonas) {
      claveZonas = clave;
      if (instalacion) {
        calibracion.replaceChildren(h("h2", {}, L("Calibración y cebado", "Calibration and priming")),
          ...(instaladas.length ? instaladas.map((n) => tarjetaDe(n).el) : [h("p", {class: "mute"}, L("Sin zonas instaladas.", "No zones installed."))]));
        return tarjetasMostradas;
      }
      const bloque = (id, titulo, lista) => {
        if (!lista.length) return null;
        return h("div", {"data-zonas": id}, h("h3", {}, titulo), ...lista.map((n) => tarjetaDe(n).el));
      };
      const hijos = [h("h2", {}, L("Zonas", "Zones")),
        bloque("instaladas", L("Instaladas", "Installed"), instaladas),
        bloque("sin-salida", L("Pendientes de asignar", "Pending assignment"), sinSalida)].filter(Boolean);
      botonAgregar.href = destinoAsignar();
      if (ns.length < 8) hijos.push(botonAgregar);
      tarjetaZonas.replaceChildren(...hijos);
    }
    return tarjetasMostradas;
  };

  let montado = false, enCurso = false, campoPedidoAtendido = false, ultimoPintado = null;
  const draw = async (ya = null) => {
    const [s, dev, zonas] = ya || await Promise.all([api("state"), api("devices"), leerZonasRiego()]);
    if (gen !== generation) return;
    zonasRiego = zonas;
    tomarCatalogo(dev, s);
    const recibido = performance.now();
    CTX = {...CTX, sensores: s.sensors.map((x) => x.key).sort()};
    const nombres = nombresSalidas(s.outputs);
    const sensores = s.sensors.filter((x) => !x.key.endsWith("_duty"));
    const salidasRiego = ordenarSalidas(s.outputs).filter((o) => clavesRiego.has(o.key));
    const nodosRiego = catalogo.filter((d) => familiaDe(d) === "riego");
    const unicoRiego = nodosRiego.length === 1 ? nodosRiego[0] : null;
    const puedeConfigurar = unicoRiego && salidasConfigurablesDeEquipo(unicoRiego).length > 0;
    const destinoRiego = unicoRiego ? hashAncla("dispositivos", unicoRiego.id) : "#dispositivos";
    const validadores = [];
    const hayRiego = clavesRiego.size > 0 || s.irrigation.running || s.irrigation.test || !!s.irrigation.queue?.length;
    const ahora = hayRiego
      ? tarjetaRiego({s, sensores, recibido, co2, nombres, salidasRiego, draw, validadores, zonas: zonasNum(), caudal, cebado: cebadoGuardado, regando: zonasRegando(s, catalogo), devices: catalogo, infoZona: (n) => salidaDe.get(Number(n)), prepZona})
      : h("div", {class: "card", "data-riego-vacio": ""}, h("h2", {}, L("Riego sin configurar", "Irrigation not set up")),
        h("p", {class: "mute"}, unicoRiego
          ? L("En Configurar salidas, asignar Bomba y Zona.", "In Configure outputs, assign Pump and Zone.")
          : L("En Equipos, abrir el equipo que controla el riego y asignar Bomba y Zona en «Configurar salidas».", "In Devices, open the irrigation device and assign Pump and Zone under «Configure outputs».")),
        h("a", {class: "btn ghost chico", href: puedeConfigurar ? destinoRiego + "?configurar-salidas=" + encodeURIComponent(unicoRiego.id) : unicoRiego ? destinoRiego : catalogo.length ? "#dispositivos" : "#dispositivos?alta=riego"},
          puedeConfigurar ? L("Configurar salidas de ", "Configure outputs for ") + nombreEquipo(unicoRiego)
            : unicoRiego ? L("Ver ", "View ") + nombreEquipo(unicoRiego) : L("Ir a Equipos", "Go to Devices")));
    ahora.dataset.riego = "ahora";
    faseActual = s.phase;
    const fase = phases.find((p) => p.name === s.phase) || phases[0] || null;
    const faseActivaSinLuz = fase?.name === s.phase && fase?.light_minutes === 0;
    const vigente = porFaseActivo && porFase.has(s.phase) ? s.phase : "";
    const datosPrograma = () => h("dl", {class: "riego-datos"},
      h("div", {}, h("dt", {class: "mute"}, L("Fase activa", "Active phase")), h("dd", {}, s.phase ? nombreFase(s.phase) : "—")),
      salidaDe.size
        ? h("div", {}, h("dt", {class: "mute"}, L("Rige ahora", "Currently in use")), h("dd", {}, vigente ? nombreFase(vigente) : L("General", "General")))
        : config ? h("div", {}, h("dt", {class: "mute"}, L("Sin zonas instaladas", "No zones installed"))) : null);
    vigencia.replaceChildren(datosPrograma(), ...(faseActivaSinLuz
      ? [h("p", {class: "mute"}, L("La fase activa tiene 0 h de luz.", "The active phase has 0 h of light."))] : []));
    ultimoPintado = {fase, nombres};
    const tarjetasZona = config ? sincronizarZonas() : [];
    tarjetasZona.forEach((z) => z.pintar(s, fase, nombres));
    const hoy = config ? null : tarjetaHoy(s, datosPrograma(), faseActivaSinLuz);
    const tarjetaAjustes = h("div", {class: "card", "data-riego": "ajustes"}, h("h2", {}, L("Ajustes", "Settings")), bloquePresostato(s, draw), bloqueAvanzadoRiego(s, draw, validadores),
      ajustes.length ? ajustes.map(({d, el}) => h("div", {class: "equipo-riego", "data-device-id": d.id}, ajustes.length > 1 ? h("h3", {}, nombreEquipo(d)) : null, el))
        : h("p", {class: "mute"}, L("No hay equipos con bomba ni zonas.", "There are no devices with a pump or zones.")));
    // Un botón con foco vuelve a tenerlo tras el redibujo: el de Ajustes es el mismo nodo (se reusa); el de Ahora se busca por texto.
    const active = document.activeElement;
    const enApp = active?.tagName === "BUTTON" && $("#app").contains(active);
    const texto = enApp ? active.textContent : null;
    const tarjetaPruebasRiego = tarjetaPruebas({s, zonas: [...mostradas()].sort((a, b) => a - b), draw, validadores, sinSalida: (n) => !salidaDe.has(n)});
    // program_note del master, si no esta vacio, va arriba de la pantalla.
    // La nota de modo sensor enlaza a Luces: ahí se ve el modo que suspende el riego programado.
    const notaPrograma = !config && s.irrigation.program_note ? h("p", {class: "notice", "data-riego": "nota"}, s.irrigation.program_note, " ", h("a", {class: "btn ghost chico", href: "#luces"}, L("Ver en Luces", "See in Lights"))) : null;
    opcionesPrograma.hidden = tarjetaZonas.hidden = instalacion;
    tarjetaAjustes.hidden = tarjetaPruebasRiego.hidden = calibracion.hidden = !instalacion;
    const cuerpo = config
      ? [opcionesPrograma, tarjetaZonas, calibracion, tarjetaAjustes, tarjetaPruebasRiego]
      : !hayRiego ? [ahora, tarjetaRegue(draw)] : [notaPrograma, avisoRiegoReinicio(s.irrigation), ahora, tarjetaRegue(draw), hoy];
    renderApp(gen, h("section", {class: "riego"}, navegacion, ...cuerpo), config && !instalacion ? barraCambios : null);
    if (instalacion && !montado) { ajustes.forEach(({el}) => el._refresh()); montado = true; }
    validadores.forEach((x) => x.refresh());
    tarjetasZona.forEach((z) => z.vr.refresh());
    if (enApp && active.isConnected) active.focus({preventScroll: true});
    else if (texto) [...$("#app").querySelectorAll("button")].find((b) => b.textContent === texto)?.focus({preventScroll: true});
    // Desde «Cambiar máximo»: el campo «Zona max abierta» del equipo elegido (en el hash) se enfoca una vez, al llegar, con sus <details> abiertos.
    if (config && !campoPedidoAtendido && pedido.get("campo") === "zona-max" && pedido.get("equipo")) {
      const equipo = pedido.get("equipo");
      const ajuste = (devices.find((x) => x.id === equipo)?.settings || []).find((x) => x.name.toLowerCase() === "zona max abierta");
      const tarjeta = ajuste ? $(`#app [data-device-id="${CSS.escape(equipo)}"]`) : null;
      const campo = tarjeta ? tarjeta.querySelector(`[data-campo="${CSS.escape(ajuste.entity)}"]`) : null;
      if (campo) {
        campoPedidoAtendido = true;
        for (let p = campo.parentElement; p; p = p.parentElement) { if (p.tagName === "DETAILS") p.open = true; if (p === tarjeta) break; }
        campo.scrollIntoView?.({block: "center"});
        campo.focus({preventScroll: true});
      }
    }
    if (config && !campoPedidoAtendido && pedido.get("parte") === "calibracion" && pedido.get("zona")) {
      const zona = $(`#app [data-zona="${CSS.escape(pedido.get("zona"))}"]`);
      const cal = zona ? zona.querySelector('[data-parte="calibracion"]') : null;
      if (cal) {
        campoPedidoAtendido = true;
        for (let p = cal.parentElement; p; p = p.parentElement) { if (p.tagName === "DETAILS") p.open = true; if (p === zona) break; }
        cal.scrollIntoView?.({block: "center"});
        cal.querySelector("input")?.focus({preventScroll: true});
      }
    }
  };
  await draw();
  if (gen !== generation) return;
  // Con el foco en un campo no se rehacen los inputs. Hoy actualiza chip, cuenta y líneas sobre los mismos nodos.
  const actualizarEnSitio = (s) => {
    const card = $('[data-riego="ahora"]');
    const fase = phases.find((p) => p.name === s.phase) || phases[0] || null;
    if (card) {
      const ir = s.irrigation || {};
      reconciliarPedidoRiego(ir);
      const regando = zonasRegando(s, catalogo);
      const chip = $("[data-chip-riego]", card);
      if (chip) aplicarChipRiego(chip, ir, regando);
      const etapa = $("[data-etapa-riego]", card);
      if (etapa) etapa.textContent = ir.running
        ? estadoRiego(ir, regando) + (ir.zone != null ? " · " + nombreZona(ir.zone) : "")
        : (estadoRiego(ir, regando) === L("Detenido", "Stopped") ? L("Riego detenido", "Irrigation stopped") : estadoRiego(ir, regando)) + ". " + L("Elegir una zona instalada e ingresar cuánto regar.", "Pick an installed zone and set how much to irrigate.");
      sincronizarAccionRiego(card, ir, draw);
      const parar = $("[data-parar-riego]", card);
      if (parar) {
        parar.hidden = !(ir.running || pedidoRiego || (ir.queue || []).length);
        parar._bloqueo = pedidoRiego === "stop" || !!ir.stopping;
        parar.disabled = parar._bloqueo || pendingOrders.has("riego-stop");
      }
      const tiempo = $("[data-tiempo-riego]", card);
      if (tiempo) {
        const esperandoPausa = ir.stage === "pause_requested" || ir.stage === "pausing";
        const esperandoReanudar = ir.stage === "resume_requested";
        tiempo.textContent = pedidoRiego || ir.stopping || ir.confirmed === false || ir.remaining_s === null ? L("Esperando al equipo", "Waiting for the device")
          : ir.stage === "paused" ? L("Restan ", "") + dur(ir.remaining_s) + L("; el tiempo está detenido", " left; the time is stopped")
          : esperandoPausa ? L("Pausa solicitada; el tiempo quedó detenido mientras se confirma el apagado", "Pause requested; the time is stopped while the shutdown is confirmed")
          : esperandoReanudar ? L("Reanudando con ", "Resuming with ") + dur(ir.remaining_s) + L(" restantes", " left")
          : L("Quedan ", "") + dur(ir.remaining_s) + L(" en esta etapa", " left in this stage");
      }
      const mudo = $("[data-aviso-mudo]", card);
      if (mudo) pintarProblema(mudo, problemaRiego(s, (s.outputs || []).filter((o) => clavesRiego.has(o.key)), catalogo));
      const boton = $("button.regar-ya", card);
      const motivo = $("[data-bloqueo-regar]", card);
      const zona = $("[data-zona-riego]", card);
      if (boton && motivo) {
        boton._pintarTope?.();
        aplicarBloqueoRegar(boton, motivo, $("[data-caja-max]", card), salidaDe.get(Number(zona && zona.value)), s, false);
      }
      // La preparación de la zona elegida y la última corrida siguen al master sin rehacer la tarjeta.
      $("[data-caja-prep]", card)?.replaceChildren(...[zona?.value ? prepZona(zona.value) : null].filter(Boolean));
      $("[data-hueco-ultimo]", card)?.replaceChildren(...[lineaUltimoRiego(ir)].filter(Boolean));
    }
    faseActual = s.phase;
    if (ultimoPintado) ultimoPintado = {fase, nombres: ultimoPintado.nombres};
    $('[data-riego="hoy"]')?._pintarHoy?.(s, fase?.name === s.phase && fase?.light_minutes === 0);
    actualizarPruebaRiego(s);
    if (ultimoPintado) for (const t of tarjetas.values()) t.pintar(s, ultimoPintado.fase, ultimoPintado.nombres);
  };
  timer = setInterval(async () => {
    if (enCurso || gen !== generation) return;
    enCurso = true;
    try {
      const [s, dev, zonas] = await Promise.all([api("state"), api("devices"), leerZonasRiego()]);
      if (gen !== generation || $("#app [data-confirmar]")) return;
      zonasRiego = zonas;
      tomarCatalogo(dev, s);
      const foco = document.activeElement;
      const tecleando = foco && $("#app").contains(foco) && /^(INPUT|SELECT|TEXTAREA)$/.test(foco.tagName);
      const ir = s.irrigation || {};
      const hay = clavesRiego.size > 0 || ir.running || ir.test || !!ir.queue?.length;
      const notaOk = !ir.program_note === !$('[data-riego="nota"]');
      const hoyListo = !config && hay && $('[data-riego="hoy"]') && $('[data-riego="ahora"]') && notaOk;
      if (tecleando || hoyListo) actualizarEnSitio(s);
      else await draw([s, dev, zonas]);
    } finally { enCurso = false; }
  }, STATE_MS);
}

