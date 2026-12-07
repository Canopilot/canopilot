// node test/luces_descartar_test.js — sin servidor ni hardware.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const app = fs.readFileSync("web/src/comun-app.js", "utf8");
const luces = fs.readFileSync("web/src/luces.js", "utf8");
const ctx = vm.createContext({
  L: (es) => es, T: {guardando: "Guardando…"}, quitarErrorJunto() {}, errorJunto() {}, requiereMaster: (b) => b, pintarDisponibilidadMaster() {},
  h: (tag, attrs, ...children) => ({tag, ...attrs, children, setAttribute(k, v) { this[k] = v; }})
});
vm.runInContext(app.slice(app.indexOf("function barraGuardar("), app.indexOf("function confirmarSalida(")), ctx);
(async () => {
  let dirty = true, observer, saves = 0, discards = 0, complete;
  const vig = {hay: () => dirty, aviso: () => ({}), observar: (fn) => { observer = fn; }};
  ctx.vig = vig;
  ctx.save = () => { saves++; return new Promise((resolve) => { complete = resolve; }); };
  ctx.discard = () => { discards++; dirty = false; observer(); };
  const barra = vm.runInContext('barraGuardar(vig, save, () => true, null, "Guardar cambios", discard)', ctx);
  const discard = barra.children.find((el) => el.children?.includes("Descartar"));
  const save = barra.children.find((el) => el.children?.includes("Guardar cambios"));
  assert(discard, "falta Descartar junto a Guardar");
  observer();
  discard.onclick();
  assert.equal(discards, 1);
  assert.equal(saves, 0, "Descartar no debe guardar");
  assert.equal(barra.hidden, true, "se oculta la barra al descartar");
  dirty = true; observer();
  const saving = save.onclick();
  assert.equal(discard.disabled, true, "no descartar mientras hay un guardado en curso");
  discard.onclick();
  assert.equal(discards, 1);
  complete(); await saving;
  assert.equal(discard.disabled, false);
  assert.match(luces, /barraGuardar\(vig, guardar, \(\) => v\.refresh\(\), v, undefined, \(\) => go\(\)\)/, "Luces restaura la configuración mediante una recarga de la misma pantalla");
  console.log("Luces: Descartar sin guardar y bloqueo durante guardado OK");
})().catch((e) => { console.error(e); process.exitCode = 1; });
