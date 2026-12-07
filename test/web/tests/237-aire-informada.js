// Aire: junto a la consigna, lo que informó el nodo IR con su edad. Confirma lo que mandó el nodo, no el aire.
  await test("la consigna dice lo que informó el nodo IR, con su edad, o que no informó", async () => {
    const aire = (reported) => (s) => {
      s.aire = {...(s.aire || {}), enabled: true, mode: "phase", idle: "", output: "aire/aire", device: "aire", setpoint: 24, target: 25, temp: 26,
        emergency: false, alarm: false, door_open: false, equipment: {device: "aire", assistant: true, configured: true}};
      s.outputs = [...(s.outputs || []).filter((o) => o.key !== "aire/aire"), {key: "aire/aire", climate: true, on: true, observed: true,
        owner: "base", cause: "", manual: false, command: {on: true, mode: "cool", temp: 24}, effective_command: {on: true, mode: "cool", temp: 24}, reported}];
    };
    const texto = () => ($("[data-aire-informada]:not([hidden])")?.textContent || "").replace(/ /g, " ");
    await conEstado(aire({on: true, on_age_s: 3, mode: "cool", mode_age_s: 3, temp: 24, temp_age_s: 3}), async () => {
      await until(() => /^Nodo IR informa 24([.,]0)? °C · \S/.test(texto()), "lo que informó el nodo IR");
    }, "aire");
    await conEstado(aire({on: null, on_age_s: null, mode: null, mode_age_s: null, temp: null, temp_age_s: null}), async () => {
      await until(() => texto() === "Nodo IR: sin consigna informada", "el nodo IR mudo");
    }, "aire");
  });
