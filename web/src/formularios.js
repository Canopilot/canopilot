function irAlCampo(input) {
  for (let d = input.closest("details"); d; d = d.parentElement && d.parentElement.closest("details")) d.open = true;
  input.scrollIntoView?.({block: "center"});
  input.focus({preventScroll: true});
}
function quitarErrorJunto(ancla) {
  if (!ancla || !erroresJunto.has(ancla)) return;
  erroresJunto.get(ancla).remove();
  erroresJunto.delete(ancla);
}
function errorJunto(ancla, e, aviso = false) {
  // El toast avisa en el momento; la caja queda junto al formulario.
  toast(e.message, undefined, aviso);
  if (!ancla || !ancla.isConnected) return;
  quitarErrorJunto(ancla);
  const campo = e.campo ? document.querySelector(`#app [data-campo="${CSS.escape(e.campo)}"]`) : null;
  const caja = h("div", {class: "error-guardar" + (aviso ? " warn" : ""), role: "alert"}, h("span", {}, e.message),
    campo ? h("button", {type: "button", class: "enlace", onclick: () => irAlCampo(campo)}, L("Ir al campo", "Go to the field")) : null,
    h("button", {type: "button", class: "enlace", onclick: () => quitarErrorJunto(ancla)}, L("Descartar", "Dismiss")));
  if (ancla.classList.contains("barra-guardar")) ancla.append(caja);
  else (ancla.closest(".row, .acciones") || ancla).after(caja);
  erroresJunto.set(ancla, caja);
  if (campo) irAlCampo(campo);
}
// texto de ayuda: si se pasa, reemplaza al de HELP (el mismo rótulo puede significar otra cosa según dónde esté).
const field = (label, input, textoAyuda) => {
  label = inicial(label);
  const key = label.startsWith("Banda") ? "Banda" : /^(Band|Total band)/.test(label) ? "Band" : label.startsWith("Diferencia") ? "Diferencia" : label.startsWith("Difference") ? "Difference" : label;
  const id = "campo-" + (++helpId);
  input.id = id;
  return h("div", {}, h("label", {for: id}, label, textoAyuda ? ayuda(textoAyuda, label, key) : HELP[key] ? help(key) : null), input, nota(input));
};
// La respuesta a todo "Agregar": el elemento nuevo se resalta un momento y se lleva a la vista.
function added(el) {
  if (el.tagName === "DETAILS") el.open = true;
  el.classList.add("added");
  // Lo alto (un control entero) se alinea arriba para ver dónde empieza; lo bajo (una acción, una fase) queda al centro.
  el.scrollIntoView({block: el.getBoundingClientRect().height > innerHeight * 0.6 ? "start" : "center", behavior: matchMedia("(prefers-reduced-motion:reduce)").matches ? "auto" : "smooth"});
  setTimeout(() => el.classList.remove("added"), 1000);
  return el;
}
// Los demás interruptores quedan bloqueados mientras haya un editor visible.
function sincronizarInterruptoresDeLista(forms) {
  const visibles = forms.filter((f) => !f.removed && !f.el.closest("details.alta-editor:not([open])"));
  const abiertos = visibles.filter((f) => f.el.querySelector("details.editor")?.open);
  for (const f of visibles) f.bloquearInterruptor(abiertos.length > 0 && !abiertos.includes(f));
}

// Abrir el plegable crea un borrador. Cerrarlo lo conserva hasta Cancelar o Guardar.
// «Cancelar» quita sólo ese borrador: no toca otras ediciones ni la foto de vigilar.
function altaEditor(rotulo, crear, refrescar) {
  const alta = h("details", {class: "card alta-editor"}, sumFlecha(rotulo));
  const limpiar = () => { alta.open = false; alta.replaceChildren(sumFlecha(rotulo)); };
  alta.addEventListener("toggle", () => {
    if (!alta.isConnected || !alta.open || alta.querySelector(":scope > .card")) return;
    const el = crear();
    const cancelar = h("button", {type: "button", class: "ghost", "data-cancelar-borrador": ""}, L("Cancelar", "Cancel"));
    cancelar.addEventListener("click", (e) => {
      e.preventDefault();
      if (el._cancelarBorrador) el._cancelarBorrador();
      limpiar();
      refrescar();
    });
    el._trasQuitar = limpiar;
    (el._acciones ?? el).append(cancelar);
    alta.append(el);
    refrescar();
    added(el);
  });
  alta._limpiar = limpiar;
  return alta;
}
const num = (v, step) => h("input", {type: "number", step: step || "any", value: v ?? ""});
// Sin luz se conserva la hora que hubiera guardada.
// Renglón de una lista: el texto (y su ayuda) a la izquierda, el interruptor a la derecha. Tocar el texto también lo mueve.
let filasInterruptor = 0;
function filaInterruptor(rotulo, input, ayudaRotulo = null) {
  input.id = input.id || "interruptor-" + (++filasInterruptor);
  return h("div", {class: "fila-interruptor"}, h("label", {for: input.id}, rotulo), ayudaRotulo, input);
}
function camposHorarioLuz(fase, v) {
  const on = h("input", {type: "time", value: fase.lights_on || ""});
  const hours = num(fase.light_minutes / 60, "0.5");
  hours.dataset.campo = "horas-luz";
  const continua = h("input", {type: "checkbox", "data-continuous-light": ""});
  const campoOn = field(L("Prenden a las", "Lights on at"), on);
  const campoHoras = field(L("Horas de luz", "Hours of light"), hours);
  const notaHorario = h("p", {class: "mute", "data-horas-nota": ""});
  const campoContinua = h("label", {class: "chk"}, continua, L("Luz continua (24 horas)", "Continuous light (24 hours)"));
  const minutos = () => Math.round(Number(hours.value) * 60);
  const sinLuz = () => hours.value.trim() !== "" && minutos() === 0;
  const pintar = () => {
    on.disabled = sinLuz();
    campoOn.hidden = sinLuz();
    campoOn.querySelector("label").firstChild.textContent = continua.checked ? L("Referencia diaria", "Daily reference") : L("Prenden a las", "Lights on at");
    notaHorario.textContent = sinLuz() ? L("Sin luz programada en esta fase.", "No scheduled light in this phase.")
      : continua.checked ? L("Luz continua: no se apaga. La referencia diaria se usa para las reglas relativas al inicio del día.", "Continuous light stays on. Rules relative to the start of the day use the daily reference.") : "";
    notaHorario.hidden = !notaHorario.textContent;
    v.refresh();
  };
  continua.checked = fase.light_minutes === 1440;
  v.check(on, (hora) => hora ? null : L("Falta la hora de encendido", "The lights-on time is missing"), {text: true});
  v.check(hours, RULE.varias(RULE.requerido(L("Falta cuántas horas", "The hours are missing")), RULE.entre(0, 24, "\u00a0h"),
    (n) => Math.round(n * 60) === 1440 && !continua.checked ? L("Confirmar luz continua de 24 horas", "Confirm 24-hour continuous light") : null));
  continua.addEventListener("change", () => { if (continua.checked) hours.value = "24"; pintar(); });
  hours.addEventListener("input", () => { if (minutos() !== 1440) continua.checked = false; pintar(); });
  pintar();
  return {minutos,
    inicio: () => sinLuz() ? (on.value || fase.lights_on) : on.value,
    el: h("div", {class: "horario-luz"}, h("div", {class: "grid2"}, campoOn, campoHoras),
      campoContinua, notaHorario)};
}
// Conserva el input de cada formulario: validación, collect() y vigilar() siguen leyendo el mismo elemento.
function campoNivelLuz(input, rotulo = L("Nivel %", "Level %"), textoAyuda) {
  input.min = "1"; input.max = "100"; input.step = "1";
  const el = field(rotulo, input, textoAyuda);
  el.classList.add("nivel-luz");
  const slider = h("input", {type: "range", min: 1, max: 100, step: 1, "aria-label": rotulo + L(" (deslizador)", " (slider)")});
  const refrescar = () => {
    const vacio = input.value.trim() === "", n = Number(input.value);
    // Un valor inválido queda en el número con su error; nunca se redondea ni se recorta en el slider.
    if (!vacio && Number.isInteger(n) && n >= 1 && n <= 100) slider.value = String(n);
    else if (vacio) slider.value = slider.min;
    el.classList.toggle("vacio", vacio);
    slider.disabled = input.disabled || vacio;
  };
  for (const ev of ["input", "change"]) {
    input.addEventListener(ev, refrescar);
    slider.addEventListener(ev, () => {
      if (slider.disabled || input.disabled) return;
      input.value = slider.value;
      input.dispatchEvent(new Event(ev, {bubbles: true}));
    });
  }
  // El número sigue inmediatamente después del label, como esperan los helpers de los tests.
  el.append(slider, h("span", {class: "nivel-unidad", "aria-hidden": "true"}, "%"));
  refrescar();
  return {el, refrescar};
}
const text = (v, ph) => h("input", {type: "text", value: v ?? "", placeholder: ph || ""});
function select(options, value) {
  const s = h("select", {});
  // La opción vacía («Elegí…») va primero: un objeto pone antes las claves numéricas («1», «2»).
  const entradas = Object.entries(options), vacia = entradas.findIndex(([v]) => v === "");
  if (vacia > 0) entradas.unshift(...entradas.splice(vacia, 1));
  for (const [v, l] of entradas) s.append(h("option", {value: v, selected: v === value}, l));
  return s;
}
const val = (e) => e.value;
const cap = (opciones) => Object.fromEntries(Object.entries(opciones).map(([k, v]) => [k, inicial(v)]));
// ---- Validación en línea (reutilizable en cualquier formulario) ----
// Un error (rojo, junto al campo) deshabilita los botones guardados con guard() hasta corregirlo; una advertencia
// (ámbar) avisa pero deja guardar. Una regla recibe el número escrito (null si el campo está vacío) y el input, y
// devuelve null (bien), un texto (error) o {warn: texto}. Con {text: true} recibe el texto tal cual.
//   const v = validator();
//   v.check(cant, RULE.mayorQue(0, "Tiene que ser mayor que 0"));
//   v.guard(botonGuardar);
//   ...después de dibujar: v.refresh();
const RULE = {
  requerido: (msg = L("Falta completar este campo", "This field is required")) => (n) => n === null ? msg : null,
  mayorQue: (min, msg) => (n) => n !== null && !(n > min) ? msg || L("Tiene que ser mayor que ", "It must be greater than ") + min : null,
  noNegativo: (msg) => (n) => n !== null && n < 0 ? msg || L("No puede ser negativo", "It cannot be negative") : null,
  entre: (min, max, unidad = "") => (n) => n !== null && !(n >= min && n <= max)
    ? L("Tiene que estar entre ", "It must be between ") + min + L(" y ", " and ") + max + unidad : null,
  avisar: (test, msg) => (n) => n !== null && test(n) ? {warn: msg} : null,
  // La primera regla que se queja gana.
  varias: (...reglas) => (n, input) => { for (const r of reglas) { const x = r(n, input); if (x) return x; } return null; }
};
function validator() {
  const items = [], buttons = [];
  const v = {errors: 0,
    check(input, rule, opts = {}) {
      const n = nota(input);
      if (input.parentElement && !n.parentElement) input.after(n);
      items.push({input, rule, text: !!opts.text});
      input.addEventListener("input", () => v.refresh());
      input.addEventListener("change", () => v.refresh());
      return input;
    },
    guard(button) { button._validator = v; buttons.push(button); return button; },
    refresh() {
      let errors = 0, primerError = "";
      for (const {input, rule, text: asText} of items) {
        let res = null;
        // Lo que no está en pantalla (quitado, oculto o deshabilitado) no cuenta.
        if (input.isConnected && !input.disabled && !input.closest("[hidden]")) {
          const raw = input.value.trim();
          const n = asText ? raw : raw === "" ? (input.validity && input.validity.badInput ? NaN : null) : Number(raw);
          res = !asText && Number.isNaN(n) ? L("Escribir un número", "Enter a number") : rule(n, input);
        }
        const error = typeof res === "string" ? res : null, warn = res && res.warn ? res.warn : null;
        const n = nota(input);
        n.textContent = error || warn || "";
        n.hidden = !(error || warn);
        n.classList.toggle("warn", !error && !!warn);
        if (error) input.setAttribute("aria-invalid", "true"); else input.removeAttribute("aria-invalid");
        if (error) { errors++; if (!primerError) primerError = error; }
      }
      v.errors = errors;
      const plegado = items.map((x) => x.input).find((i) => i.getAttribute("aria-invalid") === "true" && i.closest("details:not([open])"));
      for (const b of buttons) {
        b.disabled = errors > 0 || !!b._bloqueo || (b.dataset.order ? pendingOrders.has(b.dataset.order) : false);
        b.title = errors > 0 ? L("Corregir los campos en rojo", "Fix the fields in red") : "";
        // El motivo va a la vista debajo del botón: el title sólo aparece con el mouse encima.
        if (!b._motivo) b._motivo = h("p", {class: "nota warn", "data-motivo-guardar": ""});
        if (b.isConnected && !b._motivo.isConnected) b.after(b._motivo);
        b._motivo.hidden = errors === 0;
        b._motivo.textContent = errors > 0 ? L("Para guardar: ", "To save: ") + primerError : "";
        if (b.hasAttribute("data-requiere-master")) pintarDisponibilidadMaster(b);
        if (plegado && !b._irCampo && b.isConnected) {
          b._irCampo = h("button", {type: "button", class: "enlace", "data-ir-campo": ""}, L("Hay un campo en rojo plegado: ir", "There is a folded field in red: go"));
          b.after(b._irCampo);
        }
        if (b._irCampo) {
          b._irCampo.hidden = !plegado;
          b._irCampo.onclick = () => { if (plegado) { irAlCampo(plegado); v.refresh(); } };
        }
      }
      return errors === 0;
    }
  };
  return v;
}
const fval = (e) => e.value === "" ? null : Number(e.value);
