// Reglas: reglas, condiciones, acciones, avisos y ayudas.

  await test("Otro: Ambiente no lo ofrece aunque falten los límites", () => {
    const antes = LIM;
    try {
      LIM = null;
      const f = controllerForm({id: "hr", name: "", variable: "rh", source: {op: "single", points: []}, targets: [], band: 5,
        outputs: [{role: "extractor", direction: "lowers"}], enabled: false}, [], [], validator());
      const rol = $$("select", f.el).find((s) => [...s.options].some((o) => o.value === "extractor"));
      assert(rol && ![...rol.options].some((o) => o.value === "otro"), "Ambiente ofrece Otro sin límites");
    } finally { LIM = antes; }
  });

  await test("Otro: Far Red ofrece un grupo de 2 salidas y guarda referencia por título", async () => {
    const devices = ["a", "b"].map((id) => ({id, status: "confirmed", room: "Sala", links: [{entity: "switch/Salida", key: id + "/rele", role: "otro", label: "Far Red"}]}));
    const regla = {id: "far-red", enabled: true, when: {kind: "time", at: "10:01"}, if: [], do: [{kind: "switch", group: "Far Red", on: true, minutes: 2}]};
    await conReglasSimuladas([regla], async () => conEstado((fx) => { fx.outputs.push(...devices.map((d) => ({key: d.links[0].key, on: false}))); }, async () => {
      const c = $$("#app .card").find((x) => campo(x, "ID")?.value === "far-red");
      const equipo = campo(c, "Equipo"), grupos = [...equipo.options].filter((o) => o.textContent === "Far Red (2 salidas)");
      assert(grupos.length === 1 && equipo.value === grupos[0].value, "no ofrece el grupo una sola vez");
      assert(![...equipo.options].some((o) => ["a/rele", "b/rele"].includes(o.value)), "ofrece los miembros además del grupo");
      assert(/prender «Far Red»/.test($(".regla-frase", c)?.textContent || c.textContent), "el resumen pierde el título");
      const f0 = window.fetch; let enviado;
      window.fetch = (u, o) => String(u).endsWith("/cp/api/rules") && o?.method === "POST"
        ? (enviado = JSON.parse(o.body), Promise.resolve(new Response('{"ok":true}'))) : f0(u, o);
      try {
        await escribir(campo(c, "Nombre"), "Far Red revisado");
        await clic(guardarPantalla());
        await until(() => enviado, "regla guardada");
        const a = enviado.rules.find((r) => r.id === "far-red").do[0];
        assert(a.group === "Far Red" && !("output" in a), "guardó claves en lugar del grupo: " + JSON.stringify(a));
        const evento = partEditor({kind: "device", output: "a/rele", state: "on"}, WHEN, "", null, null, "cuando");
        const condicion = partEditor({kind: "device", output: "a/rele", on: true}, IF, "if-", null, null, "si");
        for (const f of [evento, condicion]) assert(![...campo(f.el, "Equipo").options].some((o) => /2 salidas/.test(o.textContent)), "ofrece grupos fuera de acciones");
      } finally { window.fetch = f0; pendiente = null; }
    }, "reglas", {devices: {devices}}));
  });

  await test("reglas slider: sincroniza el input original, valida y recolecta el porcentaje", async () => {
    generation++; clearInterval(timer);  // la pantalla que dejó la prueba anterior no termina de dibujarse encima y pisa CTX
    const anterior = CTX;
    CTX = {...CTX, salidas: ["luz/dim", "luz/rele"], salidasAccion: ["luz/dim", "luz/rele"], dimmables: new Set(["luz/dim"])};
    const v = validator(), f = partEditor({kind: "dim", output: "luz/dim", percent: 40, ramp_min: 0}, DO, "", null, v, "hacer");
    document.body.append(f.el);
    try {
      const numero = campo(f.el, "%"), slider = $('input[type="range"]', f.el);
      assert(slider && slider.value === "40" && !slider.disabled, "falta slider de regla");
      await escribir(slider, 63); assert(numero.value === "63" && f.collect().percent === 63, "slider no actualiza el porcentaje recolectado");
      await escribir(numero, 81); assert(slider.value === "81", "número no actualiza slider de regla");
      for (const malo of [0, 101, 33.5]) {
        await escribir(numero, malo);
        assert(numero.getAttribute("aria-invalid") === "true" && slider.value === "81", "regla acepta nivel inválido o mueve slider: " + malo);
      }
      await escribir(numero, ""); assert(slider.disabled && f.collect().percent === null, "vacío inventa un nivel");
      await escribir(numero, 50); assert(!slider.disabled && slider.value === "50", "no reactiva slider");
      await elegir(campo(f.el, "Equipo"), "luz/rele");
      assert(numero.disabled && slider.disabled && f.collect().percent === 50, "relé no deshabilita ambos o pierde el nivel");
      await elegir(campo(f.el, "Equipo"), "luz/dim");
      assert(!numero.disabled && !slider.disabled, "dimmer no reactiva el control");
    } finally { f.el.remove(); CTX = anterior; }
  });

  await test("ui: condicion de dia del ciclo o de la fase: desde o hasta, sin rango vacio, y ayuda en cada campo", async () => {
    const v=validator(), f=partEditor({kind:"day",of:"phase"},IF,"if-",null,v,"si");
    const box=h("div",{},f.el), button=h("button",{},"Guardar prueba");box.append(button);v.guard(button);document.body.append(box);
    const [desde,hasta]=$$('input[type=number]',f.el);
    const escribe=(input,texto)=>{input.value=texto;input.dispatchEvent(new Event("input",{bubbles:true}));};
    try {
      const valores=$$("option", f.el).map((o) => o.value);
      assert(valores.includes("cycle") && valores.includes("phase"), "falta elegir ciclo o fase para la cuenta de días");
      assert($$(".help", f.el).length >= 4, "falta la ayuda de la condición o de algún campo de día");
      v.refresh(); assert(button.disabled && v.errors>0, "un día sin desde ni hasta se puede guardar");
      escribe(desde,"5"); v.refresh(); assert(!button.disabled, "sólo desde 5 no se bloquea");
      escribe(hasta,"3"); v.refresh(); assert(button.disabled, "desde 5 hasta 3 se puede guardar");
      escribe(hasta,"9.5"); v.refresh(); assert(button.disabled, "un día que no es entero se puede guardar");
      escribe(hasta,"9"); v.refresh(); assert(!button.disabled, "el rango 5 a 9 no se deja guardar");
      const r=f.collect(); assert(r.kind==="day" && r.of==="phase" && r.from===5 && r.to===9, "no junta el rango: "+JSON.stringify(r));
      escribe(desde,""); escribe(hasta,""); v.refresh(); assert(button.disabled, "sin desde ni hasta se puede guardar");
      const frase=(si)=>fraseRegla({id:"dia",name:"dia",enabled:true,when:{kind:"time",at:"10:00"},if:[si],do:[{kind:"notify",text:"x"}]});
      assert(frase({kind:"day",of:"cycle",from:5,to:10}).includes("es entre el día 5 y el 10 del ciclo"), "la frase no dice el rango del ciclo: "+frase({kind:"day",of:"cycle",from:5,to:10}));
      assert(frase({kind:"day",of:"phase",to:7}).includes("es hasta el día 7 de la fase activa"), "la frase no dice el hasta de la fase");
    } finally { box.remove(); }
  });
  await test("reglas 24 h: ventana igual se bloquea hasta elegir dia completo", async () => {
    const v=validator(), f=partEditor({kind:"between",from:"08:00",to:"08:00"},IF,"if-",null,v,"si");
    const box=h("div",{},f.el), button=h("button",{},"Guardar prueba");box.append(button);v.guard(button);document.body.append(box);
    try {
      v.refresh(); assert(button.disabled && v.errors>0,"horas iguales entran sin confirmacion");
      const full=$('input[type=checkbox]',f.el);assert(full,"falta seleccion Todo el dia");
      full.checked=true;full.dispatchEvent(new Event("change",{bubbles:true}));v.refresh();
      assert(!button.disabled,"dia completo explicito queda bloqueado");
      const data=f.collect();assert(data.all_day===true && data.from===data.to,"payload no confirma dia completo");
      assert(/todo el día/i.test(fraseRegla({when:{kind:"time",at:"10:00"},if:[data],do:[]})),"resumen sigue mostrando intervalo vacio");
      full.checked=false;full.dispatchEvent(new Event("change",{bubbles:true}));v.refresh();
      assert(button.disabled,"quitar confirmacion vuelve a permitir igualdad");
      const times=$$('input[type=time]',f.el);times[0].value="22:00";times[1].value="02:00";
      times[1].dispatchEvent(new Event("input",{bubbles:true}));v.refresh();
      assert(!button.disabled && f.collect().all_day!==true,"ventana nocturna valida no puede guardarse");
    } finally {box.remove();}
  });

  await test("reglas 24 h: 24 horas requiere tilde y muestra ancla diaria configurable", async () => {
    await abrir("fases");const card=$('details.fase[open]');assert(card,"falta fase activa");
    const getField=(label)=>{const l=$$('label',card).find(x=>x.firstChild?.textContent===label);return l && document.getElementById(l.htmlFor);};
    const hours=getField("Horas de luz");assert(hours,"faltan horas");
    const full=$('[data-continuous-light]',card);assert(full,"falta confirmacion de luz continua");
    const original=hours.value, referencia=getField("Prenden a las")?.value;
    hours.value="24";hours.dispatchEvent(new Event("input",{bubbles:true}));
    assert(hours.getAttribute("aria-invalid")==="true","24h escritas no piden confirmacion");
    full.checked=true;full.dispatchEvent(new Event("change",{bubbles:true}));
    assert(!hours.hasAttribute("aria-invalid"),"confirmacion no habilita 24h");
    const anchor=getField("Referencia diaria");assert(anchor?.value===referencia,"cambiar a luz continua pisó la referencia diaria");
    assert(/sin apagado|no se apaga/i.test(card.innerText),"ancla se presenta como encendido fisico");
    const luzResumen=()=>$$(".resumen .fase-cols > span",card)[2]?.lastChild.textContent||"";
    await until(()=>luzResumen()==="continua","resumen de luz continua");
    assert(!/\d:\d/.test(luzResumen()),"resumen inventa encendido fisico");
    anchor.value="06:30";anchor.dispatchEvent(new Event("input",{bubbles:true}));
    assert(anchor.value==="06:30","ancla no es configurable");
    hours.value=original;hours.dispatchEvent(new Event("input",{bubbles:true}));
    assert(!full.checked && getField("Prenden a las"),"horario normal no se recupera");
    pendiente=null;
  });

  // Sin lectura de CO₂: tarjeta amarilla aun sin objetivo y aviso en la franja de salud; Telegram lo manda el master a los 10 min.
  const TXT_SIN_LECTURA_CO2 = "Sin lectura de CO₂";

  const sinLecturaCo2 = (mod, fn) => conEstado((fx) => { sinCo2(fx); mod(fx); },
    async () => fn($(".metric.co2"), [...document.querySelectorAll(".salud .notice")].map((n) => n.textContent)),
    "estado", {phases: {phases: []}, controllers: {controllers: [{id: "gas", variable: "co2", enabled: true, band: 100}]}});

  await test("CO2 sin lectura: amarillo y aviso en salud, con y sin objetivo", async () => {
    for (const objetivo of [1000, undefined]) await sinLecturaCo2((fx) => fx.controllers.push(co2Vivo({value: null, target: objetivo, no_data: true, why: "no_data"})), (m, avisos) => {
      assert(m && m.dataset.estado === "warn", "controlador sin dato, objetivo " + objetivo + ": " + (m && m.dataset.estado));
      assert(avisos.some((t) => t.includes(TXT_SIN_LECTURA_CO2)), "falta el aviso en salud: " + JSON.stringify(avisos));
    });
    await sinLecturaCo2((fx) => fx.sensors.push({key: "clima/co2", value: null, age_s: 700}), (m, avisos) => {
      assert(m && m.dataset.estado === "warn", "sensor sin valor y sin controlador: " + (m && m.dataset.estado));
      assert(avisos.some((t) => t.includes(TXT_SIN_LECTURA_CO2)), "falta el aviso en salud: " + JSON.stringify(avisos));
    });
  });

  await test("CO2 sin lectura: con lectura o sin CO2 en la sala no hay aviso", async () => {
    await sinLecturaCo2((fx) => fx.controllers.push(co2Vivo()), (m, avisos) => assert(m && !avisos.some((t) => t.includes(TXT_SIN_LECTURA_CO2)), "con lectura: " + JSON.stringify(avisos)));
    await sinLecturaCo2(() => {}, (m, avisos) => assert(!m && !avisos.some((t) => t.includes(TXT_SIN_LECTURA_CO2)), "sin CO2: " + JSON.stringify(avisos)));
  });

  await test("reglas: el equipo de Hacer es un selector con las salidas de la sala", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const equipos = $$("label", reglaCard()).filter((x) => x.firstChild?.textContent === "Equipo").map((x) => x.nextElementSibling);
      const sel = equipos[equipos.length - 1];  // el de "Prender/apagar", la última acción de la regla de prueba
      assert(sel && sel.tagName === "SELECT", "el equipo no es un selector: " + (sel && sel.tagName));
      const v = opciones(sel);
      for (const k of ["potencia/aire", "potencia/deshumidificador", "potencia/co2"]) assert(v.includes(k), "falta " + k + " en " + v.join(", "));
      // el riego se maneja en Riego: ni la bomba ni las válvulas son acción de una regla
      for (const k of ["riego/bomba", "riego/zona1"]) assert(!v.includes(k), "ofrece la salida de riego " + k);
      assert(!v.includes("clima/temp"), "ofrece un sensor como equipo");
      assert(sel.value === "potencia/deshumidificador", "no quedó elegida la salida guardada: " + sel.value);
    });
  });

  await test("reglas: sensores, controladores, fases y reglas también son selectores", async () => {
    await conReglas([REGLA], async () => {
      // los tests de antes crean y borran virtuales y renombran equipos: que la sala vuelva a publicar
      for (let i = 0; i < 100; i++) { const k = (await get("state")).sensors.map((x) => x.key); if (["clima/temp", "clima/rh"].every((x) => k.includes(x))) break; await sleep(100); }
      await abrir("reglas");
      const c = reglaCard();
      assert(c, "no aparece la regla de prueba");
      const sensor = campo(c, "sensor", 0);
      assert(sensor && sensor.tagName === "SELECT", "el sensor de Cuando no es un selector");
      const v = opciones(sensor);
      for (const k of ["clima/temp", "clima/rh", "riego/flujo", "potencia/deshumidificador_duty"]) assert(v.includes(k), "falta " + k + " entre los sensores");
      assert(sensor.value === "clima/temp", "sensor elegido: " + sensor.value);
      assert(campo(c, "sensor", 1).tagName === "SELECT", "el sensor de Si no es un selector");
      const ctrl = campo(c, "ambiente");
      assert(ctrl.tagName === "SELECT" && opciones(ctrl).includes("hr") && ctrl.value === "hr", "controlador: " + ctrl.tagName);
      const fases = $$("label", c).filter((x) => x.textContent.toLowerCase().startsWith("fase")).map((x) => x.nextElementSibling);
      assert(fases.length === 2 && fases.every((f) => f.tagName === "SELECT" && opciones(f).includes("vege")), "las fases no son selectores");
      const regla = campo(c, "regla");
      assert(regla.tagName === "SELECT" && opciones(regla).includes("aviso_calor"), "la regla a activar no es un selector");
      assert($$("label", c).filter((x) => x.firstChild?.textContent.toLowerCase() === "equipo").every((x) => x.nextElementSibling.tagName === "SELECT"), "hay un equipo en texto libre");
    });
  });

  await test("reglas: un equipo guardado que ya no existe se ve marcado y guardar no lo borra", async () => {
    const fantasma = JSON.parse(JSON.stringify(REGLA));
    fantasma.if = [];
    fantasma.do = [{kind: "switch", output: "potencia/deshumidificador", on: true, minutes: 0}];
    await conReglas([fantasma], async () => {
      // La salida real potencia/deshumidificador sale sólo de la lista de la UI: así se ve como "no existe".
      await conEstado((fx) => { fx.outputs = fx.outputs.filter((o) => o.key !== "potencia/deshumidificador"); }, async () => {
        const sel = campo(reglaCard(), "equipo");
        assert(sel.value === "potencia/deshumidificador", "no quedó elegido el equipo guardado: " + sel.value);
        assert(/no existe/.test(sel.selectedOptions[0].textContent), "no avisa que no existe");
        // El guardado requiere un cambio real; la salida debe seguir siendo la guardada.
        const nombre = campo(reglaCard(), "Nombre"); nombre.value += " revisada"; nombre.dispatchEvent(new Event("input", {bubbles: true}));
        guardarPantalla().click();
        await sleep(500);
        const guardadas = (await get("rules")).rules.find((r) => r.id === "prueba");
        assert(guardadas && guardadas.do[0].output === "potencia/deshumidificador", "guardar cambió el equipo: " + JSON.stringify(guardadas && guardadas.do));
      }, "reglas");
    });
  });

  await test("flujo reglas: crear una regla con sensor y equipo elegidos de las listas", async () => {
    const antes = await get("rules");
    try {
      await abrir("reglas");
      await agregarParaTest("Agregar regla");
      await sleep(100);
      const c = $$("#app .card").find((x) => campo(x, "ID") && campo(x, "ID").value.startsWith("regla"));
      assert(c, "no apareció la regla nueva");
      const cuando = $$("select", c)[0];
      cuando.value = "sensor"; cuando.dispatchEvent(new Event("change"));
      const sensor = campo(c, "sensor", 0);
      sensor.value = "clima/temp";
      campo(c, "valor").value = "28";
      campo(c, "sostenido min").value = "5";
      const accion = $$("select", c).find((s) => opciones(s).includes("switch") && s.value === "notify");
      accion.value = "switch"; accion.dispatchEvent(new Event("change"));
      const equipo = campo(c, "equipo");
      equipo.value = "potencia/deshumidificador";
      await guardar(0);
      const r = (await get("rules")).rules.find((x) => x.id.startsWith("regla"));
      assert(r && r.when.kind === "sensor" && r.when.key === "clima/temp" && r.when.value === 28, "cuando: " + JSON.stringify(r && r.when));
      assert(r.do[0].kind === "switch" && r.do[0].output === "potencia/deshumidificador", "hacer: " + JSON.stringify(r.do));
    } finally { await post("rules", antes); }
  });

  await test("flujo reglas: sostenido de rampa de luces se guarda con la casilla y deja los minutos apagados", async () => {
    const antes = await get("rules");
    try {
      await abrir("reglas");
      await agregarParaTest("Agregar regla");
      await sleep(100);
      const c = $$("#app .card").find((x) => campo(x, "ID") && campo(x, "ID").value.startsWith("regla"));
      assert(c, "no apareció la regla nueva");
      const cuando = $$("select", c)[0];
      cuando.value = "sensor"; cuando.dispatchEvent(new Event("change"));
      campo(c, "sensor", 0).value = "clima/temp";
      campo(c, "valor").value = "28";
      const rampa = $$("label.chk", c).find((x) => x.textContent.includes("rampa de luces")).querySelector("input");
      rampa.checked = true; rampa.dispatchEvent(new Event("change"));
      assert(campo(c, "sostenido min").disabled, "con la rampa marcada, los minutos tienen que quedar deshabilitados");
      const accion = $$("select", c).find((s) => opciones(s).includes("switch") && s.value === "notify");
      accion.value = "switch"; accion.dispatchEvent(new Event("change"));
      campo(c, "equipo").value = "potencia/deshumidificador";
      await guardar(0);
      const r = (await get("rules")).rules.find((x) => x.id.startsWith("regla"));
      assert(r && r.when.kind === "sensor" && r.when.sustain_ramp === true, "cuando: " + JSON.stringify(r && r.when));
    } finally { await post("rules", antes); }
  });

  await test("reglas: nada de texto null bajo Cuando", async () => {
    await abrir("reglas");
    assert(!$("#app").innerText.split("\n").some((l) => l.trim() === "null"), "hay una línea null");
  });

  await test("ayudas: Control y virtuales explican campos; tap abre y cierra tooltip", async () => {
    await abrir("controladores");
    assert(!$(".intro"), "Control conserva la introducción repetida");
    for (const texto of ["Fuente", "Banda", "Función", "Sentido"])
      assert($$(".help").some((b) => b.getAttribute("aria-label").includes(texto)), "falta ayuda " + texto);
    // El «?» de la prioridad (cabecera de Control) no es ayuda de un campo: se toma el primero de un campo.
    const b = $(".help-wrap .help");
    b.click(); assert(b.getAttribute("aria-expanded") === "true" && visible(document.getElementById(b.getAttribute("aria-controls"))), "tap no abre");
    assert(b.closest("details.editor")?.open, "la ayuda sigue dentro del editor cerrado");
    b.click(); assert(b.getAttribute("aria-expanded") === "false", "tap no cierra");
    await abrir("dispositivos");
    assert($$(".help", tarjeta("Sensores virtuales")).some((b) => /Cuenta/.test(b.getAttribute("aria-label"))), "falta ayuda de Cuenta en Equipos");
    await abrir("reglas");
    assert($$(".help").some((b) => /Condiciones/.test(b.getAttribute("aria-label"))), "falta ayuda de condiciones");
  });

  // ---- Reglas explicada y Estado de un vistazo ----
  const tooltipDe = (b) => document.getElementById(b.getAttribute("aria-controls"));

  await test("ayuda: el ? abre con hover, foco y tap, se cierra con Esc y con un toque afuera, y hay uno abierto a la vez", async () => {
    await abrir("reglas");
    const [b, b2] = $$(".help-wrap .help");
    const abierta = (x) => x.getAttribute("aria-expanded") === "true" && visible(tooltipDe(x));
    const esc = () => document.dispatchEvent(new KeyboardEvent("keydown", {key: "Escape", bubbles: true}));
    assert(!abierta(b) && !visible(tooltipDe(b)), "arranca abierto");
    assert(b.getAttribute("aria-describedby") === b.getAttribute("aria-controls"), "el ? no describe su campo con el tooltip");
    b.dispatchEvent(new PointerEvent("pointerenter", {pointerType: "mouse"}));
    assert(abierta(b), "el hover no abre");
    b.dispatchEvent(new PointerEvent("pointerdown", {pointerType: "mouse", bubbles: true}));
    b.click();
    assert(abierta(b), "el primer clic después de hover cerró la ayuda");
    b.dispatchEvent(new PointerEvent("pointerdown", {pointerType: "mouse", bubbles: true}));
    b.click();
    assert(!abierta(b), "el segundo clic no cerró la ayuda");
    b.dispatchEvent(new PointerEvent("pointerenter", {pointerType: "mouse"}));
    esc();
    assert(!abierta(b), "Esc no cierra lo abierto con hover");
    b.focus();
    if (!abierta(b)) b.dispatchEvent(new FocusEvent("focus"));  // la ventana de prueba puede no tener el foco del sistema
    assert(abierta(b), "el foco no abre");
    esc();
    assert(!abierta(b), "Esc no cierra lo abierto con el foco");
    b.blur();
    b.dispatchEvent(new PointerEvent("pointerdown", {pointerType: "touch", bubbles: true}));
    b.click();
    assert(abierta(b), "el tap no abre");
    b.dispatchEvent(new PointerEvent("pointerdown", {pointerType: "touch", bubbles: true}));
    b.click();
    assert(!abierta(b), "el segundo tap no cierra");
    b.click();
    assert(abierta(b), "click no abre");
    b2.click();
    assert(abierta(b2) && !abierta(b), "hay dos ayudas abiertas a la vez");
    const r = tooltipDe(b2).getBoundingClientRect();
    assert(r.left >= 0 && r.right <= innerWidth && r.top >= 0 && r.bottom <= innerHeight, "el tooltip se sale de la pantalla: " + JSON.stringify(r));
    document.body.dispatchEvent(new PointerEvent("pointerdown", {pointerType: "touch", bubbles: true}));
    assert(!abierta(b2), "un toque afuera no cierra");
    b.dispatchEvent(new PointerEvent("pointerenter", {pointerType: "mouse"}));
    b.dispatchEvent(new PointerEvent("pointerleave", {pointerType: "mouse"}));
    assert(!abierta(b), "al sacar el mouse no cierra");
  });

  await test("reglas: explica qué es una regla (cuándo → qué hace) y cada tipo de evento, condición y acción trae su ?", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const botonAyuda = $('[aria-label="Ayuda: Reglas"]', $(".control-cab"));
      const textoAyuda = botonAyuda && document.getElementById(botonAyuda.getAttribute("aria-controls"));
      assert(botonAyuda && !$(".intro") && /Cuando.*condiciones.*acciones/.test(textoAyuda?.textContent || ""), "falta la explicación en la ayuda");
      const c = reglaCard();
      for (const t of ["Cuando", "Si", "Hacer"])
        assert($$(".section-label", c).some((s) => s.textContent.startsWith(t) && $(".help", s)), "la sección " + t + " no tiene ?");
      const textos = new Set();
      for (const etiqueta of ["Evento", "Condición", "Tipo de acción"]) {
        const sel = campo(c, etiqueta);
        assert(sel && sel.tagName === "SELECT", "no hay selector '" + etiqueta + "'");
        for (const o of [...sel.options]) {
          sel.value = o.value;
          sel.dispatchEvent(new Event("change"));
          const b = $(".help", sel.previousElementSibling);
          assert(b, "'" + o.textContent + "' (" + etiqueta + ") no tiene ?");
          const texto = tooltipDe(b).textContent;
          assert(texto.length >= 25, "la ayuda de '" + o.textContent + "' es muy corta: " + texto);
          assert(!textos.has(texto), "la ayuda de '" + o.textContent + "' repite otra: " + texto);
          textos.add(texto);
        }
      }
      assert(textos.size >= 16, "faltan ayudas de tipos: " + textos.size);
    });
  });

  await test("reglas: todo campo de escribir de un evento, condición o acción, y el nombre corto, tiene su ?", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const c = reglaCard();
      assert($(".help", campo(c, "ID").previousElementSibling), "el nombre corto no tiene ?");
      let vistos = 0;
      for (const etiqueta of ["Evento", "Condición", "Tipo de acción"]) {
        const sel = campo(c, etiqueta);
        for (const o of [...sel.options]) {
          sel.value = o.value;
          sel.dispatchEvent(new Event("change"));
          for (const i of $$("input[type=number], input[type=time], input[type=text]", sel.closest(".sub"))) {
            vistos++;
            const l = i.parentElement.querySelector("label");
            assert(l && $(".help", l) && tooltipDe($(".help", l)).textContent.length >= 15, "'" + (l && l.firstChild.textContent) + "' de " + o.textContent + " no tiene ?");
          }
        }
      }
      assert(vistos >= 12, "no recorrí los campos: " + vistos);
    });
  });

  // ---- Avisar por Telegram en las reglas, hora de 24 h y fases con nombre ----
  const AVISO = {id: "avisotest", name: "", enabled: true, when: {kind: "light", light: "on", offset_min: 0}, if: [],
    do: [{kind: "notify", text: "Hace calor: {clima/temp}"}]};

  const sinTg = {configured: false, pending: false, last: null, test: null};

  await test("reglas: los minutos antes o después de las luces son enteros", async () => {
    await conReglas([AVISO], async () => {
      await abrir("reglas");
      const minutos = campo(tarjeta("avisotest"), "minutos antes (−) o después (+)");
      await escribir(minutos, "-7.5");
      assert(minutos.getAttribute("aria-invalid") === "true" && guardarPantalla().disabled, "deja guardar -7,5 min, que el master no acepta");
      await escribir(minutos, "-7");
      assert(minutos.getAttribute("aria-invalid") !== "true" && !guardarPantalla().disabled, "no deja guardar -7 min");
    });
  });

  await test("avisos: la acción se llama 'Avisar por Telegram' y su ? explica {hora}, {clave} y el anti-repetición", async () => {
    await conReglas([AVISO], async () => {
      await abrir("reglas");
      const c = tarjeta("avisotest");
      const tipo = campo(c, "Tipo de acción");
      const opcion = [...tipo.options].find((o) => o.value === "notify");
      assert(opcion && opcion.textContent === "Avisar por Telegram", "la opción dice: " + (opcion && opcion.textContent));
      assert(tipo.value === "notify", "no quedó elegida la acción guardada");
      const mensaje = campo(c, "Mensaje");
      assert(mensaje && mensaje.value === "Hace calor: {clima/temp}", "falta el campo Mensaje con el texto guardado");
      const ayuda = tooltipDe($(".help", mensaje.previousElementSibling)).textContent;
      for (const parte of ["{hora}", "{clima/temp}", "coma", "—", "silenciado", "10\u00a0min"]) assert(ayuda.includes(parte), "la ayuda no menciona " + parte + ": " + ayuda);
    });
  });

  await test("avisos: sin Telegram configurado la acción lo dice con un link a Ajustes, y con Telegram no", async () => {
    await conReglas([AVISO], async () => {
      await conTelegram([sinTg], {status: 400, body: {}}, async () => {
        const c = tarjeta("avisotest");
        const falta = $(".telegram-falta", c);
        assert(falta && /no está configurado/i.test(falta.textContent), "no avisa que falta configurar Telegram: " + c.innerText);
        assert($("a", falta) && $("a", falta).getAttribute("href") === "#ajustes", "falta el link a Ajustes");
        const marca = $("summary h2 .marca-problema", c);
        assert(marca && !marca.hidden && marca.getAttribute("aria-label") === "Avisa por Telegram, que no está configurado", "sin el triángulo en el título: " + (marca && marca.outerHTML));
      }, "reglas");
      await conTelegram([{configured: true, pending: false, last: null, test: null}], {status: 200, body: {ok: true}}, async () => {
        assert(!$(".telegram-falta", tarjeta("avisotest")), "avisa que falta Telegram estando configurado");
        assert($("summary h2 .marca-problema", tarjeta("avisotest")).hidden, "triángulo con Telegram configurado");
      }, "reglas");
    });
  });

  await test("avisos: Probar manda el texto de la acción y muestra si llegó; sin texto no manda", async () => {
    await conReglas([AVISO], async () => {
      const llegó = {configured: true, pending: false, last: null, test: {ok: true, status: 200, detail: "", age_s: 0}};
      await conTelegram([llegó], {status: 200, body: {ok: true}}, async (llamadas) => {
        const c = tarjeta("avisotest");
        const probarAviso = () => $$("button", c).find((b) => b.textContent === "Probar");
        assert(probarAviso(), "la acción no tiene botón Probar");
        const mensaje = campo(c, "Mensaje");
        await escribir(mensaje, "");
        await clic(probarAviso());
        assert(llamadas.prueba === 0, "mandó una prueba sin texto");
        assert(/Escribir el mensaje/.test(c.innerText), "no pide el mensaje: " + c.innerText);
        await escribir(mensaje, "Hace calor: {clima/temp}");
        await clic(probarAviso());
        await until(() => /llegó/.test(c.innerText), "que diga que llegó");
        assert(llamadas.prueba === 1 && JSON.parse(llamadas.cuerpo).text === "Hace calor: {clima/temp}", "mandó otra cosa: " + llamadas.cuerpo);
        assert(!probarAviso().disabled, "Probar quedó bloqueado");
      }, "reglas");
      await conTelegram([sinTg], {status: 400, body: {error: "cargar el token del bot y el chat de Telegram"}}, async () => {
        const c = tarjeta("avisotest");
        await clic($$("button", c).find((b) => b.textContent === "Probar"));
        await until(() => /cargar el token/.test(c.innerText), "el motivo de que no salió");
      }, "reglas");
    });
  });

  await test("avisos: la regla de ejemplo de la sala avisa de verdad (calor → notify con el valor)", async () => {
    const r = (await get("rules")).rules.find((x) => x.id === "aviso_calor");
    assert(r && r.when.kind === "sensor" && r.when.key === "clima/temp" && r.do.length === 1 && r.do[0].kind === "notify" && /\{clima\/temp\}/.test(r.do[0].text),
      "aviso_calor: " + JSON.stringify(r));
  });

  await test("avisos: Estado muestra el panel con los activos y el historial plegado", async () => {
    await abrir("estado");
    const panel = await until(() => $(".card.avisos"), "el panel de avisos en Estado");
    assert(/Avisos/.test(panel.querySelector("h2")?.textContent || ""), "el panel no tiene título Avisos");
    const historial = panel.querySelector("details.avisos-historial");
    assert(!historial || !historial.open, "el historial debe ir plegado");
    // Sin activos la tarjeta dice «Sin alarmas activas» (antes «Sin avisos activos»).
    assert(panel.querySelector("ul.avisos-activos") || /Sin alarmas activas/.test(panel.textContent), "no dice ni los activos ni que no hay");
  });

  await test("avisos: un guardado parcial sale como advertencia y no como error", async () => {
    const f0 = window.fetch;
    const texto = "Aplicado, pero no se pudo guardar: rige hasta que el master reinicie";
    try {
      window.fetch = (u, o) => String(u).endsWith("/cp/api/settings")
        ? Promise.resolve(new Response(JSON.stringify({ok: false, error: texto}), {status: 500, headers: {"Content-Type": "application/json"}})) : f0(u, o);
      await save("settings", {alert_repeat_min: 30});
    } finally { window.fetch = f0; }
    const aviso = $$(".toast").find((t) => t.textContent.includes(texto));
    assert(aviso, "no aparece el toast con el texto del guardado parcial");
    assert(aviso.classList.contains("warn"), "el guardado parcial no sale como advertencia");
    aviso.remove();
  });

  await test("reglas: el selector de sensor dice 'Clima · Temperatura' y guarda la clave; los botones dicen qué quitan", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const c = reglaCard();
      const sensor = campo(c, "sensor", 0);
      const texto = (k) => [...sensor.options].find((o) => o.value === k)?.textContent;
      assert(texto("clima/temp") === "Clima · Temperatura" && texto("clima/rh") === "Clima · Humedad", "opciones: " + [...sensor.options].map((o) => o.textContent).join(" | "));
      assert(texto("clima1/clima/temp") === "Clima 1 · Temperatura", "el punto de un equipo: " + texto("clima1/clima/temp"));
      assert(sensor.value === "clima/temp", "no quedó elegido el sensor guardado");
      const rotulos = [...sensor.options].map((o) => o.textContent);
      assert(new Set(rotulos).size === rotulos.length, "hay dos sensores con el mismo nombre: " + rotulos.join(" | "));
      assert(!rotulos.some((t) => /\w\/\w/.test(t.replace(" (no existe)", ""))) , "queda una clave cruda: " + rotulos.filter((t) => /\w\/\w/.test(t)));
      const botones = $$("button", c).map((b) => b.getAttribute("aria-label") || b.textContent);
      assert(botones.filter((t) => t === "Quitar acción").length === 4 && botones.filter((t) => t === "Quitar condición").length === 3 && botones.filter((t) => t === "Quitar regla").length === 1,
        "botones: " + botones.join(" | "));
      assert(!botones.includes("Quitar") && !botones.includes("Agregar"), "queda un botón sin decir qué: " + botones.join(" | "));
      assert(altaParaTest("Agregar regla"), "falta la tarjeta Agregar regla");
    });
  });

  await test("ayudas: VPD y CO2 muestran sus campos al cambiar variable y los guardan", async () => {
    const f0 = window.fetch;
    let guardado;
    const c = {id: "hoja", variable: "vpd", source: {op: "average", points: ["clima"]}, targets: [], band: .2,
      outputs: [{role: "deshumidificador", direction: "lowers"}], enabled: true, pulse_s: 5, wait_s: 120};
    window.fetch = (u, o) => {
      if (String(u).endsWith("/cp/api/controllers")) {
        if (o?.method === "POST") { guardado = JSON.parse(o.body); return Promise.resolve(new Response('{"ok":true}')); }
        return Promise.resolve(new Response(JSON.stringify({controllers: [c]})));
      }
      return f0(u, o);
    };
    try {
      await abrir("controladores");
      const form = control("hoja"), variable = campo(form, "Mira");
      const pulse = campo(form, "Pulso mínimo s"), pulseMax = campo(form, "Pulso máximo s"), wait = campo(form, "Espera de mezcla s");
      assert(!campo(form, "Offset de hoja °C") && !visible(pulse), "campos de VPD incorrectos");
      variable.value = "co2"; variable.dispatchEvent(new Event("change"));
      // Un ambiente guardado conserva su banda al cambiar variable: ahora debe ser válida para CO₂.
      await escribir($$("label", form).find((l) => l.firstChild.textContent.startsWith("Banda total")).nextElementSibling, 100);
      assert(visible(pulse) && visible(pulseMax) && visible(wait), "campos CO2 no aparecieron");
      assert(pulseMax.value === "", "sin pulso máximo el campo arranca vacío: " + pulseMax.value);
      pulse.value = "7"; pulseMax.value = "25"; wait.value = "150";
      await clic(guardarPantalla());
      await until(() => guardado, "el Guardar de los campos CO2");
      assert(!("leaf_offset" in guardado.controllers[0]) && guardado.controllers[0].pulse_s === 7 && guardado.controllers[0].pulse_max_s === 25 && guardado.controllers[0].wait_s === 150, "perdió los campos: " + JSON.stringify(guardado));
    } finally { window.fetch = f0; }
  });

  await test("reglas: el selector de control de una acción «cambiar objetivo» muestra el nombre del control", async () => {
    const antes = await get("controllers");
    try {
      await post("controllers", {controllers: antes.controllers.map((c) => c.id === "hr" ? {...c, name: "Humedad del clima"} : c)});
      await conReglas([REGLA], async () => {
        await abrir("reglas");
        const sel = campo(reglaCard(), "ambiente");
        assert(sel && sel.value === "hr" && [...sel.options].some((o) => o.value === "hr" && o.textContent === "Humedad del clima"), "opciones: " + [...sel.options].map((o) => o.value + "=" + o.textContent));
      });
    } finally { await post("controllers", antes); }
  });

  await test("reglas: cada regla muestra su frase y el editor plegado; una regla nueva llega con el editor abierto", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas", true);
      const card = reglaCard();
      assert(card && $(".frase-regla", card).textContent.length > 10 && $("details.editor", card) && !$("details.editor", card).open, "regla guardada: frase y editor plegado");
      const editor = $("details.editor", card);
      assert(!campo(editor, "Nombre").checkVisibility(), "los campos de la regla no tendrían que verse plegados");
      const toggle = $("summary .regla-interruptor input", card);
      assert(toggle && visible(toggle), "el interruptor quedó oculto con el editor");
      const enabled = toggle.checked;
      await clic(toggle.closest("label"));
      assert(toggle.checked !== enabled && !editor.open, "el interruptor no cambió solo");
      assert(!$(".barra-guardar").hidden && (await get("rules")).rules.find((rule) => rule.id === REGLA.id)?.enabled === enabled,
        "no dejó el cambio pendiente para guardar");
      await clic(toggle.closest("label"));
      await agregarParaTest("Agregar regla");
      const nueva = $(".added");
      assert(nueva && $("details.editor", nueva).open, "una regla nueva tiene que llegar con el editor abierto");
    });
  });

  await test("helper manual: arranca sin vencimiento; destildado, vacío son 30 min; CO2 no ofrece la casilla", async () => {
    await conOrdenes(async (llamadas) => conPanelesManualesParaTest(["potencia/deshumidificador", "potencia/co2"], async (panelDe) => {
      let fila = panelDe("potencia/deshumidificador");
      const casilla = fila.querySelector('input[type=checkbox]');
      assert(casilla.checked, "el manual no arranca sin vencimiento");
      casilla.checked = false; casilla.dispatchEvent(new Event("change"));
      const mins = fila.querySelector('input[type=number]'); mins.value = ""; mins.dispatchEvent(new Event("input"));
      await clic($$("button", fila).find((b) => b.dataset.modo === "ON"));
      assert(llamadas[0].body.minutes === 30, JSON.stringify(llamadas));
      fila = panelDe("potencia/deshumidificador");
      const sinFin = fila.querySelector('input[type=checkbox]'); sinFin.checked = true; sinFin.dispatchEvent(new Event("change"));
      await clic($$("button", fila).find((b) => b.dataset.modo === "ON"));
      assert(llamadas[1].body.minutes === 0, "casilla no manda 0");
      assert(!panelDe("potencia/co2").querySelector('input[type=checkbox]'), "CO2 ofrece sin vencimiento");
      const co2 = panelDe("potencia/co2").querySelector('input[type=number]'); co2.value = "0"; co2.dispatchEvent(new Event("input"));
      await clic($$("button", panelDe("potencia/co2")).find((b) => b.dataset.modo === "ON"));
      assert(llamadas.length === 2, "CO2 aceptó 0");
      sinFin.checked = false; sinFin.dispatchEvent(new Event("change"));
    }));
  });

  // Estos helpers prueban climate legado; la sala de aire dedicado publica switch/number.
  const aireClimateManualParaTest = (fx) => {
    let salida = fx.outputs.find((o) => o.key === "potencia/aire");
    if (!salida) {
      salida = {key: "potencia/aire", climate: true, on: false, observed: false, manual: false,
        manual_cmd: null, manual_remaining_s: null, owner: "base", cause: "", since_s: 2};
      fx.outputs.push(salida);
    }
    return salida;
  };

  await test("helper aire: Deshacer restaura modo, temperatura y plazo manual conocidos", async () => {
    manualHistory.delete("potencia/aire");
    await conOrdenes(async (llamadas) => {
      await conEstado((fx) => { aireClimateManualParaTest(fx).manual = false; }, async (fx) => {
        const o = fx.outputs.find((o) => o.key === "potencia/aire");
        await conPanelesManualesParaTest([o.key], async (panelDe) => {
          let fila = panelDe(o.key);
          const casilla = fila.querySelector('input[type=checkbox]'); casilla.checked = false; casilla.dispatchEvent(new Event("change"));
          const mins = fila.querySelector('input[type=number]'); mins.value = "10"; mins.dispatchEvent(new Event("input"));
          // ACK de la primera orden: el snapshot aislado tambien informa el ON manual solicitado.
          Object.assign(o, {manual: true, on: true, manual_cmd: {on: true, mode: "cool", temp: 24}});
          await clic($$("button", fila).find((b) => b.dataset.modo === "ON"));
          await until(() => $('button[data-modo="ON"][aria-pressed="true"]', panelDe(o.key)), "manual activado");
          fila = panelDe(o.key);
          const temp = $$("input[type=number]", fila)[1]; temp.value = "28"; temp.dispatchEvent(new Event("input"));
          const modo = $("select", fila); modo.value = "heat"; modo.dispatchEvent(new Event("change"));
          await clic($$("button", fila).find((b) => b.dataset.modo === "ON"));
          await clic($$(".toast button").find((b) => b.textContent === "Deshacer"));
          await until(() => llamadas.length >= 3, "restauración del aire");
          const restore = llamadas[2].body;
          assert(restore.mode === "cool" && restore.temp === 24 && restore.minutes > 9 && restore.minutes <= 10, "restauración incorrecta: " + JSON.stringify(restore));
        });
      });
    });
    manualHistory.delete("potencia/aire");
  });

  await test("detalles reglas: las opciones empiezan con mayúscula y la descripción no repite el id", async () => {
    await conReglas([{...REGLA, id: "avisar_calor", name: "avisar_calor", do: [{kind: "switch", output: "potencia/deshumidificador", on: true, minutes: 0}]}], async () => {
      await abrir("reglas");
      const card = tarjeta("Avisar calor");
      assert(card, "el título tendría que ser 'Avisar calor': " + $$("#app h2").map((x) => x.textContent).join(" | "));
      const desc = campo(card, "Nombre");
      assert(desc && desc.value === "", "la descripción repite el id: " + (desc && desc.value));
      for (const sel of $$("select", card)) {
        const vals = [...sel.options].map((o) => o.value);
        if (vals.includes("switch") || vals.includes("every") || vals.includes("above") || vals.includes("true"))
          for (const o of sel.options) assert(/^[A-ZÁÉÍÓÚ]/.test(o.textContent), "opción sin mayúscula: " + o.textContent);
      }
      const hacer = $$("select", card).find((s) => [...s.options].some((o) => o.value === "switch"));
      assert([...hacer.options].some((o) => o.textContent === "Prender/apagar"), "falta 'Prender/apagar'");
      assert($$("select", card).some((s) => [...s.options].some((o) => o.textContent === "Cada N minutos")), "falta 'Cada N minutos'");
    });
  });

  await test("detalles reglas: 'Por min' queda alineado con Acción", async () => {
    await conReglas([{...REGLA, id: "alinear", do: [{kind: "switch", output: "potencia/deshumidificador", on: true, minutes: 0}]}], async () => {
      await abrir("reglas");
      const card = tarjeta("Alinear");
      const accion = campo(card, "Acción"), pormin = campo(card, "Por min");
      assert(accion && pormin, "faltan los campos");
      const a = accion.getBoundingClientRect(), p = pormin.getBoundingClientRect();
      assert(Math.abs(a.top - p.top) < 1 && Math.abs(a.bottom - p.bottom) < 1, "Acción " + a.top + ".." + a.bottom + " y Por min " + p.top + ".." + p.bottom);
      const la = accion.previousElementSibling.getBoundingClientRect(), lp = pormin.previousElementSibling.getBoundingClientRect();
      assert(Math.abs(la.top - lp.top) < 1, "las etiquetas no arrancan a la misma altura: " + la.top + " y " + lp.top);
      assert(pormin.placeholder === "0 = puntual", "falta el 0 = puntual");
    });
  });

  // ---- Validación en línea: los helpers y cada pantalla ----
  await test("validación: un error deshabilita el botón y una advertencia no; lo oculto o quitado no cuenta", async () => {
    const caja = document.createElement("div");
    document.body.append(caja);
    try {
      const v = validator();
      const a = document.createElement("input"), b = document.createElement("input"), oculto = document.createElement("input");
      a.type = b.type = oculto.type = "number";
      const guardar = document.createElement("button");
      const envoltorio = document.createElement("div"); envoltorio.hidden = true; envoltorio.append(oculto);
      caja.append(a, b, envoltorio, guardar);
      v.check(a, RULE.mayorQue(0, "mayor que 0"));
      v.check(b, RULE.avisar((n) => n > 10, "muy alto"));
      v.check(oculto, RULE.mayorQue(0, "no debería verse"));
      v.guard(guardar);
      await escribir(a, -1);
      assert(guardar.disabled && !a._nota.hidden && a._nota.textContent === "mayor que 0" && a.getAttribute("aria-invalid") === "true", "el error no bloqueó");
      assert(a._nota.parentElement === caja && a.nextElementSibling === a._nota, "la nota no quedó al lado del campo");
      await escribir(a, 2);
      assert(!guardar.disabled && a._nota.hidden, "no se destrabó");
      await escribir(b, 50);
      assert(!guardar.disabled && !b._nota.hidden && b._nota.classList.contains("warn"), "la advertencia bloqueó o no se mostró");
      await escribir(oculto, -5);
      assert(!guardar.disabled, "un campo oculto bloqueó el guardado");
      await escribir(a, -1);
      assert(guardar.disabled, "no volvió a bloquear");
      a.remove();
      v.refresh();
      assert(!guardar.disabled, "un campo quitado sigue bloqueando");
      await escribir(b, "");
      assert(v.refresh() === true && b._nota.hidden, "un campo vacío no debería quejarse si la regla no lo exige");
    } finally { caja.remove(); }
  });

  await test("validación estado: cantidad de riego negativa o cero es un error y no deja regar", () => conRiegoOrdenes(async () => {
    await until(() => $('[data-riego="ahora"]'), "la tarjeta ahora");
    await escribir(campo($('[data-riego="ahora"]'), "Zona"), 1);
    const cant = () => campo($('[data-riego="ahora"]'), "Cantidad"), regar = () => $("button.regar-ya", $('[data-riego="ahora"]'));
    await escribir(cant(), -5);
    assert(regar().disabled && !cant().nextElementSibling.hidden && /mayor que 0/.test(cant().nextElementSibling.textContent), "sin error: " + cant().nextElementSibling.textContent);
    await escribir(cant(), 0);
    assert(regar().disabled, "0 deja regar");
    await escribir(cant(), 5);
    assert(!regar().disabled && cant().nextElementSibling.hidden, "no se destrabó");
  }));

  await test("validación helper manual: minutos inválidos bloquean ON/OFF; sin vencimiento exige casilla", async () => {
    await conPanelesManualesParaTest(["potencia/deshumidificador"], async (panelDe) => {
      const fila = panelDe("potencia/deshumidificador");
      const mins = $("input[type=number]", fila), prender = boton(fila, "ON"), apagar = boton(fila, "OFF");
      await escribir(mins, -3);
      assert(prender.disabled && apagar.disabled && !mins.nextElementSibling.hidden, "los minutos negativos no bloquearon");
      await escribir(mins, 20000);
      assert(prender.disabled, "20000 minutos deja mandar la orden");
      await escribir(mins, "");
      assert(!prender.disabled && !apagar.disabled, "vacío (30 por defecto) tendría que valer");
      const check = $("input[type=checkbox]", fila);
      await escribir(mins, -3);
      check.checked = true; check.dispatchEvent(new Event("change", {bubbles: true})); await sleep(30);
      assert(!prender.disabled, "con 'sin vencimiento' los minutos no cuentan");
      check.checked = false; check.dispatchEvent(new Event("change", {bubbles: true}));
      await escribir(mins, "");
    });
  });

  await test("validación helper manual: la temperatura de un aire fuera de rango es un error", async () => {
    await conEstado(aireClimateManualParaTest, () => conPanelesManualesParaTest(["potencia/aire"], async (panelDe) => {
      const fila = panelDe("potencia/aire");
      const temp = $$("input[type=number]", fila)[1], frio = boton(fila, "ON");
      await escribir(temp, 90);
      assert(frio.disabled && !temp.nextElementSibling.hidden, "90\u00a0°C no bloqueó");
      await escribir(temp, 20);
      assert(!frio.disabled, "no se destrabó");
      await escribir(temp, 24);
    }));
  });

  await test("validación control: banda 0 y VPD imposible no dejan guardar", async () => {
    await abrir("controladores");
    const form = $$("#app > .card").find((c) => $$("label", c).some((l) => l.firstChild?.textContent === "Mira"));
    const banda = $$("label", form).find((l) => l.firstChild.textContent.startsWith("Banda total")).nextElementSibling;
    const guardar = guardarPantalla();
    const antes = banda.value;
    await escribir(banda, 0);
    assert(guardar.disabled && !banda.nextElementSibling.hidden && /La banda mínima para .+ es .+: por debajo el equipo prende y apaga/.test(banda.nextElementSibling.textContent), "banda 0 no bloqueó: " + banda.nextElementSibling.textContent);
    await escribir(banda, -2);
    assert(guardar.disabled, "banda negativa deja guardar");
    await escribir(banda, antes || 5);
    assert(!guardar.disabled, "no se destrabó");
    const variable = campo(form, "Mira");
    const cambio = variable.value;
    await elegir(variable, "vpd");
    const objetivo = $$("input[type=number]", form).find((i) => i.closest(".targets"));
    if (objetivo) {
      await escribir(objetivo, 9);
      assert(guardar.disabled && /VPD tiene que ser/.test(objetivo.nextElementSibling.textContent), "un objetivo VPD de 9 no bloqueó");
      for (const i of $$("input[type=number]", form).filter((x) => x.closest(".targets"))) await escribir(i, "");
    }
    await elegir(variable, "co2");
    // La banda heredada de HR/VPD no sirve para CO₂: el piso es 100 ppm.
    await escribir(banda, 100);
    await escribir(campo(form, "Pulso mínimo s"), -1);
    assert(guardar.disabled, "un pulso negativo deja guardar");
    await escribir(campo(form, "Pulso mínimo s"), 5);
    // El techo del pulso es el «CO2 pulso máximo» del equipo (30 s en el simulado), no un 30 fijo.
    await escribir(campo(form, "Pulso máximo s"), 31);
    assert(guardar.disabled && /corta cada apertura a los 30/.test(campo(form, "Pulso máximo s").nextElementSibling.textContent), "un pulso máximo de 31 s con el equipo en 30 deja guardar");
    const pulsoEquipo = campo(form, "Pulso máximo del equipo s"), topeEquipo = campo(form, "Tope por hora del equipo s");
    assert(pulsoEquipo && Number(pulsoEquipo.value) === 30 && topeEquipo && Number(topeEquipo.value) === 120, "faltan los topes del equipo en el avanzado del CO₂");
    await escribir(pulsoEquipo, 60);
    assert(!guardar.disabled, "con el equipo en 60 s, un pulso máximo de 31 s sigue bloqueando");
    await escribir(campo(form, "Pulso máximo s"), 601);
    assert(guardar.disabled, "un pulso máximo de 601 s deja guardar");
    await escribir(campo(form, "Pulso máximo s"), 31);
    // «Aplicar al equipo» escribe en el nodo, aparte de Guardar.
    $$("button", form).find((b) => b.textContent === "Aplicar al equipo").click();
    const leido = async () => ((await api("devices")).devices.find((d) => d.id === "potencia").settings || []).find((s) => s.name === "CO2 pulso máximo")?.value;
    let aplicado = null;
    for (let i = 0; i < 50 && aplicado !== 60; i++) { await new Promise((r) => setTimeout(r, 100)); aplicado = await leido(); }
    assert(aplicado === 60, "«Aplicar al equipo» no llevó el pulso de 60 s al nodo: " + aplicado);
    await escribir(campo(form, "Pulso máximo s"), "");
    await escribir(pulsoEquipo, 30);
    $$("button", form).find((b) => b.textContent === "Aplicar al equipo").click();
    for (let i = 0; i < 50 && aplicado !== 30; i++) { await new Promise((r) => setTimeout(r, 100)); aplicado = await leido(); }
    assert(aplicado === 30, "no volvió a 30 s: " + aplicado);
    await escribir(campo(form, "Pulso máximo s"), 3);
    assert(guardar.disabled, "un pulso máximo menor que el mínimo deja guardar");
    await escribir(campo(form, "Pulso máximo s"), "");
    assert(!guardar.disabled, "el pulso máximo vacío (pulso fijo) no deja guardar");
    await escribir(campo(form, "Pulso mínimo s"), -1);
    await elegir(variable, cambio);
    await escribir(banda, antes || 5);
    assert(!guardar.disabled, "un campo oculto (pulso) sigue bloqueando");
  });

  await test("validación reglas: minutos negativos o cero no dejan guardar y quitar una acción pide confirmación", async () => {
    const regla = {...REGLA, id: "validar", when: {kind: "every", minutes: 5}, if: [], do: [{kind: "switch", output: "potencia/deshumidificador", on: true, minutes: 5},
      {kind: "switch", output: "potencia/deshumidificador", on: false, minutes: 5}]};
    await conReglas([regla], async () => {
      await abrir("reglas");
      const card = tarjeta("Validar");
      const guardar = guardarPantalla();
      const cada = campo(card, "Minutos", 0), pormin = campo(card, "Por min");
      await escribir(cada, 0);
      assert(guardar.disabled && !cada.nextElementSibling.hidden, "cada 0 minutos no bloqueó");
      await escribir(cada, 5);
      await escribir(pormin, -1);
      assert(guardar.disabled && /negativos/.test(pormin.nextElementSibling.textContent), "por min negativo no bloqueó");
      await escribir(pormin, 0);
      assert(!guardar.disabled, "no se destrabó");
      const botonesQuitar = () => $$("button", card).filter((b) => /quitar acción/i.test(b.getAttribute("aria-label") || b.textContent)).length;
      const quitarAccion = $$("button", card).filter((b) => b.getAttribute("aria-label") === "Quitar acción")[1], antes = botonesQuitar();
      await clic(quitarAccion);
      assert(quitarAccion.getAttribute("aria-label") === "Confirmar: quitar acción" && botonesQuitar() === antes, "el primer toque quitó la acción");
      await clic(quitarAccion);
      assert(botonesQuitar() === antes - 1 && !guardar.disabled, "la confirmación no quitó la acción o dejó bloqueado el guardado");
    });
  });

  await test("reglas ventilador: OFF exige duracion y revalida al cambiar accion o equipo; ON puntual sigue permitido", async () => {
    const vent = "potencia/aire_mueve", otro = "potencia/ventilador";
    const regla = {...REGLA, id: "ventilacion", name: "Ventilacion", when: {kind: "every", minutes: 5}, if: [],
      do: [{kind: "switch", output: vent, on: false, minutes: 0}]};
    await conReglasSimuladas([regla], async () => {
      await conEstado((fx) => {
        fx.outputs.push({key: vent, on: true, observed: true, manual: false}, {key: otro, on: false, observed: false, manual: false});
      }, async () => {
        const card = tarjeta("Ventilacion"), minutos = campo(card, "Por min"), accion = campo(card, "Acción"), salida = campo(card, "Equipo");
        const guardar = () => $(".barra-guardar button");
        assert(guardar().disabled && /Para apagar un ventilador.*duración/.test(minutos.nextElementSibling.textContent), "OFF puntual no pide duracion");
        await escribir(minutos, ""); assert(guardar().disabled, "OFF vacio deja guardar");
        await escribir(minutos, 5); assert(!guardar().disabled, "OFF con duracion no destraba");
        await escribir(minutos, 0); assert(guardar().disabled, "OFF cero deja guardar");
        await elegir(accion, "true"); assert(!guardar().disabled, "ON puntual quedo bloqueado");
        await elegir(accion, "false"); assert(guardar().disabled, "cambiar a OFF no revalida");
        await elegir(salida, otro); assert(!guardar().disabled, "se confundio clave ventilador con rol ventilador");
        await elegir(salida, vent); assert(guardar().disabled, "cambiar al ventilador no revalida");
      }, "reglas", {devices: {devices: [{id: "potencia", links: [{key: vent, role: "ventilador", entity: "switch/Aire"}, {key: otro, role: "extractor", entity: "switch/Extractor"}]}]}});
    });
  });

  await test("reglas CO2: prender exige de 1 a 5 minutos (clave /co2 o rol co2_valvula); apagar y otros equipos no cambian", async () => {
    const valvula = "potencia/valvula_gas";
    const regla = (id, name, output, minutes) => ({...REGLA, id, name, when: {kind: "every", minutes: 5}, if: [], do: [{kind: "switch", output, on: true, minutes}]});
    await conReglasSimuladas([regla("co2_gas", "GasCO2", "potencia/co2", 3), regla("co2_valvula", "ValvulaCO2", valvula, 3), regla("co2_otro", "OtroEquipo", "potencia/deshumidificador", 0)], async () => {
      await conEstado((fx) => { fx.outputs.push({key: valvula, on: false, observed: false, manual: false}); }, async () => {
        const guardar = () => $(".barra-guardar button");
        const minutosDe = (nombre) => campo(tarjeta(nombre), "Por min");
        assert(!guardar().disabled, "reglas válidas bloquean Guardar");
        for (const nombre of ["GasCO2", "ValvulaCO2"]) {
          const m = minutosDe(nombre);
          await escribir(m, ""); assert(guardar().disabled && m.nextElementSibling.textContent.trim() !== "", nombre + " sin minutos deja guardar");
          await escribir(m, 0); assert(guardar().disabled, nombre + ": 0 min deja guardar");
          await escribir(m, 6); assert(guardar().disabled, nombre + ": 6 min deja guardar");
          await escribir(m, 5); assert(!guardar().disabled, nombre + ": 5 min bloquea");
          await escribir(m, 3); assert(!guardar().disabled, nombre + ": 3 min bloquea");
        }
        await escribir(minutosDe("OtroEquipo"), 0); assert(!guardar().disabled, "un equipo que no es CO₂ pide minutos al prender");
        await escribir(minutosDe("GasCO2"), 6);
        await elegir(campo(tarjeta("GasCO2"), "Acción"), "false"); assert(!guardar().disabled, "apagar CO₂ con 6 min bloquea");
        await elegir(campo(tarjeta("GasCO2"), "Acción"), "true"); assert(guardar().disabled, "volver a prender con 6 min no revalida");
      }, "reglas", {devices: {devices: [{id: "potencia", links: [{key: valvula, role: "co2_valvula", entity: "switch/Valvula"}]}]}});
    });
  });

  await test("validación reglas: al quitar una acción con error se destraba Guardar, y al cambiar de tipo se valida el campo nuevo", async () => {
    const regla = {...REGLA, id: "cambiar", when: {kind: "every", minutes: 5}, if: [], do: [{kind: "switch", output: "potencia/deshumidificador", on: true, minutes: 5}]};
    await conReglas([regla], async () => {
      await abrir("reglas");
      const card = tarjeta("Cambiar");
      const guardar = guardarPantalla();
      const cuando = $$("select", card).find((s) => [...s.options].some((o) => o.value === "every"));
      await escribir(campo(card, "Minutos", 0), 0);
      assert(guardar.disabled, "cada 0 no bloqueó");
      await elegir(cuando, "light");
      assert(!guardar.disabled, "el campo viejo (que ya no está) sigue bloqueando");
      await elegir(cuando, "every");
      await escribir(campo(card, "Minutos", 0), -4);
      assert(guardar.disabled, "el campo nuevo no se valida");
    });
  });

  await test("reglas: Quitar regla pide un segundo toque antes de quitarla", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const c = reglaCard();
      assert(c, "no está la regla de prueba");
      const quitar = $$("button", c).find((b) => b.textContent === "Quitar regla");
      assert(quitar, "no hay Quitar regla");
      await clic(quitar);
      assert(reglaCard() === c && quitar.textContent === "Confirmar: quitar regla", "el primer toque quitó la regla: " + quitar.textContent);
      await clic(quitar);
      assert(!reglaCard(), "el segundo toque no quitó la regla");
      pendiente = null;
    });
  });

  await test("reglas: Quitar condición pide un segundo toque antes de quitarla", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const c = reglaCard();
      assert(c, "no está la regla de prueba");
      const quitar = $$("button", c).filter((b) => b.getAttribute("aria-label") === "Quitar condición")[0];
      assert(quitar, "no hay Quitar condición");
      await clic(quitar);
      assert(reglaCard() === c && quitar.isConnected && quitar.getAttribute("aria-label") === "Confirmar: quitar condición", "el primer toque quitó la condición: " + quitar.textContent);
      await clic(quitar);
      assert(!quitar.isConnected, "el segundo toque no quitó la condición");
      pendiente = null;
    });
  });

  await test("reglas: Quitar acción pide un segundo toque antes de quitarla", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const c = reglaCard();
      assert(c, "no está la regla de prueba");
      const quitar = $$("button", c).filter((b) => b.getAttribute("aria-label") === "Quitar acción")[0];
      assert(quitar, "no hay Quitar acción");
      await clic(quitar);
      assert(reglaCard() === c && quitar.isConnected && quitar.getAttribute("aria-label") === "Confirmar: quitar acción", "el primer toque quitó la acción: " + quitar.textContent);
      await clic(quitar);
      assert(!quitar.isConnected, "el segundo toque no quitó la acción");
      pendiente = null;
    });
  });

  await test("reglas: tras quitar una regla y guardar, la regla nueva recibe un id libre y el guardado entra sin error", async () => {
    // Con regla1..regla3 guardadas, quitar regla1 y guardar deja regla2 y regla3: el alta no puede proponer regla3.
    const antes = await get("rules");
    const sin = (id) => ({id, name: "", enabled: true, when: {kind: "time", at: "08:00"}, if: [], do: [{kind: "notify", text: "prueba " + id}]});
    const base = await post("rules", {rules: [sin("regla1"), sin("regla2"), sin("regla3")]});
    assert(base.ok, "no se guardaron las reglas de prueba: " + base.error);
    try {
      await abrir("reglas");
      const tarjetaDe = (id) => $$("#app .card").find((x) => campo(x, "ID") && campo(x, "ID").value === id);
      const quitar = $$("button", tarjetaDe("regla1")).find((b) => b.textContent === "Quitar regla");
      assert(quitar, "no hay Quitar regla en regla1");
      await clic(quitar); await clic(quitar);
      await guardar(0);
      const quedaron = (await get("rules")).rules.map((r) => r.id);
      assert(quedaron.join() === "regla2,regla3", "tras quitar y guardar quedaron: " + quedaron.join());
      await agregarParaTest("Agregar regla");
      await sleep(100);
      const nueva = $(".added");
      assert(nueva, "no apareció la regla nueva");
      const id = campo(nueva, "ID").value;
      await escribir(campo(nueva, "mensaje"), "nueva");
      await guardar(0);
      const ids = (await get("rules")).rules.map((r) => r.id);
      assert(ids.length === 3 && new Set(ids).size === 3 && ids.includes(id) && id !== "regla2" && id !== "regla3",
        "la regla nueva (id " + id + ") no se guardó: quedaron " + ids.join());
    } finally { await post("rules", antes); }
  });

  await test("reglas: cada regla abre con su frase completa (Cuando, si, hacer)", async () => {
    await conReglas([REGLA], async () => {
      await abrir("reglas");
      const t = $(".frase-regla", tarjeta("Prueba")).textContent;
      assert(/^Cuando temperatura de Clima está por encima de 28\u00a0°C por 5\u00a0min, si humedad de Clima está por encima de 70\u00a0% y la fase es Vegetativo y Aire está prendido: /.test(t) && /prender «Deshumidificador»\.$/.test(t), "frase: " + t);
    });
  });

  await test("pulido: reglas ponen unidades en umbrales de Cuando y Si", async () => {
    await conReglas([{...REGLA, when: {kind: "sensor", key: "clima/temp", compare: "above", value: 25}, if: [{kind: "sensor", key: "clima/rh", compare: "below", value: 60}]}], async () => {
      await abrir("reglas"); const t = $(".frase-regla", reglaCard()).textContent;
      assert(t.includes("25\u00a0°C") && t.includes("60\u00a0%"), "umbrales: " + t);
    });
  });

  await test("reglas: un binario ofrece se abre / se cierra (o se prende / se apaga), guarda 0,5 y la frase lo dice", async () => {
    const {devices} = await get("devices");
    const conBinarios = devices.map((d) => d.id === "potencia"
      ? {...d, links: [...(d.links || []), {entity: "binary_sensor/Puerta clima", key: "potencia/puerta", role: "puerta"}, {entity: "binary_sensor/Falla clima", key: "potencia/falla", role: "falla"}]} : d);
    const antes = await get("rules");
    const r1 = {...REGLA, when: {kind: "sensor", key: "potencia/puerta", compare: "above", value: 0.5, sustain_min: 5}, if: []};
    const r2 = {...REGLA, id: "prueba2", when: {kind: "sensor", key: "potencia/falla", compare: "above", value: 0.5}, if: [{kind: "sensor", key: "potencia/puerta", compare: "below", value: 0.5}]};
    const lista = {...antes, rules: [...antes.rules, r1, r2]};
    // El guardado se captura y se responde con eco: el master no tiene binary_sensor en el simulador.
    const f0 = window.fetch, guardados = [];
    window.fetch = (u, o) => String(u).endsWith("/cp/api/rules") && o?.method === "POST"
      ? (guardados.push(JSON.parse(o.body)), Promise.resolve(new Response(o.body, {status: 200, headers: {"Content-Type": "application/json"}})))
      : f0(u, o);
    try {
      await conGets({devices: {devices: conBinarios}, rules: lista}, async () => {
        await abrir("reglas");
        const c1 = $('[data-regla="prueba"]'), c2 = $('[data-regla="prueba2"]');
        const selectorCon = (card, texto) => $$("select", card).find((s) => [...s.options].some((o) => o.textContent === texto));
        const textos = (s) => [...s.options].map((o) => o.textContent).join("|");
        const cuando1 = selectorCon(c1, "se abre");
        assert(cuando1, "no hay selector «se abre / se cierra» en Cuando de la puerta");
        assert(textos(cuando1) === "se abre|se cierra", "opciones de la puerta: " + textos(cuando1));
        assert(cuando1.value === "above", "la puerta no marcó se abre: " + cuando1.value);
        assert(campo(c1, "valor").closest("[hidden]"), "el valor numérico sigue visible para un binario");
        const f1 = $(".frase-regla", c1).textContent;
        assert(/^Cuando la puerta de Potencia se abre por 5 min/.test(f1), "frase de la puerta: " + f1);
        const cuando2 = selectorCon(c2, "se prende");
        assert(cuando2 && textos(cuando2) === "se prende|se apaga", "opciones del resto: " + (cuando2 && textos(cuando2)));
        const f2 = $(".frase-regla", c2).textContent;
        assert(/^Cuando falla de Potencia se prende/.test(f2) && f2.includes("si la puerta de Potencia está cerrada"), "frase del resto y del Si: " + f2);
        cuando1.value = "below"; cuando1.dispatchEvent(new Event("change"));
        await guardar();
      });
    } finally { window.fetch = f0; }
    const g = guardados.at(-1)?.rules.find((x) => x.id === "prueba");
    assert(g && g.when.key === "potencia/puerta" && g.when.compare === "below" && g.when.value === 0.5 && g.when.sustain_min === 5, "guardado: " + JSON.stringify(g && g.when));
  });

  await test("pulido: ayudas y casillas tienen área táctil de 48 px; Equipos agrupa Avanzado", async () => {
    await abrir("reglas");
    for (const b of $$("button.help").filter((e) => e.checkVisibility())) {
      const r = b.getBoundingClientRect(), pseudo = getComputedStyle(b, "::after");
      assert(Math.max(r.width, parseFloat(pseudo.width)) >= 48 && Math.max(r.height, parseFloat(pseudo.height)) >= 48, "ayuda sin 48 px");
    }
    await abrir("ajustes");
    for (const l of $$("label.chk").filter((e) => e.checkVisibility())) assert(l.getBoundingClientRect().height >= 48 && l.getBoundingClientRect().width >= 48, "casilla sin 48 px");
    await abrir("dispositivos");
    for (const card of $$("#app > .card").filter((c) => $(".resumen-equipo", c))) {
      const av = $("details.avanzado", card); assert(av && !av.open, "falta Avanzado plegado");
      const grupos = $$(":scope > details > summary", av).map((e) => e.textContent.trim());
      assert(grupos.join() === "Protecciones", "grupos: " + grupos);
      assert($("details.conexion-equipo", card) && !$("details.conexion-equipo", card).open, "Conexión debe quedar dentro del equipo, plegada");
    }
  });

  // ---- H4 reglas: línea «toca:» y ⚠ sólo entre dos reglas con plazo sobre la misma salida con órdenes distintas ----
  const reglaPlazoH4 = (id, on, minutes, enabled = true, output = "potencia/deshumidificador") => ({id, name: "", enabled, when: {kind: "time", at: "08:00"}, if: [], do: [{kind: "switch", output, on, minutes}]});
  const avisoRegla = (id) => $(`[data-regla="${id}"] .regla-aviso:not([hidden])`);

  await test("reglas: el resumen dice qué salidas toca sin repetirlas en otra fila", async () => {
    await conReglasSimuladas([REGLA], async () => {
      await abrir("reglas");
      const c = reglaCard(), frase = $(".frase-regla", c).textContent;
      assert(!$(".regla-toca", c) && /Aire/.test(frase) && /Deshumidificador/.test(frase), "el resumen repite o esconde sus salidas: " + frase);
    });
  });

  await test("reglas: dos reglas con plazo sobre la misma salida con órdenes distintas avisan ⚠ las dos", async () => {
    await conReglasSimuladas([reglaPlazoH4("h4prende", true, 10), reglaPlazoH4("h4apaga", false, 5)], async () => {
      await abrir("reglas");
      assert(avisoRegla("h4prende") && avisoRegla("h4apaga"), "falta el ⚠ en las dos reglas con plazo sobre Deshumidificador");
      assert(avisoRegla("h4prende").querySelector(":scope > svg.icon") && /^Otra regla/.test(avisoRegla("h4prende").textContent), "el aviso no lleva el triángulo: " + avisoRegla("h4prende").innerHTML);
    });
  });

  await test("reglas: plazo con puntual, misma orden o regla desactivada no avisan", async () => {
    await conReglasSimuladas([reglaPlazoH4("h4a", true, 10), reglaPlazoH4("h4b", false, 0), reglaPlazoH4("h4c", true, 5), reglaPlazoH4("h4d", false, 10, false)], async () => {
      await abrir("reglas");
      for (const id of ["h4a", "h4b", "h4c", "h4d"]) assert(!avisoRegla(id), "avisa " + id + " sin dos reglas con plazo y órdenes distintas");
    });
  });

  await test("reglas: una regla con plazo sobre una salida de Ambiente no avisa", async () => {
    const hr = {id: "hr", name: "hr", variable: "rh", enabled: true, band: 5, source: {op: "single", points: ["clima1/clima"]}, targets: [], outputs: [{role: "deshumidificador", direction: "raises"}], pulse_s: 5, wait_s: 120};
    await conGets({controllers: {controllers: [hr]}}, () => conReglasSimuladas([reglaPlazoH4("h4amb", false, 10)], async () => {
      await abrir("reglas");
      assert(!avisoRegla("h4amb"), "avisa una regla por compartir salida con Ambiente: eso es prioridad, no aviso");
    }));
  });

  // ---- H6 reglas: «toca:» nombra cada salida como Ambiente (por su rol), no por su clave ----
  await test("reglas: la frase usa el nombre que Ambiente da a la salida (por su rol)", async () => {
    const {devices} = await get("devices");
    const conRol = devices.map((d) => ({...d, links: (d.links || []).map((l) => l.key === "potencia/deshumidificador" ? {...l, role: "extractor"} : l)}));
    await conGets({devices: {devices: conRol}}, () => conReglasSimuladas([reglaPlazoH4("h6nombre", true, 0)], async () => {
      await abrir("reglas");
      const frase = $(".frase-regla", $('[data-regla="h6nombre"]')).textContent;
      assert(frase.includes("Extractor") && !frase.includes("Deshumidificador"), "la frase no usa el rol vigente: " + frase);
    }));
  });
  await test("reglas ui: las tarjetas van en un panel .lista en su orden y el alta queda fuera, debajo", async () => {
    await conReglas([REGLA, {...REGLA, id: "prueba2", name: "Segunda"}], async () => {
      await abrir("reglas");
      const panel = $("#app > .lista");
      assert(panel, "las reglas no van en un panel .lista directo de #app");
      const ids = $$("#app > .lista > .card[data-regla]").map((c) => c.dataset.regla);
      assert(ids.includes("prueba") && ids.includes("prueba2"), "falta una regla en .lista: " + ids.join(","));
      assert(ids.indexOf("prueba") < ids.indexOf("prueba2"), "cambió el orden de las reglas: " + ids.join(","));
      const alta = $("#app .alta-editor");
      assert(alta && alta.parentElement.id === "app", "el alta quedó dentro del panel");
      assert(panel.compareDocumentPosition(alta) & Node.DOCUMENT_POSITION_FOLLOWING, "el alta no quedó debajo del panel");
    });
  });
  await test("reglas ui: el aviso de Telegram cuenta bytes (N/512), se marca pasado el límite y no guarda", async () => {
    await conReglas([{...REGLA, do: [{kind: "notify", text: "ñ".repeat(200)}]}], async () => {
      await abrir("reglas");
      const card = reglaCard(), cuenta = $(".aviso-cuenta", card);
      assert(cuenta && cuenta.textContent === "400/512" && !cuenta.classList.contains("warn"), "el contador no dice 400/512 sin warn: " + (cuenta ? cuenta.textContent : "no está"));
      const texto = campo(card, "mensaje"), guardar = $("#app > .barra-guardar button");
      // 257 letras ñ son 257 caracteres y 514 bytes: el límite es en bytes
      await escribir(texto, "ñ".repeat(257));
      assert(cuenta.textContent === "514/512" && cuenta.classList.contains("warn"), "514 bytes no marcan el contador en warn: " + cuenta.textContent);
      assert($$("*", card).some((e) => !e.hidden && e.textContent === "El aviso supera 512 bytes"), "falta el error «El aviso supera 512 bytes»");
      assert(guardar.disabled, "con 514 bytes el formulario se puede guardar");
      await escribir(texto, "ñ".repeat(256));
      assert(cuenta.textContent === "512/512" && !cuenta.classList.contains("warn"), "512 bytes no dan 512/512 sin warn: " + cuenta.textContent);
      assert(!guardar.disabled, "con 512 bytes el formulario no se puede guardar");
    });
  });
  await test("reglas ui: ↑ y ↓ reordenan las acciones de Hacer (no las condiciones) y el guardado sale en el orden nuevo", async () => {
    await conReglas([{...REGLA, id: "orden1", if: [{kind: "phase", phase: "vege"}], do: [{kind: "notify", text: "primera"}, {kind: "notify", text: "segunda"}]}], async () => {
      await abrir("reglas");
      const card = $$("#app .card[data-regla]").find((x) => x.dataset.regla === "orden1");
      assert(card, "no está la tarjeta de la regla orden1");
      const flechas = (nombre) => $$("button", card).filter((b) => b.getAttribute("aria-label") === nombre);
      const subir = flechas("Subir acción"), bajar = flechas("Bajar acción");
      assert(subir.length === 2 && bajar.length === 2, "hay " + subir.length + " Subir acción y " + bajar.length + " Bajar acción; se esperan 2 de cada una (sólo acciones, no condiciones)");
      assert(subir[0].disabled && !bajar[0].disabled && !subir[1].disabled && bajar[1].disabled, "↑ o ↓ deshabilitados mal en la primera o la última");
      await clic(bajar[0]);
      assert(subir[1].disabled && bajar[0].disabled && !subir[0].disabled && !bajar[1].disabled, "tras bajar la primera, el estado de las flechas no acompaña a cada acción");
      await guardar();
      const guardada = (await get("rules")).rules.find((r) => r.id === "orden1");
      const textos = guardada ? guardada.do.map((a) => a.text).join() : "no está la regla";
      assert(textos === "segunda,primera", "el guardado no tiene el orden nuevo: " + textos);
    });
  });

  await test("alta: Agregar regla cuenta como cambio y Cancelar no pisa otra edición", async () => {
    await conReglasSimuladas([{id: "alta13", name: "Base", enabled: true, when: {kind: "time", at: "08:00"}, if: [], do: [{kind: "notify", text: "hola"}]}], async () => {
      await abrir("reglas", true);
      const summary = altaParaTest("Agregar regla"), alta = summary.parentElement;
      assert(!alta.open && !$(":scope > .card", alta) && $(".barra-guardar").hidden, "el borrador nació antes de abrir");
      const desc = campo($('[data-regla="alta13"]'), "Nombre");
      await escribir(desc, "Base editada");
      assert(!$(".barra-guardar").hidden, "editar la otra regla no mostró la barra");
      await agregarParaTest("Agregar regla");
      assert($(":scope > .card", alta) && !$(".barra-guardar").hidden, "Agregar no creó un borrador o no contó como cambio");
      await clic($("[data-cancelar-borrador]", alta));
      assert(!$(":scope > .card", alta), "Cancelar dejó el borrador");
      assert(campo($('[data-regla="alta13"]'), "Nombre").value === "Base editada", "Cancelar pisó la otra edición");
      assert(!$(".barra-guardar").hidden, "Cancelar movió la foto: el otro cambio dejó de contar");
      await escribir(campo($('[data-regla="alta13"]'), "Nombre"), "Base");
      assert($(".barra-guardar").hidden, "al deshacer la otra edición la barra siguió visible");
      pendiente = null;
    });
  });

  const reglaMin = (id, extra) => ({id, name: id, enabled: true, when: {kind: "time", at: "08:00"}, if: [], do: [{kind: "notify", text: "ok"}], ...extra});

  await test("reglas: una rota dice Pendiente en el resumen y el editor, no se habilita y sí se deshabilita", async () => {
    const state = JSON.parse(JSON.stringify(await get("state")));
    const salida = (key, extra) => {
      let o = state.outputs.find((x) => x.key === key);
      if (!o) { o = {key, on: false, observed: false, owner: "", cause: "", manual: false}; state.outputs.push(o); }
      Object.assign(o, extra);
    };
    salida("potencia/deshumidificador", {dimmable: false, climate: false});
    salida("potencia/aire", {dimmable: false, climate: true});
    salida("luz/lampara", {dimmable: true, climate: false});
    const temp = state.sensors.find((s) => s.key === "clima/temp");
    if (temp) temp.value = null; else state.sensors.push({key: "clima/temp", value: null});
    for (const s of [{key: "clima/rh", value: 60}, {key: "clima1/rssi", value: -70}, {key: "potencia/deshumidificador_duty", value: 10}, {key: "nodo/wifi_senal", value: -60}])
      if (!state.sensors.some((x) => x.key === s.key)) state.sensors.push(s);
    const rules = [
      reglaMin("connulo", {when: {kind: "sensor", key: "clima/temp", compare: "above", value: 28, sustain_min: 0}}),
      reglaMin("faltasensor", {name: "Falta sensor", enabled: false, when: {kind: "sensor", key: "fantasma/temp", compare: "above", value: 1, sustain_min: 0}}),
      reglaMin("faltasalida", {do: [{kind: "switch", output: "nada/salida", on: true, minutes: 0}]}),
      reglaMin("faltaambiente", {do: [{kind: "target", controller: "no-esta", phase: "", day: 20, night: 20}]}),
      reglaMin("faseausente", {if: [{kind: "phase", phase: "fantasma"}], do: [{kind: "target", controller: "hr", phase: "fantasma", day: 20, night: 20}]}),
      reglaMin("dimmala", {enabled: false, do: [{kind: "dim", output: "potencia/deshumidificador", percent: 40, ramp_min: 0}]}),
      reglaMin("irmala", {do: [{kind: "ir", output: "potencia/deshumidificador", mode: "cool", temp: 24}]}),
      reglaMin("dimok", {do: [{kind: "dim", output: "luz/lampara", percent: 40, ramp_min: 0}]}),
      reglaMin("irok", {do: [{kind: "ir", output: "potencia/aire", mode: "cool", temp: 24}]}),
      reglaMin("activarota", {name: "Activa rota", do: [{kind: "rule", rule: "faltasensor", on: true}]}),
      reglaMin("mutuaa", {do: [{kind: "rule", rule: "mutuab", on: true}]}),
      reglaMin("mutuab", {do: [{kind: "rule", rule: "mutuaa", on: true}]})];
    await conGets({state, rules: {rules}}, async () => {
      await abrir("reglas");
      const card = (id) => $('[data-regla="' + id + '"]');
      const lineas = (id) => $$(".regla-no-funciona", card(id));
      const estado = (id) => lineas(id).map((p) => p.hidden ? "" : p.textContent).join("|");
      const activa = (id) => $("label.chk input", card(id));
      assert(lineas("connulo").length === 1 && lineas("connulo").every((p) => p.hidden), "una lectura nula se tomó como sensor ausente: " + estado("connulo"));
      assert(lineas("faltasensor").length === 1 && /^Pendiente: /.test(lineas("faltasensor")[0].textContent), "pendiente visible en el resumen: " + estado("faltasensor"));
      assert(!/fantasma\/temp/.test(card("faltasensor").innerText) && /Temperatura/.test(estado("faltasensor")), "el sensor ausente: " + estado("faltasensor"));
      assert(/Salida|salida/.test(estado("faltasalida")) && !/nada\/salida/.test(estado("faltasalida")), "la salida ausente: " + estado("faltasalida"));
      const selAmb = $$("select", card("faltaambiente")).find((s) => [...s.options].some((o) => o.value === "no-esta"));
      const txtAmb = selAmb && [...selAmb.options].find((o) => o.value === "no-esta").textContent;
      assert(/el ambiente/.test(estado("faltaambiente")) && !/no-esta/.test(estado("faltaambiente")) && selAmb.value === "no-esta" && txtAmb === "el ambiente (no existe)", "el ambiente ausente: " + estado("faltaambiente") + " / " + txtAmb);
      assert(/regular intensidad en /.test(estado("dimmala")) && !/potencia\/deshumidificador/.test(estado("dimmala")), "DIM incompatible: " + estado("dimmala"));
      assert(/controlar aire acondicionado en /.test(estado("irmala")), "IR incompatible: " + estado("irmala"));
      assert(lineas("dimok").every((p) => p.hidden) && lineas("irok").every((p) => p.hidden), "un DIM o un IR compatible se marcaron: " + estado("dimok") + " / " + estado("irok"));
      const fasesFaltantes = $$("select", card("faseausente")).filter((s) => [...s.options].some((o) => o.value === "fantasma"));
      assert(fasesFaltantes.length === 2 && fasesFaltantes.every((s) => [...s.options].some((o) => o.value === "fantasma" && /no existe/.test(o.textContent))), "no conserva o identifica las fases ausentes");
      assert(/fantasma/i.test(estado("faseausente")), "no advierte la fase ausente: " + estado("faseausente"));
      const caja = activa("dimmala");
      assert(caja.disabled && !caja.checked, "una rota deshabilitada se puede tildar");
      await clic(caja);
      assert(!caja.checked && caja.disabled, "el clic habilitó la regla rota");
      const prendida = activa("irmala");
      assert(!prendida.checked && prendida.disabled, "una rota guardada como activa figura Activa junto a Pendiente");
      assert(!/No funciona/.test(card("irmala").innerText), "dice No funciona: " + estado("irmala"));
      assert(!guardarPantalla().disabled, "la pantalla bloqueó Guardar de una regla que ya estaba rota");
      assert(/reparar Falta sensor/.test(estado("activarota")), "activar una rota no lo dice: " + estado("activarota"));
      assert($$("select", card("activarota")).some((s) => s.value === "faltasensor"), "reasignó la regla que activa");
      assert(lineas("mutuaa").every((p) => p.hidden) && lineas("mutuab").every((p) => p.hidden), "dos reglas que se activan entre sí se marcaron");
      const sensor = campo(card("connulo"), "sensor");
      const grupo = (k) => [...sensor.options].find((o) => o.value === k)?.parentElement.label;
      assert(["clima1/rssi", "potencia/deshumidificador_duty", "nodo/wifi_senal"].every((k) => grupo(k) === "Avanzado"), "grupos: " + ["clima1/rssi", "potencia/deshumidificador_duty", "nodo/wifi_senal"].map((k) => k + "=" + grupo(k)).join(", "));
      const textoRssi = [...sensor.options].find((o) => o.value === "clima1/rssi")?.textContent || "";
      assert(textoRssi.includes("Señal WiFi (dBm)") && !textoRssi.includes("Rssi"), "el rssi no dice Señal WiFi: " + textoRssi);
      assert(sensor.lastElementChild?.label === "Avanzado", "Avanzado no quedó al final");
      const buscar = $(".buscar-sensor", sensor.parentElement);
      assert(buscar && sensor.tagName === "SELECT" && buscar.previousElementSibling === sensor, "la búsqueda no quedó junto al selector");
      await elegir(sensor, "clima/rh");
      await escribir(buscar, "humedad");
      const opt = (k) => [...sensor.options].find((o) => o.value === k);
      assert(opt("clima/temp").hidden && !opt("clima/rh").hidden, "buscar humedad no escondió la temperatura o escondió la humedad");
      assert(opciones(sensor).includes("potencia/deshumidificador_duty"), "la búsqueda sacó el duty de la lista");
      const tipo = $$("select", card("dimmala")).find((s) => [...s.options].some((o) => o.value === "dim"));
      const texto = (v) => [...tipo.options].find((o) => o.value === v).textContent;
      assert(texto("dim") === "Regular intensidad (%)" && texto("ir") === "Controlar aire acondicionado", "rótulos: " + texto("dim") + " / " + texto("ir"));
      assert(![...tipo.options].some((o) => o.textContent === "dim" || o.textContent === "IR aire"), "queda un id en el tipo de acción: " + [...tipo.options].map((o) => o.textContent).join(" | "));
      pendiente = null;
    });
  });

  await test("editar una regla bloquea el interruptor vecino y el valor muestra su unidad", async () => {
    const state = await get("state");
    state.sensors.push({key: "sala/temp", value: 20});
    const rules = [
      reglaMin("ux-primera", {when: {kind: "sensor", key: "sala/temp", compare: "above", value: 22, sustain_ramp: true}}),
      reglaMin("ux-segunda"),
    ];
    await conGets({state, rules: {rules}}, async () => {
      await abrir("reglas", true);
      const primera = $('[data-regla="ux-primera"]'), segunda = $('[data-regla="ux-segunda"]');
      const editor = $("details.editor", primera), switchVecino = $(".regla-interruptor input", segunda);
      assert(!switchVecino.disabled, "el interruptor vecino empieza deshabilitado");
      editor.open = true;
      await until(() => switchVecino.disabled, "se deshabilita al abrir el editor de otra regla");
      assert(campo(editor, "Valor (°C)") && /rampa de luces más 1/.test($("summary", editor).textContent), "falta unidad o está mal redactado el sostenido");
      editor.open = false;
      await until(() => !switchVecino.disabled, "se rehabilita al cerrar el editor");
    });
  });
