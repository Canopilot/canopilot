// Dos archivos seguidos: el nombre y el contenido tienen que ser los del último, aunque el primero termine después.
await test("ajustes: el respaldo queda atado al ultimo archivo", async () => {
    const paquete = (id) => JSON.stringify({format: "canopilot-config", config: {room: {id}, devices: {devices: []}, controllers: {controllers: []}, phases: {phases: [], active: ""}, rules: {rules: []}}});
    const lento = new File([paquete("sala-lenta")], "lento.json", {type: "application/json"});
    const rapido = new File([paquete("sala-rapida")], "rapido.json", {type: "application/json"});
    let soltar = null;
    const leerLento = lento.text.bind(lento);
    Object.defineProperty(lento, "text", {configurable: true, value: () => new Promise((resolver) => { soltar = () => leerLento().then(resolver); })});
    const poner = (entrada, archivoElegido) => {
      const bolsa = new DataTransfer();
      bolsa.items.add(archivoElegido);
      entrada.files = bolsa.files;
      entrada.dispatchEvent(new Event("change", {bubbles: true}));
    };
    await abrir("ajustes");
    const entrada = $("input[aria-label='Archivo de respaldo']");
    assert(entrada, "falta el archivo de respaldo");
    poner(entrada, lento);
    poner(entrada, rapido);
    const resumen = await until(() => $(".resumen-respaldo"), "el resumen");
    await until(() => resumen.textContent.includes("sala-rapida"), "no llego el archivo rapido: " + resumen.textContent);
    assert(typeof soltar === "function", "el archivo lento no quedo en vuelo");
    soltar();
    await sleep(60);
    const fila = $(".restaurar-respaldo .row");
    assert(fila && $("span", fila).textContent === "rapido.json", "el nombre quedo en: " + (fila && $("span", fila).textContent));
    assert(resumen.textContent.includes("sala-rapida") && !resumen.textContent.includes("sala-lenta"), "el contenido no es el del ultimo: " + resumen.textContent);
});
