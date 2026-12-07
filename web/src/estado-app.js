let nombresPuntosGuardados = Object.create(null);
let slotsPuntosGuardados = Object.create(null);
let slotsPuntosVisibles = Object.create(null);
// Un "Agregar" que guarda y vuelve a dibujar la pantalla (una fase, un equipo) deja acá el título de la tarjeta nueva para resaltarla al volver.
let recien = null;
// Salidas recién configuradas: salidasRecien se fija al guardar y pasa a salidasVisita al entrar a Estado; sólo dura esa visita.
let salidasRecien = null;
// Lo que el usuario escribió en la pantalla de estado sobrevive a los refrescos.
const drafts = {};
function kept(id, input) {
  input.dataset.draft = id;
  if (drafts[id] !== undefined) input.value = drafts[id];
  input.addEventListener("input", () => { drafts[id] = input.value; });
  return input;
}
