// Editor de ambientes: el motivo de Guardar queda a la vista, una salida nueva no arranca con una función puesta, y con objetivo de CO₂ inválido la vista previa queda pendiente y no calcula.
const botonGuardar = () => $$("button", $(".barra-guardar")).find((b) => b.textContent === "Guardar cambios");

await test("control: Guardar bloqueado muestra el motivo debajo del botón", async () => {
  await abrir("controladores");
  await agregarParaTest("Agregar ambiente");
  const nuevo = $$("#app .card[data-control]").pop();
  await escribir(campo(nuevo, "ID"), "hr");
  const guardar = botonGuardar();
  assert(guardar && guardar.disabled, "Guardar tendría que estar bloqueado con un identificador repetido");
  const motivo = $("[data-motivo-guardar]", $(".barra-guardar"));
  assert(motivo && visible(motivo), "Guardar bloqueado sin motivo visible junto al botón");
  assert(/Ya hay un ambiente/.test(motivo.textContent), "el motivo no nombra el error: " + motivo.textContent);
  assert(guardar.compareDocumentPosition(motivo) & Node.DOCUMENT_POSITION_FOLLOWING, "el motivo no queda después del botón");
});

await test("control: una salida nueva arranca en «Elegir…» y Guardar no deja pasar sin función", async () => {
  await abrir("controladores");
  await agregarParaTest("Agregar ambiente");
  const nuevo = $$("#app .card[data-control]").pop();
  // Primero la fuente: el motivo sale del primer error en orden, y sin fuente el primero sería esa, no la función.
  marcar(nuevo, "clima", true);
  await clic($$("button", nuevo).find((b) => b.textContent === "Agregar salida"));
  const salida = $$(".sub", nuevo).filter((s) => campo(s, "Función")).pop();
  const rol = campo(salida, "Función");
  assert(rol.value === "", "la salida nueva arranca con una función puesta: «" + rol.value + "»");
  assert($$("option", rol).some((o) => o.textContent === "Elegir…"), "falta la opción «Elegir…» en Función");
  const guardar = botonGuardar();
  assert(guardar && guardar.disabled, "deja guardar una salida sin función");
  const motivo = $("[data-motivo-guardar]", $(".barra-guardar"));
  assert(motivo && /Elegir una función/.test(motivo.textContent), "el motivo no dice qué falta: " + (motivo ? motivo.textContent : "(sin motivo)"));
});

await test("control: con objetivo de CO₂ inválido la vista previa queda pendiente y no calcula", async () => {
  await abrir("controladores");
  await agregarParaTest("Agregar ambiente");
  const nuevo = $$("#app .card[data-control]").pop();
  const mira = campo(nuevo, "Mira");
  mira.value = "co2"; mira.dispatchEvent(new Event("change"));
  await escribir(campo(nuevo, "Objetivo"), "-100");
  const ej = $(".ejemplo-diferencia", nuevo);
  const dicen = (el) => (el && !el.hidden ? el.textContent : "");
  assert(/pendiente/i.test(dicen(ej)), "la vista previa no queda marcada como pendiente: «" + dicen(ej) + "»");
  for (const el of [ej, $(".frase-banda-editor", nuevo), $(".frase-banda", nuevo)]) {
    assert(!/[-−]\s?\d/.test(dicen(el)), "calcula con un objetivo inválido: «" + dicen(el) + "»");
  }
});
