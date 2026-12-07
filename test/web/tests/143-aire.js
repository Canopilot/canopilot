// Aire: sin protocolo, el asistente queda arriba y la línea lo dice con un enlace; el checkbox deshabilitado
// dice por qué; sin lectura del canopy el rótulo lo dice; Dinámico sin guardar no es «pedida»; tras un corte con el
// protocolo conocido se ofrece volver a mandarlo. Telegram: token vacío explica qué falta, sin llamar al master.
// Respaldo: la descarga lleva la fecha en el nombre.
const mod143 = (idle, equipo = {}, campos = {}) => (s) => {
  s.aire = {...(s.aire || {}), enabled: true, mode: "phase", idle, output: "aire/aire", device: "aire", setpoint: 24, target: 25, temp: 30,
    emergency: false, alarm: false, door_open: false, ...campos,
    equipment: {device: "aire", assistant: true, configured: idle === "", ...equipo}};
};
const boton143 = (texto) => [...$$("button, a")].find((b) => b.textContent.trim() === texto);
// El device aire vivo, como lo lista /cp/api/devices. Sin él sinConexion() es verdadero y el asistente no aparece: así el
// test no depende de si el sim tiene el aire conectado en ese momento.
const aire143 = (protocolo = "Sin elegir") => ({devices: {devices: [{id: "aire", alive: true, silent: false,
  settings: [
    {entity: "select/Protocolo", value: protocolo, options: ["Sin elegir", "BGH", "Midea IR", "Coolix"]},
    {entity: "select/Tipo", value: "Frío", options: ["Frío", "Frío y calor"]}],
  diagnostics: [{entity: "text_sensor/Candidatos", value: "{\"estado\":\"idle\",\"candidatos\":[],\"protocolo\":\"\",\"paso\":0,\"total\":3}"}]}]}});

await test("aire sin protocolo: «Falta confirmar el protocolo» con enlace al asistente, y el asistente arriba de Control", async () => {
  await conEstado(mod143("sin_configurar"), async () => {
    const ctrl = await until(() => $("[data-aire-seccion=control]"), "la sección de control");
    const enlace = await until(() => boton143("Abrir el asistente"), "el enlace «Abrir el asistente»");
    assert(/Falta confirmar el protocolo/.test(document.body.textContent), "no dice que falta confirmar el protocolo");
    const asistente = $("[data-aire-asistente]");
    assert(asistente && (asistente.compareDocumentPosition(ctrl) & Node.DOCUMENT_POSITION_FOLLOWING), "el asistente no quedó arriba de Control");
    await clic(enlace);
    assert(!$("[data-aire-asistente]").hidden, "el enlace no abrió el asistente");
  }, "aire", aire143());
});

await test("«El aire respondió» deshabilitado dice por qué falta", async () => {
  await conEstado(mod143("sin_configurar"), async () => {
    await clic(await until(() => boton143("Abrir el asistente"), "el enlace «Abrir el asistente»"));
    const chk = await until(() => $("[data-aire-verificado]"), "el checkbox «El aire respondió»");
    assert(chk.disabled, "el checkbox no está deshabilitado sin prueba");
    const motivo = await until(() => $("[data-aire-responde-motivo]"), "el motivo del checkbox");
    assert(/prueba/.test(motivo.textContent), "el motivo no dice qué falta: " + motivo.textContent);
  }, "aire", aire143());
});

await test("canopy sin lectura: el rótulo dice que el aire no sabe la temperatura, no «Consigna pedida»", async () => {
  await conEstado(mod143("", {}, {temp: null}), async () => {
    const r = await until(() => $("[data-aire-consigna-rotulo]"), "el rótulo de la consigna");
    assert(r.textContent === "Sin lectura de la canopia: el aire no sabe la temperatura", "rótulo: " + r.textContent);
  }, "aire", aire143());
  await conEstado(mod143(""), async () => {
    const r = await until(() => $("[data-aire-consigna-rotulo]"), "el rótulo de la consigna");
    assert(r.textContent === "Consigna pedida", "con lectura cambió el rótulo: " + r.textContent);
  }, "aire", aire143());
});

await test("Dinámico sin guardar: el rótulo dice que la consigna todavía no se envió", async () => {
  await conEstado(mod143("", {}, {mode: "fixed"}), async () => {
    const modo = await until(() => [...$$("select")].find((s) => [...s.options].some((o) => o.value === "phase")), "el selector de modo");
    modo.value = "phase";
    modo.dispatchEvent(new Event("change", {bubbles: true}));
    await sleep(60);
    const r = $("[data-aire-consigna-rotulo]");
    assert(r.textContent === "Consigna calculada, no enviada", "rótulo sin guardar: " + r.textContent);
  }, "aire", aire143());
});

await test("tras un corte con protocolo conocido: «Volver a mandar BGH» reenvía el protocolo sin marcar la prueba", async () => {
  const f0 = window.fetch;
  const mandados = [];
  window.fetch = (u, o) => {
    if (String(u).endsWith("/cp/api/aire/equipment") && o && o.method === "POST") {
      mandados.push({ruta: "aire/equipment"});
      return Promise.resolve(new Response("{\"ok\":true}", {headers: {"Content-Type": "application/json"}}));
    }
    if (String(u).endsWith("/cp/api/devices/setting") && o && o.method === "POST") mandados.push({ruta: "devices/setting", ...JSON.parse(o.body)});
    return f0(u, o);
  };
  try {
    await conEstado(mod143("sin_respuesta", {configured: true, protocol: "BGH", type: "Frío"}), async () => {
      await clic(await until(() => boton143("Volver a mandar BGH"), "el botón «Volver a mandar BGH»"));
      await until(() => mandados.some((m) => m.entity === "select/Protocolo"), "el reenvío del protocolo al nodo");
      const prot = mandados.find((m) => m.entity === "select/Protocolo");
      assert(prot.device === "aire" && prot.value === "BGH", JSON.stringify(prot));
      assert(!mandados.some((m) => m.ruta === "aire/equipment"), "marcó la prueba como hecha: " + JSON.stringify(mandados));
    }, "aire", aire143("BGH"));
  } finally { window.fetch = f0; }
});

await test("Telegram sin token: explica qué falta y no llama al master", async () => {
  const f0 = window.fetch;
  let buscados = 0;
  window.fetch = (u, o) => {
    if (String(u).endsWith("/cp/api/telegram/buscar")) buscados++;
    return f0(u, o);
  };
  try {
    await conEstado((s) => {}, async () => {
      const token = await until(() => $("input[data-campo=telegram_token]"), "el campo del token");
      await escribir(token, "");
      await clic(await until(() => boton143("Buscar el chat"), "el botón «Buscar el chat»"));
      await until(() => [...$$("p")].find((p) => /Falta el token del bot/.test(p.textContent)), "el aviso de token vacío");
      assert(buscados === 0, "mandó la búsqueda sin token: " + buscados);
    }, "ajustes");
  } finally { window.fetch = f0; }
});

await test("respaldo: la descarga lleva la fecha en el nombre", async () => {
  const f0 = window.fetch, h0 = HTMLAnchorElement.prototype.click, cu = URL.createObjectURL;
  let pidio = false, nombre = null;
  window.fetch = (u, o) => {
    if (String(u).endsWith("/cp/api/backup")) {
      pidio = true;
      return Promise.resolve(new Response("{}", {headers: {"Content-Type": "application/json"}}));
    }
    return f0(u, o);
  };
  HTMLAnchorElement.prototype.click = function () { if (this.download) nombre = this.download; };
  URL.createObjectURL = () => "blob:canopilot-prueba";
  try {
    await conEstado((s) => {}, async () => {
      await clic(await until(() => boton143("Descargar respaldo"), "el botón «Descargar respaldo»"));
      await until(() => nombre, "el nombre de la descarga", 3000);
      assert(pidio, "no pidió el respaldo por fetch");
      assert(/^canopilot-config-\d{4}-\d{2}-\d{2}-\d{4}\.json$/.test(nombre), "nombre sin fecha: " + nombre);
    }, "ajustes");
  } finally { window.fetch = f0; HTMLAnchorElement.prototype.click = h0; URL.createObjectURL = cu; }
});
