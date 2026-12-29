function h(tag, attrs, ...kids) {
  const e = document.createElement(tag);
  for (const [k, v] of Object.entries(attrs || {})) {
    if (k.startsWith("on")) e.addEventListener(k.slice(2), v);
    else if (k === "class") e.className = v;
    else if (v !== undefined && v !== null && v !== false) e.setAttribute(k, v === true ? "" : v);
  }
  for (const k of kids.flat()) if (k !== null && k !== undefined && k !== false) e.append(k.nodeType ? k : String(k));
  // Un checkbox es interruptor salvo la casilla de selección múltiple (clase "casilla").
  if (tag === "input" && attrs?.type === "checkbox" && !/\bcasilla\b/.test(attrs.class || "")) e.setAttribute("role", "switch");
  if (tag === "summary") { e.classList.add("con-flecha"); if (!e.querySelector(".flecha,.chevron")) e.append(flechaMarca()); }
  return e;
}

// ---- Utilidades ----
const $ = (s) => document.querySelector(s);

function icono(nombre, clase = "") {
  const s = document.createElementNS("http://www.w3.org/2000/svg", "svg");
  s.setAttribute("viewBox", "0 0 24 24");
  s.setAttribute("class", "icon" + (clase ? " " + clase : ""));
  s.setAttribute("aria-hidden", "true");
  s.innerHTML = ICONOS[nombre];
  return s;
}

// Todos los plegables abren con su fila completa; el chevron es una marca a la derecha.
function flechaMarca() { return h("span", {class: "flecha", "aria-hidden": "true"}, icono("chevron")); }

function sumFlecha(...hijos) { return h("summary", {class: "con-flecha"}, h("span", {class: "sum-texto"}, ...hijos), flechaMarca()); }
// Fila de una lista que se abre en el lugar: el nombre a la izquierda y, a la derecha, el valor de hoy (texto o nodo).
function filaPlegable(rotulo, valor, attrs, ...hijos) {
  return h("details", {class: "card ajustes-seccion", ...attrs},
    h("summary", {class: "con-flecha"}, h("span", {class: "sum-texto"}, rotulo), valor ? h("span", {class: "fila-valor"}, valor) : null, flechaMarca()), ...hijos);
}

// Una tarjeta con un problema lleva el triángulo rojo después del título, y nada más; el motivo va en el nombre accesible y el tooltip.
function marcaProblema(motivo) { const m = h("span", {class: "marca-problema", role: "img"}, icono("alerta", "small")); pintarProblema(m, motivo); return m; }

function pintarProblema(marca, motivo) {
  const antes = marca.title;
  marca.hidden = !motivo; marca.setAttribute("aria-label", motivo || ""); marca.title = motivo || "";
  // Repintada en el lugar (Ambiente, Reglas, Integraciones): late si el motivo es nuevo y la visita ya lleva unos segundos.
  if (motivo && motivo !== antes && marca.isConnected && Date.now() - latidos.desde > 3000) { latir(marca); latidos.vistos.set(claveLatido(marca), latidos.dibujo); }
}

function toast(msg, undo, aviso) {
  const t = h("div", {class: "toast" + (aviso ? " warn" : ""), role: "status"}, h("span", {}, msg));
  let expiry;
  if (undo) t.append(requiereMaster(h("button", {onclick: async (e) => {
    e.currentTarget.disabled = true;
    clearTimeout(expiry);
    try { await undo(); t.remove(); toast(L("Orden deshecha", "Command undone")); }
    catch (err) { t.remove(); toast(err.message); }
  }}, L("Deshacer", "Undo"))));
  const cabecera = !undo && msg === T.guardado && !sinConexion && !errorActualizacion ? $(".top-tools") : null;
  if (cabecera) { cabecera.querySelectorAll(".toast").forEach((el) => el.remove()); t.classList.add("toast-cabecera"); }
  (cabecera || document.body).append(t);
  expiry = setTimeout(() => t.remove(), undo ? 6000 : 2200);
}

// Pregunta en el lugar, tras el botón tocado (ancla). Resuelve true si toca siTexto; false si toca Cancelar, si otra pregunta
// ocupa la misma ancla (esa se cierra en false) o si el ancla sale del DOM (se redibujó la pantalla): no se hace lo pedido.
function confirmarAqui(ancla, texto, siTexto, despuesDe = ancla) {
  return new Promise((resolver) => {
    if (!ancla.isConnected) return resolver(false);
    const previo = despuesDe.nextElementSibling;
    if (previo?.matches("[data-confirmar]")) previo._cerrar(false);
    let vigia = null;
    const cerrar = (ok) => {
      vigia?.disconnect();
      panel.remove();
      resolver(ok);
    };
    const panel = h("div", {class: "notice warning corte-panel", "data-confirmar": ""},
      h("p", {}, texto),
      h("div", {class: "acciones"},
        h("button", {type: "button", class: "danger", onclick: () => cerrar(true)}, siTexto),
        h("button", {type: "button", class: "ghost", onclick: () => cerrar(false)}, T.cancelar)));
    panel._cerrar = cerrar;
    despuesDe.after(panel);
    vigia = new MutationObserver(() => { if (!ancla.isConnected) cerrar(false); });
    vigia.observe(document.body, {childList: true, subtree: true});
  });
}

// conNombre: la palabra oculta va adentro («Día»), para cuando la insignia sola es el rótulo (cabecera, barras).
const insigniaFranja = (franja, conNombre = true) => {
  const dia = franja !== "night", nombre = dia ? L("Día", "Day") : L("Noche", "Night");
  const el = h("span", {class: "insignia-franja " + (dia ? "es-dia" : "es-noche"), title: nombre});
  el.innerHTML = SVG_FRANJA[dia ? "day" : "night"];
  if (conNombre) el.append(h("span", {class: "sr-only"}, nombre));
  return el;
};

// Quitar pide un segundo toque, como Restaurar respaldo: el primero cambia el rótulo y el segundo quita.
// La única confirmación de quitar: el primer toque pide «Confirmar: …», el segundo quita. confirmacion cambia ese texto
// (un equipo dice su nombre) y alPedir muestra lo que se va a perder mientras espera el segundo toque.
const quitarBoton = (rotulo, quitar, {confirmacion = null, alPedir = () => {}, chico = false, compacto = false} = {}) => {
  const b = h("button", {type: "button", class: "danger" + (chico || compacto ? " chico" : "") + (compacto ? " quitar-bloque" : ""),
    title: compacto ? rotulo : null, "aria-label": compacto ? rotulo : null, onclick: () => {
    if (b.dataset.listo !== "1") {
      b.dataset.listo = "1";
      const pregunta = confirmacion ? confirmacion() : L("Confirmar: ", "Confirm: ") + rotulo.toLowerCase();
      b.textContent = compacto ? L("Confirmar", "Confirm") : pregunta;
      if (compacto) b.setAttribute("aria-label", pregunta);
      alPedir();
      return;
    }
    quitar();
  }}, compacto ? "×" : rotulo);
  return b;
};

const nota = (input) => input._nota || (input._nota = h("div", {class: "nota", role: "alert", hidden: true}));

const empty = (msg) => h("p", {class: "empty"}, msg);

const intro = (msg) => h("p", {class: "intro"}, msg);

// El aviso vive fuera de #app: renderApp lo reemplaza en cada pantalla. Se arma una sola vez para no robar el foco.
function pintarClaveFabrica(activa) {
  const el = $("#clave-fabrica");
  if (!el) return;
  if (!activa) {
    el.hidden = true;
    el.replaceChildren();
    delete el.dataset.lista;
    return;
  }
  if (el.dataset.lista === "1") return;
  el.dataset.lista = "1";
  el.hidden = false;
  el.replaceChildren(icono("alerta", "small"), h("span", {}, L("Contraseña de fábrica en uso", "Factory password in use.")),
    h("a", {href: "#ajustes"}, L("Cambiarla", "Change it")));
}

// Sin sesión (api.js): arriba de todas las pantallas, con el botón que recarga para que el navegador pida usuario y clave.
function pintarSinSesion() {
  const el = $("#sin-sesion");
  if (!el) return;
  el.hidden = !sinSesion;
  el.replaceChildren(...(sinSesion ? [icono("alerta", "small"), h("span", {}, L("El master pide usuario y clave.", "The master is asking for the user and password.")),
    h("button", {type: "button", onclick: () => recargarParaEntrar()}, L("Entrar de nuevo", "Sign in again"))] : []));
}
