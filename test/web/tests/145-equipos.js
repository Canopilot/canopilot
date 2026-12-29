// «Corregir dirección» no borra el equipo hasta que la dirección nueva responda,
// y un alta a IP muerta no queda «Probando la conexión…» con el alta habilitada. Usa a80Mock / a80Alta / a80Agregar / a80Elegir
// de 80-alta-camino.js (el mismo archivo concatenado).

// El master pone el ID desde el host cuando el alta no trae ID (la sonda de «Corregir dirección» no lo trae); el mock del 80 no.
const ux5ConIdDeHost = (lista) => { const push = lista.push.bind(lista); lista.push = (x) => push({...x, id: x.id || x.host}); };
const ux5AltaMuerta = async (lista, nombre, ip, puerto) => {
  const alta = a80Alta(); alta.open = true;
  await a80Elegir(campo(alta, "Tipo"), "shelly");
  await escribir(campo(alta, "IP"), ip);
  await escribir(campo(alta, "Puerto"), puerto);
  await escribir(campo(alta, "Nombre"), nombre);
  // El alta normal no deja ficha si no contesta; la de IP muerta sale de «Agregar sin contacto».
  $("details.alta-sin-contacto", alta).open = true;
  await clic($$("button", alta).find((b) => b.textContent === "Agregar sin contacto"));
  await until(() => tarjeta(nombre), "la ficha sin contacto");
};
const ux5Corregir = async () => {
  const boton = await until(() => $$("#app button").find((b) => b.textContent === "Corregir dirección"), "el botón Corregir dirección");
  await clic(boton);
  return a80Alta();
};

await test("Corregir dirección no quita el equipo ni su nombre, y si la nueva no responde queda como estaba con el aviso", () => a80Mock("dispositivos", [], async (lista, envios) => {
  ux5ConIdDeHost(lista);
  await ux5AltaMuerta(lista, "clima3", "127.0.0.9", "6053");
  const alta = await ux5Corregir();
  assert(envios.every(([op]) => op !== "remove"), "Corregir dirección quitó algo antes de probar: " + JSON.stringify(envios));
  assert(campo(alta, "Nombre").value === "clima3", "el nombre no se conservó en el formulario: «" + campo(alta, "Nombre").value + "»");
  assert(campo(alta, "IP").value === "127.0.0.9" && campo(alta, "Puerto").value === "6053", "el formulario no trae la dirección del equipo");
  await escribir(campo(alta, "IP"), "127.0.0.7");
  ALTA_ESPERA_MS = 0;
  await clic($$("button", alta).find((b) => b.textContent === "Probar y cambiar dirección"));
  await until(() => /No responde en 127\.0\.0\.7:6053: revisar IP y puerto/.test($("[data-alta-estado]", a80Alta()).textContent) && /sigue como estaba, en 127\.0\.0\.9:6053/.test($("[data-alta-estado]", a80Alta()).textContent),
    "el aviso con la dirección que probó y la que quedó: " + $("[data-alta-estado]", a80Alta()).textContent);
  assert(!envios.some(([op, c]) => op === "remove" && c.id === "clima3"), "quitó el equipo aunque la dirección nueva no respondió: " + JSON.stringify(envios));
  assert(lista.length === 1 && lista[0].id === "clima3" && lista[0].host === "127.0.0.9" && lista[0].port === 6053,
    "el equipo no quedó como estaba (la sonda tiene que haberse quitado): " + JSON.stringify(lista.map((x) => [x.id, x.host, x.port])));
}));

// El cambio de dirección es atómico en el master (devices/probe con replace).
// Exige una sola sonda con replace y ningún devices/remove ni devices/add: el mismo equipo pasa a la dirección nueva con su ID, nombre, puerto y tipo.
await test("si la dirección nueva responde, el master muda el mismo equipo de una vez, con su ID y nombre, sin quitarlo ni volver a agregarlo", () => a80Mock("dispositivos", [], async (lista, envios) => {
  ux5ConIdDeHost(lista);
  await ux5AltaMuerta(lista, "clima3", "127.0.0.9", "6053");
  const alta = await ux5Corregir();
  await escribir(campo(alta, "IP"), "127.0.0.7");
  const antes = envios.length;
  lista.contestar = true; ALTA_ESPERA_MS = 6000;
  await clic($$("button", alta).find((b) => b.textContent === "Probar y cambiar dirección"));
  await until(() => lista.length === 1 && lista[0].host === "127.0.0.7", "el equipo en la dirección nueva: " + JSON.stringify(lista.map((x) => [x.id, x.host])), 9000);
  const nuevos = envios.slice(antes);
  assert(nuevos.length === 1 && nuevos[0][0] === "probe" && nuevos[0][1].replace === "clima3" && nuevos[0][1].host === "127.0.0.7" && nuevos[0][1].port === 6053 && nuevos[0][1].driver === "shelly",
    "no fue una sola sonda con replace: " + JSON.stringify(nuevos));
  assert(lista[0].id === "clima3" && lista[0].label === "clima3" && lista[0].port === 6053 && lista[0].driver === "shelly", "no conservó ID, nombre, puerto y tipo: " + JSON.stringify(lista[0]));
}));

await test("Corregir dirección prueba con la misma sonda del alta, sin agregar ni quitar fichas para probar", () => a80Mock("dispositivos", [], async (lista, envios) => {
  ux5ConIdDeHost(lista);
  await ux5AltaMuerta(lista, "clima3", "127.0.0.9", "6053");
  const alta = await ux5Corregir();
  await escribir(campo(alta, "IP"), "127.0.0.7");
  const antes = envios.length;
  ALTA_ESPERA_MS = 0;
  await clic($$("button", alta).find((b) => b.textContent === "Probar y cambiar dirección"));
  await until(() => /sigue como estaba, en 127\.0\.0\.9:6053/.test($("[data-alta-estado]", a80Alta()).textContent), "el aviso de que sigue como estaba");
  const nuevos = envios.slice(antes);
  assert(nuevos.some(([op, c]) => op === "probe" && c.host === "127.0.0.7" && c.port === 6053 && c.driver === "shelly" && c.replace === "clima3"), "no probó con devices/probe y replace: " + JSON.stringify(nuevos));
  assert(!nuevos.some(([op]) => op === "add" || op === "remove"), "para probar agregó o quitó fichas: " + JSON.stringify(nuevos));
}));

await test("un alta a una IP muerta espera 15 s, deshabilita el alta mientras prueba y después dice No responde en IP:puerto", () => a80Mock("dispositivos", [], async (lista, envios) => {
  assert(ALTA_ESPERA_MS === 15000, "la espera del alta es " + ALTA_ESPERA_MS + " ms, no 15000");
  const alta = a80Alta(); alta.open = true;
  await escribir(campo(alta, "IP"), "127.0.0.9");
  await escribir(campo(alta, "Puerto"), "6053");
  await escribir(campo(alta, "Nombre"), "clima4");
  ALTA_ESPERA_MS = 2500;
  await a80Agregar(alta);
  const agregar = $$("button", a80Alta()).find((b) => b.textContent === "Agregar");
  await until(() => /Probando la conexión con 127\.0\.0\.9:6053/.test($("[data-alta-estado]", a80Alta()).textContent), "el aviso Probando la conexión");
  assert(agregar.disabled, "«Agregar equipo» sigue habilitado mientras prueba");
  // Mientras prueba no hay ficha (ni «Dar de alta» que habilitar): sólo entra si contesta.
  assert(!tarjeta("clima4") && !lista.length, "apareció la ficha del equipo antes de que conteste");
  await until(() => /No responde en 127\.0\.0\.9:6053: revisar IP y puerto/.test($("[data-alta-estado]", a80Alta()).textContent), "el aviso No responde en IP:puerto: " + $("[data-alta-estado]", a80Alta()).textContent, 6000);
  assert(!agregar.disabled, "«Agregar equipo» quedó deshabilitado tras el aviso");
  assert(!/Probando la conexión/.test($("[data-alta-estado]", a80Alta()).textContent), "sigue diciendo «Probando la conexión…»");
}));
