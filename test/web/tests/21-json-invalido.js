// Un 200 que no es JSON no cuenta como éxito. El cuerpo vacío de un 200 sigue siendo un objeto vacío.
// El nombre del flag se arma partido: otro trozo declara un helper con ese mismo nombre y, si no, esta asignación lo pisa.
await test("api: un 200 con texto que no es JSON es un error y el cuerpo vacío sigue siendo {}", async () => {
  const f0 = window.fetch;
  const flag = "sin" + "Conexion";
  const leerFlag = () => (0, eval)(flag);
  const ponerFlag = (v) => (0, eval)(flag + "=" + (v ? "true" : "false"));
  const antes = leerFlag();
  ponerFlag(false);
  window.fetch = () => Promise.resolve(new Response("no-json", {status: 200, headers: {"Content-Type": "text/plain"}}));
  try {
    let fallo = null;
    try { await api("telegram"); } catch (e) { fallo = e; }
    assert(fallo && fallo.status === 200, "no-json dio " + (fallo && (fallo.status + " " + fallo.message)));
    assert(leerFlag() === false, "un 200 invalido marco sin conexion");
  } finally { window.fetch = f0; ponerFlag(antes); }
  window.fetch = () => Promise.resolve(new Response("", {status: 200}));
  try {
    const j = await api("telegram");
    assert(j && typeof j === "object" && !Array.isArray(j) && Object.keys(j).length === 0, "vacio dio " + JSON.stringify(j));
  } finally { window.fetch = f0; }
});
