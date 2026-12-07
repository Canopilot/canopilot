// node test/ayuda_cultivo_test.js — sin servidor ni hardware.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const fuente = fs.readFileSync("web/src/comun-base.js", "utf8");
const ayudaJs = fs.readFileSync("web/src/ayuda.js", "utf8");
const equipos = fs.readdirSync("web/src").filter((f) => /^(equipos.*|confirmar-equipo)\.js$/.test(f)).sort().map((f) => fs.readFileSync("web/src/" + f, "utf8")).join("\n");
class Nodo {
  constructor(tag, attrs = {}, hijos = []) {
    this.tagName = tag.toUpperCase(); this.attrs = {...attrs}; this.children = hijos.filter(Boolean);
    this.style = {}; this.listeners = {}; this.offsetHeight = 80;
    const clases = new Set();
    this.classList = {add: (s) => clases.add(s), remove: (s) => clases.delete(s), contains: (s) => clases.has(s)};
  }
  addEventListener(tipo, fn) { this.listeners[tipo] = fn; }
  setAttribute(k, v) { this.attrs[k] = v; }
  getAttribute(k) { return this.attrs[k]; }
  getBoundingClientRect() { return {left: 100, top: 100, bottom: 120}; }
  append(...hijos) { this.children.push(...hijos); }
  emitir(tipo, extra = {}) { this.listeners[tipo]?.({preventDefault() {}, ...extra}); }
}
const contexto = vm.createContext({
  L: (es) => es, inicial: (s) => s, nota: () => null,
  h: (tag, attrs, ...hijos) => new Nodo(tag, attrs, hijos),
  document: {activeElement: null, addEventListener() {}}, addEventListener() {}, innerWidth: 390, innerHeight: 844
});
vm.runInContext(fuente.slice(fuente.indexOf("let ayudaAbierta ="), fuente.indexOf('document.addEventListener("keydown"')) + "\n" + ayudaJs, contexto);
const wrap = vm.runInContext('ayuda("Explicación", "Campo")', contexto);
const b = wrap.children[0];
b.emitir("pointerenter", {pointerType: "mouse"});
b.emitir("pointerdown", {pointerType: "mouse"});
b.emitir("focus");
b.emitir("click");
assert.equal(b.getAttribute("aria-expanded"), "true", "el primer clic después de hover debe dejar la ayuda abierta");
b.emitir("pointerdown", {pointerType: "mouse"}); b.emitir("click");
assert.equal(b.getAttribute("aria-expanded"), "false", "el segundo clic cierra");
b.emitir("pointerdown", {pointerType: "touch"}); b.emitir("focus"); b.emitir("click");
assert.equal(b.getAttribute("aria-expanded"), "true", "el primer toque abre aunque el foco llegue antes del click");
b.emitir("pointerdown", {pointerType: "touch"}); b.emitir("click");
assert.equal(b.getAttribute("aria-expanded"), "false", "el segundo toque cierra");
const ayudaFuncion = vm.runInContext('HELP["Función"]', contexto);
assert.match(ayudaFuncion, /sensor/i, "la función también explica sensores");
assert.match(ayudaFuncion, /extractor/i, "la ayuda usa un ejemplo de cultivo");
assert.doesNotMatch(ayudaFuncion, /co2_valvula|lección 13/);
assert.match(equipos, /field\(L\("Función", "Function"\), role\)/);
assert.doesNotMatch(equipos, /L\("Sin familia", "No family"\)/);
console.log("Ayuda de cultivo: clic, toque y vocabulario OK");
