// El historial de Avisos se abre a mano. Un refresco no puede cerrarlo: el toggle del nodo que se va no cuenta.
await test("avisos: el historial abierto sigue abierto en el segundo refresco", async () => {
  const t = 1760000000;
  const historial = [
    {key: "abierto-b", active: true, text: "TXT abierto b", epoch: t + 60, occurrence: 1},
    {key: "abierto-a", active: true, text: "TXT abierto a", epoch: t, occurrence: 1}
  ];
  await avisosMock({historial}, async () => {
    try {
      historialAvisosAbierto = false;
      gruposAvisosAbiertos.clear();
      await abrir("estado", true);
      const viejo = await until(() => $(".avisos-historial"), "el historial");
      viejo.open = true;
      await sleep(50);
      assert(historialAvisosAbierto === true, "abrir no dejó el flag en true");
      const medio = await until(() => { const n = $(".avisos-historial"); return n && n !== viejo && n; }, "el primer refresco", 8000);
      await sleep(80);
      assert(historialAvisosAbierto === true, "el primer refresco apagó el flag");
      assert(medio.open, "el primer refresco cerró el historial");
      const nuevo = await until(() => { const n = $(".avisos-historial"); return n && n !== medio && n; }, "el segundo refresco", 8000);
      assert(nuevo.open && historialAvisosAbierto === true, "el segundo refresco cerró el historial");
    } finally {
      historialAvisosAbierto = false;
      gruposAvisosAbiertos.clear();
    }
  });
});
