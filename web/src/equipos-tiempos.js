// Tiempos propios de una salida de la Potencia, en «Configurar CHN»: los cuatro number del nodo y el piso apagado.
// Van con cualquier función salvo las que los dejan sin efecto: sin uso (no prende nunca), Lámpara y válvula de CO₂ (el nodo
// reserva ese borne y le aplica sus propios topes).
const FUNCIONES_SIN_TIEMPOS = ["", OPCION_NO_USO, OPCION_LAMPARA, "co2_valvula"];
const TIEMPOS_SALIDA = ["min prendido", "min apagado", "max prendido", "descanso"];
// Escribir el piso reemplaza los cuatro tiempos (Nodos/Potencia/comun/packages/cp-salida.yaml), en el orden de TIEMPOS_SALIDA.
const PERFIL_PISO = {180: [300, 300, 0, 900], 0: [0, 0, 0, 0]};
const ROTULO_PISO = L("Piso apagado de 180 s", "Minimum off floor of 180 s");
const AYUDA_PISO = L("Para un compresor: el nodo no lo deja arrancar antes de 180 s de apagado. Cambiarla reemplaza los cuatro tiempos: puesta, 300, 300, 0 y 900 s; sacada, 0.", "For a compressor: the node does not let it start before 180 s off. Changing it replaces the four times: on, 300, 300, 0 and 900 s; off, 0.");

// Los ajustes de tiempos de un CH con su lectura, o null si el nodo no publica todos (firmware anterior: siguen en Avanzado).
function ajustesDeTiempos(d, n) {
  const uno = (campo) => ajusteDeEquipo(d, `number/Salida ${n} ${campo}`);
  const todos = [uno("piso apagado"), ...TIEMPOS_SALIDA.map(uno)];
  return todos.every((s) => typeof s?.value === "number") ? {piso: todos[0], campos: todos.slice(1)} : null;
}

// Suma a la fila f su bloque de tiempos (f.tiemposBox), que se oculta cuando no corresponde.
function tiemposDeFila(ficha, f) {
  const {d, ed, enlaceActual, nombresValidos} = ficha, n = canalDe(f.e);
  const compresor = () => ROLES_COMPRESOR.includes(f.sel.value);
  const protegido = () => compresor() && f.proteccion.checked;
  // Con otra función o protección (o un alta), el master escribe el piso que corresponde al guardar las salidas.
  const reinicia = () => {
    const previo = enlaceActual(f.e), rol = f.sel.value.startsWith("@") ? "" : f.sel.value;
    return d.status !== "confirmed" || !previo || (previo.role || "") !== rol || (compresor() && (previo.protection !== false) !== f.proteccion.checked);
  };
  const tilde = h("input", {type: "checkbox", "data-piso": ""});
  let pisoTocado = false;
  const entradas = TIEMPOS_SALIDA.map((campo) => ({campo, input: num(null, "1"), tocado: false}));
  const pisoLabel = h("label", {class: "chk"}, tilde, ROTULO_PISO, ayuda(AYUDA_PISO, ROTULO_PISO));
  // Lo que va a quedar en el nodo: el piso que escribe el master, el final, los tiempos de partida y los finales.
  const plan = () => {
    const a = ajustesDeTiempos(d, n);
    if (!a) return null;
    const pisoMaster = reinicia() ? (protegido() ? COMPRESOR_PISO_S : 0) : a.piso.value;
    const piso = compresor() || !pisoTocado ? pisoMaster : tilde.checked ? COMPRESOR_PISO_S : 0;
    const seEscribe = piso !== a.piso.value || pisoMaster !== a.piso.value;
    const base = seEscribe ? PERFIL_PISO[piso] : a.campos.map((s) => s.value);
    return {a, pisoMaster, piso, base, final: entradas.map((x, i) => x.tocado && fval(x.input) !== null ? fval(x.input) : base[i])};
  };
  const hermano = (nombre) => { const x = entradas.find((y) => nombre === "salida " + n + " " + y.campo); return x ? fval(x.input) : null; };
  for (const x of entradas) {
    x.input.dataset.tiempo = x.campo;
    x.input.addEventListener("input", () => { x.tocado = true; ficha.actualizarRevisar(); });
    const dominio = reglaDominio("salida " + n + " " + x.campo, hermano, protegido);
    // Sólo se exige al cambiar algún tiempo: los que ya tenía el nodo no frenan otro cambio de la fila.
    x.regla = (v) => {
      const s = ajusteDeEquipo(d, `number/Salida ${n} ${x.campo}`);
      if (!s || !entradas.some((y) => y.tocado)) return null;
      return RULE.varias(RULE.requerido(L("Ingresar un número", "Enter a number")), limitesDelNodo(s), dominio)(v, x.input);
    };
  }
  tilde.addEventListener("change", () => { pisoTocado = true; refrescar(); ficha.actualizarRevisar(); });
  f.tiemposBox = h("div", {"data-tiempos": "", hidden: true}, pisoLabel,
    h("div", {class: "grid2"}, entradas.map((x) => field(ETIQUETAS_SALIDA[x.campo] + " (s)", x.input, x.campo === "max prendido" ? NOTA_MARCHA_ACUMULADA : undefined))));
  for (const x of entradas) nombresValidos.check(x.input, x.regla);

  // Con la función, la protección o la lectura del nodo, lo no tocado muestra el valor que va a quedar.
  function refrescar() {
    const p = FUNCIONES_SIN_TIEMPOS.includes(f.sel.value) ? null : plan();
    f.tiemposBox.hidden = !p;
    if (!p) return;
    pisoLabel.hidden = compresor();
    tilde.checked = p.piso === COMPRESOR_PISO_S;
    entradas.forEach((x, i) => { if (!x.tocado) x.input.value = String(p.base[i]); });
  }
  const planVisible = () => ed.filas.includes(f) && !f.tiemposBox.hidden ? plan() : null;
  const canal = "CH" + n + " · ";
  f.refrescarTiempos = refrescar;
  // {antes, despues}: lo que se escribe antes de guardar las salidas o después. Va después si el master reinicia el piso:
  // hasta ahí rechazaría menos de 180 s con la función anterior, y su escritura borraría los tiempos.
  f.ajustesTiempos = () => {
    const p = planVisible(), propios = [];
    if (!p) return {antes: [], despues: []};
    const piso = {entity: p.a.piso.entity, f, nombre: canal + L("piso apagado", "minimum off floor")};
    if (p.piso !== p.pisoMaster) propios.push({...piso, value: p.piso});
    entradas.forEach((x, i) => {
      if (p.final[i] !== p.base[i]) propios.push({entity: p.a.campos[i].entity, value: p.final[i], f, nombre: canal + ETIQUETAS_SALIDA[x.campo].toLowerCase()});
    });
    if (!propios.length || !reinicia()) return {antes: propios, despues: []};
    return {antes: [], despues: p.pisoMaster !== p.a.piso.value ? [{...piso, value: p.pisoMaster, loEscribeElMaster: true}, ...propios] : propios};
  };
  // Los cambios para la revisión, incluidos los que carga el piso.
  f.cambiosTiempos = () => {
    const p = planVisible();
    if (!p) return [];
    const cambio = (rotulo, antes, value) => antes === value ? null : `${rotulo} ${fmt(antes, 0)} → ${fmt(value, 0)} s`;
    return [cambio(L("Piso apagado", "Minimum off floor"), p.a.piso.value, p.piso),
      ...TIEMPOS_SALIDA.map((campo, i) => cambio(ETIQUETAS_SALIDA[campo], p.a.campos[i].value, p.final[i]))].filter(Boolean);
  };
  refrescar();
}
