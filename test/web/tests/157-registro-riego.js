// T54 «Regué»: anota un riego a mano (litros y hora opcionales); no pide riego ni toca programas.
await test("Anotar riego: manda litros y minutos atrás a irrigation/hand, sin pedir riego", () => conRiego(async (fx) => {
  fx.data.state.irrigation = {running: false, today: [], next: []};
  await abrir("riego", true);
  const tarjeta = await until(() => $('[data-riego="regue"]'), "la tarjeta Anotar riego");
  tarjeta.open = true;
  const anotar = $$("button", tarjeta).find((b) => b.textContent === "Anotar");
  assert(anotar && !anotar.disabled, "falta el botón Anotar o está bloqueado");
  await escribir(campo(tarjeta, "Litros"), 3);
  const hace = new Date(Date.now() - 90 * 60000), p = (n) => String(n).padStart(2, "0");
  await escribir(campo(tarjeta, "Hora (vacío: ahora)"), hace.getFullYear() + "-" + p(hace.getMonth() + 1) + "-" + p(hace.getDate()) + "T" + p(hace.getHours()) + ":" + p(hace.getMinutes()));
  await clic(anotar);
  const pedido = await until(() => fx.llamadas.find((l) => l.path === "irrigation/hand"), "el POST irrigation/hand");
  assert(pedido.body.liters === 3 && Math.abs(pedido.body.ago_min - 90) <= 1, "cuerpo inesperado: " + JSON.stringify(pedido.body));
  assert(!fx.llamadas.some((l) => l.path === "irrigate" || l.path === "manual"), "anotar pidió riego");
}));

await test("Anotar riego: sin datos manda el cuerpo vacío (ahora) y una hora futura o de hace más de 48 h bloquea", () => conRiego(async (fx) => {
  fx.data.state.irrigation = {running: false, today: [], next: []};
  await abrir("riego", true);
  const tarjeta = await until(() => $('[data-riego="regue"]'), "la tarjeta Anotar riego");
  tarjeta.open = true;
  const anotar = $$("button", tarjeta).find((b) => b.textContent === "Anotar");
  const hora = campo(tarjeta, "Hora (vacío: ahora)"), p = (n) => String(n).padStart(2, "0");
  const texto = (d) => d.getFullYear() + "-" + p(d.getMonth() + 1) + "-" + p(d.getDate()) + "T" + p(d.getHours()) + ":" + p(d.getMinutes());
  await escribir(hora, texto(new Date(Date.now() + 3 * 3600000)));
  assert(anotar.disabled, "deja anotar una hora futura");
  await escribir(hora, texto(new Date(Date.now() - 49 * 3600000)));
  assert(anotar.disabled, "deja anotar una hora de hace más de 48 h");
  await escribir(hora, "");
  assert(!anotar.disabled, "sin hora no deja anotar");
  await clic(anotar);
  const pedido = await until(() => fx.llamadas.find((l) => l.path === "irrigation/hand"), "el POST irrigation/hand");
  assert(Object.keys(pedido.body).length === 0, "el cuerpo no es vacío: " + JSON.stringify(pedido.body));
}));
