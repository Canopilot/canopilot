// Sensores virtuales: una cuenta entre puntos que ya existen. Publican nombre/temp, nombre/rh… y se usan en
// reglas, controladores, datos y estado como cualquier sensor.
const VIRT_OPS = Object.fromEntries(Object.entries(FUENTES).filter(([k]) => k !== "single"));
function virtualsCard(virtuals, pts, alGuardar) {
  const gen = generation;
  const vv = validator();
  const forms = virtuals.map((v) => virtualForm(v, pts, vv));
  const sinRepetir = (f) => vv.check(f.id, (s) =>
    forms.some((g) => g !== f && !g.removed && g.id.value.trim() === s.trim())
      ? L("Este ID ya está usado en otro sensor virtual", "This ID is already used by another virtual sensor")
      : null, {text: true});
  forms.forEach(sinRepetir);
  const agregar = h("button", {type: "button", class: "agregar", onclick: () => {
    const f = virtualForm({id: "", name: "", op: "average", points: []}, pts, vv); sinRepetir(f); forms.push(f); agregar.before(f.el); added(f.el);
  }}, L("Agregar sensor virtual", "Add virtual sensor"));
  let base = forms.map((f) => f.collect());
  // Un virtual que cambia de nombre arrastra a los virtuales, controladores y reglas que lo usan: el servidor recibe el mapa viejo -> nuevo.
  const guardar = async () => {
    const vivos = forms.filter((f) => !f.removed).map((f) => ({f, v: f.collect()}));
    const renames = Object.fromEntries(vivos.filter(({f, v}) => f.original && v.id !== f.original).map(({f, v}) => [f.original, v.id]));
    const lista = vivos.map(({v}) => v), enviado = JSON.stringify(lista);
    const fusionada = fusionarPorId(base, lista, (await api("virtuals")).virtuals);
    await api("virtuals", Object.assign({virtuals: fusionada}, Object.keys(renames).length ? {renames} : {}));
    if (gen !== generation) return;
    base = lista;
    vivos.forEach(({f, v}) => { f.original = v.id; });
    await alGuardar(enviado);
    toast(T.guardado);
  };
  const titulo = L("Sensores virtuales", "Virtual sensors");
  const encabezado = h("h2", {}, titulo);
  const card = h("div", {class: "lista virtuales", "data-virtuales": ""}, encabezado,
    !virtuals.length ? h("p", {class: "mute"}, pts.length
      ? L("Combinar lecturas, por ejemplo el promedio de dos sensores de la canopia.", "Combine readings, for example the average of two canopy sensors.")
      : [L("Conectar sensores para combinar sus lecturas. ", "Connect sensors to combine their readings. "),
        h("a", {href: "#dispositivos?alta=clima", "data-virtual-primer-paso": ""}, L("Conectar sensores", "Connect sensors"))]) : null,
    ...forms.map((f) => f.el), agregar);
  card._refresh = () => vv.refresh();
  card._guardar = guardar;
  card._collect = () => forms.filter((f) => !f.removed).map((f) => f.collect());
  card._aviso = (a) => encabezado.after(a);
  return card;
}

function virtualForm(v, pts, vv) {
  const f = {removed: false, original: v.id};
  const id = text(v.id, "sobre-canopy"), op = select(VIRT_OPS, v.op);
  f.id = id;
  const name = text(v.name || v.id, L("Nombre visible", "Display name"));
  vv.check(id, (s) => s.trim() ? null : L("Falta el nombre", "The name is missing"), {text: true});
  const ausentes = new Set(v.missing_points || []);
  const picker = pointPicker(pts.map((p) => ausentes.has(p.point) ? {...p, absent: true} : p), v.points, v.id);
  // Principal con respaldo: el chequeo del par sólo si miden el mismo aire; un respaldo bajo canopy difiere de verdad.
  const mismoAire = h("input", {type: "checkbox", checked: v.same_air === true});
  const filaMismoAire = h("label", {class: "chk"}, mismoAire, L("Miden el mismo aire: avisar si no coinciden", "They measure the same air: warn if they disagree"));
  // Principal y respaldo son dos campos, no el orden de las casillas. Con otra cuenta siguen las casillas.
  const opcionesPunto = {"": L("Elegir un sensor", "Pick a sensor")};
  const enPantalla = [...new Set([...pts.map((x) => x.point), ...(v.points || [])])];
  const rotulo = (p) => nombrePunto(p, enPantalla) + (ausentes.has(p) ? L(" (ausente)", " (missing)") : "");
  for (const p of enPantalla) opcionesPunto[p] = rotulo(p);
  const [primeroPto, segundoPto] = v.points || [];
  const principal = select(opcionesPunto, primeroPto ?? ""), respaldo = select(opcionesPunto, segundoPto ?? "");
  vv.check(principal, (s) => s ? null : L("Elegir el principal", "Pick the primary"), {text: true});
  vv.check(respaldo, (s) => !s ? L("Elegir el respaldo", "Pick the backup") : s === principal.value ? L("El respaldo tiene que ser otro sensor", "The backup has to be another sensor") : null, {text: true});
  const dosPuntos = h("div", {class: "grid2"}, field(L("Principal", "Primary"), principal), field(L("Respaldo", "Backup"), respaldo));
  const campoPuntos = field(L("Puntos (en diferencia: el primero que marques menos el segundo)", "Points (for a difference: the first one you tick minus the second)"), picker.el);
  const puntosElegidos = () => val(op) === "first" ? [val(principal), val(respaldo)].filter(Boolean) : picker.value();
  const verMismoAire = () => { const primeroYSegundo = val(op) === "first"; filaMismoAire.hidden = !primeroYSegundo; dosPuntos.hidden = !primeroYSegundo; campoPuntos.hidden = primeroYSegundo; };
  f.collect = () => Object.assign({id: val(id).trim(), name: val(name).trim() || val(id).trim(), op: val(op), points: puntosElegidos()}, val(op) === "first" && mismoAire.checked ? {same_air: true} : {});
  // Plegado: el nombre y el cálculo en una línea («promedio de Clima 1 y Clima 2»); Quitar queda dentro, sin protagonismo.
  const nombreTxt = h("span", {class: "fila-nombre"}), calculoTxt = h("span", {class: "fila-sub calculo"}), tituloPanel = h("b");
  const resumir = () => {
    const puntos = puntosElegidos().map(rotulo), o = val(op);
    // Sensores del mismo equipo: « (Clima 1)» va una sola vez, al final.
    const equipo = puntos.length > 1 && puntos[0].match(/ \([^()]*\)$/)?.[0], comun = equipo && puntos.every((p) => p.endsWith(equipo)) ? equipo : "";
    const nombres = puntos.map((p) => comun ? p.slice(0, -comun.length) : p);
    nombreTxt.textContent = tituloPanel.textContent = val(name).trim() || val(id).trim() || L("Sin nombre", "No name");
    if (!nombres.length) {
      calculoTxt.textContent = L("Sin puntos elegidos", "No points chosen");
    } else if (o === "first" && nombres.length >= 2) {
      calculoTxt.textContent = nombres[0] + L(", con ", ", with ") + nombres[1] + L(" de respaldo", " as backup") + comun;
    } else if (o === "diff" && nombres.length >= 2) {
      calculoTxt.textContent = nombres[0] + L(" menos ", " minus ") + nombres[1] + comun;
    } else {
      const ultimo = nombres.pop();
      calculoTxt.textContent = ({average: L("promedio de ", "average of "), min: L("la menor de ", "the lowest of "), max: L("la mayor de ", "the highest of ")}[o] || "") +
        (nombres.length ? nombres.join(", ") + L(" y ", " and ") : "") + ultimo + comun;
    }
  };
  f.el = h("details", {class: "card ajustes-seccion editor virtual", "data-virtual-id": v.id || null, open: !v.id},
    sumFlecha(icono("comparar"), h("span", {class: "fila-texto"}, nombreTxt, calculoTxt)),
    h("div", {class: "panel-cuerpo"}, h("div", {class: "equipo-cab", "aria-hidden": "true"}, h("div", {class: "equipo-cab-nombre"}, icono("comparar"), tituloPanel)),
    h("div", {class: "grid2"}, field(L("ID", "ID"), id, L("Con este ID lo nombran las reglas y los ambientes.", "Rules and climates refer to it by this ID.")), field(L("Nombre visible", "Display name"), name), field(L("Cuenta", "Combine"), op)),
    campoPuntos, dosPuntos,
    filaMismoAire,
    quitarBoton(L("Quitar sensor virtual", "Remove virtual sensor"), () => { f.removed = true; f.el.remove(); vv.refresh(); })));
  f.el.addEventListener("input", resumir); f.el.addEventListener("change", resumir); op.addEventListener("change", () => { verMismoAire(); vv.refresh(); });
  resumir(); verMismoAire();
  return f;
}

