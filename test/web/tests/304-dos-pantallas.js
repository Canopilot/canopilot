// Dos pantallas abiertas sobre la misma lista. El master la reemplaza entera: guardar en una no puede volver atrás lo que
// la otra cambió, agregó o quitó después de abrir.
{
  // Semilla: a (la edito acá), b (la cambia la otra), c (la quita la otra) y e (la quito acá). La otra agrega d.
  const dosPantallas = async (path, items, hash, editar, cambiar) => {
    const antes = await get(path), semilla = [...(path === "shortcuts" ? [] : antes[path]), ...items];
    const mandar = async (lista) => { const r = await post(path, {[path]: lista}); assert(r.ok, "el master no tomó " + path + ": " + r.error); };
    const f0 = window.fetch;
    let enviado = null;
    try {
      await mandar(semilla);
      await abrir(hash);
      const d = {...items[1], id: "dos_d", name: "Agregada por la otra"};
      await editar(async () => {
        const ahora = (await get(path))[path];
        await mandar([...ahora.filter((x) => x.id !== "dos_c").map((x) => x.id === "dos_b" ? cambiar(x) : x), d]);
        window.fetch = (u, o) => { if (String(u).endsWith("/cp/api/" + path) && o?.method === "POST") enviado = JSON.parse(o.body)[path]; return f0(u, o); };
      });
      await until(() => enviado, "el guardado de " + path);
      await sleep(300);
      const quedo = (await get(path))[path], uno = (id) => quedo.find((x) => x.id === id);
      const ids = quedo.map((x) => x.id).filter((id) => id.startsWith("dos_")).join();
      assert(uno("dos_d")?.name === "Agregada por la otra", path + ": se perdió lo que agregó la otra pantalla: " + ids);
      assert(JSON.stringify(uno("dos_b")) === JSON.stringify(cambiar(uno("dos_b"))), path + ": volvió atrás lo que cambió la otra: " + JSON.stringify(uno("dos_b")));
      assert(!uno("dos_c"), path + ": revivió lo que la otra quitó: " + ids);
      return {quedo, uno, ids, enviado: (id) => enviado.find((x) => x.id === id)};
    } finally { window.fetch = f0; pendiente = null; await post(path, {[path]: antes[path]}); }
  };
  const quitarCon = async (raiz, rotulo) => { const b = $$("button", raiz).find((x) => x.textContent === rotulo); assert(b, "falta " + rotulo); await clic(b); await clic(b); };
  // Lo que agregué se reconoce en lo que devuelve el master: reintentar un guardado que ya entró no es un choque de IDs.
  const reconocido = (r) => assert(contiene(r.uno("dos_a"), r.enviado("dos_a")), "el master devuelve otra cosa: " + JSON.stringify([r.uno("dos_a"), r.enviado("dos_a")]));

  await test("dos pantallas: guardar un ambiente conserva lo que la otra cambió, agregó o quitó", async () => {
    const base = (await get("controllers")).controllers.find((c) => c.id === "hr");
    const c = (id) => ({...base, id, name: id, enabled: false});
    const r = await dosPantallas("controllers", ["dos_a", "dos_b", "dos_c", "dos_e"].map(c), "controladores", async (laOtra) => {
      await escribir(campo(control("dos_a"), "Banda total (puntos)"), 9);
      await quitarCon(control("dos_e"), "Quitar ambiente");
      await laOtra();
      await guardar();
    }, (x) => ({...x, band: 7}));
    assert(r.uno("dos_a").band === 9 && r.ids === "dos_a,dos_b,dos_d", "no quedó lo mío: " + r.ids + " · " + JSON.stringify(r.uno("dos_a")));
    reconocido(r);
  });

  const regla = (id, text = "prueba " + id) => ({id, name: id, enabled: true, when: {kind: "time", at: "08:00"}, if: [], do: [{kind: "notify", text}]});
  const tarjetaRegla = (id) => $$("#app .card").find((x) => campo(x, "ID")?.value === id);
  await test("dos pantallas: guardar una regla no reactiva la que la otra pausó", async () => {
    const r = await dosPantallas("rules", ["dos_a", "dos_b", "dos_c", "dos_e"].map((id) => regla(id)), "reglas", async (laOtra) => {
      await escribir(campo(tarjetaRegla("dos_a"), "mensaje"), "cambiado aquí");
      await quitarCon(tarjetaRegla("dos_e"), "Quitar regla");
      await laOtra();
      await guardar();
    }, (x) => ({...x, enabled: false}));
    assert(r.uno("dos_a").do[0].text === "cambiado aquí" && r.ids === "dos_a,dos_b,dos_d", "no quedó lo mío: " + r.ids);
    reconocido(r);
  });

  await test("dos pantallas: una regla nueva con el ID que ya usó la otra avisa y no la pisa", async () => {
    const antes = await get("rules");
    try {
      await post("rules", {rules: [regla("dos_a")]});
      await abrir("reglas");
      await agregarParaTest("Agregar regla");
      const nueva = $(".added"), id = campo(nueva, "ID").value;
      await escribir(campo(nueva, "mensaje"), "la mía");
      await post("rules", {rules: [regla("dos_a"), regla(id, "la de la otra")]});
      await guardar();
      assert($("#app > .barra-guardar").textContent.includes("Otra pantalla ya usó el ID «" + id + "»"), "no avisó el choque: " + $("#app > .barra-guardar").textContent);
      assert((await get("rules")).rules.find((r) => r.id === id).do[0].text === "la de la otra", "pisó la regla de la otra pantalla");
    } finally { pendiente = null; await post("rules", antes); }
  });

  await test("dos pantallas: reintentar un alta que ya quedó aplicada no se toma como choque", async () => {
    const antes = await get("rules"), f0 = window.fetch;
    try {
      await post("rules", {rules: [regla("dos_a")]});
      await abrir("reglas");
      await agregarParaTest("Agregar regla");
      const nueva = $(".added"), id = campo(nueva, "ID").value;
      await escribir(campo(nueva, "mensaje"), "la mía");
      let posts = 0;
      window.fetch = async (u, o) => {
        const r = await f0(u, o);
        if (!String(u).endsWith("/cp/api/rules") || o?.method !== "POST" || ++posts > 1) return r;
        return new Response('{"error":"Aplicado, pero no se pudo guardar rules: rige hasta que el master reinicie"}', {status: 500});
      };
      await guardar();
      assert(posts === 1 && !$("#app > .barra-guardar").hidden, "el primer intento no quedó pendiente");
      await guardar();
      assert(posts === 2, "el reintento no salió: " + $("#app > .barra-guardar")?.textContent);
      assert((await get("rules")).rules.map((r) => r.id).join() === "dos_a," + id, "el reintento cambió la lista");
    } finally { window.fetch = f0; pendiente = null; await post("rules", antes); }
  });

  await test("dos pantallas: guardar un atajo conserva lo que la otra cambió, agregó o quitó, y lo muestra", async () => {
    const atajo = (id) => ({id, name: id, minutes: 15, actions: [{target: "deshumidificador", do: "off"}]});
    const r = await dosPantallas("shortcuts", ["dos_a", "dos_b", "dos_c", "dos_e"].map(atajo), "atajos", async (laOtra) => {
      await cambiarAtajo($('[data-shortcut-minutes="dos_a"]'), 45);
      await quitarCon(editorAtajo("dos_e"), "Quitar atajo");
      await laOtra();
      await guardar();
      await until(() => editorAtajo("dos_d") && !editorAtajo("dos_c"), "la lista como quedó");
    }, (x) => ({...x, minutes: 50}));
    assert(r.uno("dos_a").minutes === 45 && r.ids === "dos_a,dos_b,dos_d", "no quedó lo mío: " + r.ids);
    reconocido(r);
  });

  await test("dos pantallas: duplicar y quitar una tarea conserva lo que la otra cambió, agregó o quitó", async () => {
    const tarea = (id) => ({id, name: id, path: "manual", body: {output: "potencia/deshumidificador", on: true, minutes: 10}});
    const fila = (id) => $(`[data-task-id="${id}"]`), renombrar = (x) => ({...x, name: "Cambiada por la otra"});
    const semilla = () => ["dos_a", "dos_b", "dos_c"].map(tarea);
    const copia = await dosPantallas("tasks", semilla(), "control/tareas", async (laOtra) => {
      await until(() => fila("dos_a"), "las tareas");
      await laOtra();
      await clic($$("button", fila("dos_a")).find((b) => b.textContent === "Duplicar"));
    }, renombrar);
    assert(copia.ids === "dos_a,dos_b,dos_d" && copia.quedo.some((t) => t.name === "dos_a (copia)"), "la copia desarmó la lista: " + copia.quedo.map((t) => t.name).join());
    const baja = await dosPantallas("tasks", semilla(), "control/tareas", async (laOtra) => {
      await until(() => fila("dos_a"), "las tareas");
      await laOtra();
      await quitarCon(fila("dos_a"), "Quitar tarea");
    }, renombrar);
    assert(baja.ids === "dos_b,dos_d", "quitar no quitó sólo la mía: " + baja.ids);
  });

  await test("dos pantallas: guardar un sensor virtual conserva lo que la otra cambió, agregó o quitó", async () => {
    const puntos = (await get("virtuals")).virtuals[0].points;
    const virtual = (id) => ({id, name: id, op: "average", points: puntos});
    const editor = (id) => { const d = $(`details.virtual[data-virtual-id="${id}"]`); d.open = true; return d; };
    const r = await dosPantallas("virtuals", ["dos_a", "dos_b", "dos_c", "dos_e"].map(virtual), "dispositivos", async (laOtra) => {
      await elegir($("select", editor("dos_a")), "max");
      await quitarCon(editor("dos_e"), "Quitar sensor virtual");
      await laOtra();
      await clic(guardarVirtuales());
    }, (x) => ({...x, op: "min"}));
    assert(r.uno("dos_a").op === "max" && r.ids === "dos_a,dos_b,dos_d", "no quedó lo mío: " + r.ids);
    reconocido(r);
  });
}
