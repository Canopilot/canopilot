  // El pedido de riego sólo se da por arrancado con la corrida que pidió el usuario (manual, de su zona).
  await test("riego pedido: un turno del programa de otra zona no cierra «Arrancando»", async () => {
    const previo = [pedidoRiego, corridasAlPedir, pedidoRiegoDesde, arranqueRiego];
    try {
      arranqueRiego = null; pedidoRiegoDesde = 0;
      pedidoRiego = "start"; corridasAlPedir = [{id: 1, zone: 1, origin: "manual"}]; zonaPedida = 1;
      const ir = (today) => ({running: false, today});
      reconciliarPedidoRiego(ir([{id: 1, zone: 1, origin: "manual"}, {id: 7, zone: 2, origin: "programa"}]));
      assert(pedidoRiego === "start", "un turno del programa se tomó como la corrida pedida");
      reconciliarPedidoRiego(ir([{id: 1, zone: 1, origin: "manual"}, {id: 7, zone: 2, origin: "programa"}, {id: 9, zone: 3, origin: "manual"}]));
      assert(pedidoRiego === "start", "una manual de otra zona se tomó como la corrida pedida");
      reconciliarPedidoRiego(ir([{id: 1, zone: 1, origin: "manual"}, {id: 7, zone: 2, origin: "programa"}, {id: 9, zone: 3, origin: "manual"}, {id: 12, zone: 1, origin: "manual"}]));
      assert(pedidoRiego === null, "la corrida pedida no cerró «Arrancando»");
    } finally {
      [pedidoRiego, corridasAlPedir, pedidoRiegoDesde, arranqueRiego] = previo;
      zonaPedida = null;
    }
  });
