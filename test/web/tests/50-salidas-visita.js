  await test("Estado: la salida recién guardada que se manda a Más salidas baja en la misma visita", async () => {
    const outputs = [salidaDiseno("diseno/aire", {on: true, observed: null})];
    await conSalidasDiseno(outputs, [], async (fx) => {
      const prefsKey = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(String(fx.room || "cuarto"));
      const antes = localStorage.getItem(prefsKey);
      const enMas = (key) => !!$$("#app details.salida").find((d) => d.dataset.key === key)?.closest("details.salidas-normales");
      try {
        localStorage.removeItem(prefsKey);
        await abrir("ajustes", true);
        salidasRecien = ["diseno/aire"];
        await abrir("estado");
        await until(() => $$("#app details.salida").find((d) => d.dataset.key === "diseno/aire"), "la recién guardada en Estado");
        assert(!enMas("diseno/aire"), "la recién guardada no quedó a la vista en la primera visita");
        await clic($("[data-mover-salida='mas']", salida("diseno/aire")));
        await until(() => enMas("diseno/aire"), "la recién guardada no bajó a Más salidas");
      } finally {
        salidasRecien = null;
        if (antes === null) localStorage.removeItem(prefsKey); else localStorage.setItem(prefsKey, antes);
      }
    });
  });

  await test("Estado: mover otra salida a Más no saca de la vista a la recién guardada, y sobrevive a una segunda visita", async () => {
    const outputs = [salidaDiseno("diseno/aire", {on: true, observed: null}), salidaDiseno("diseno/bomba", {on: true, observed: null})];
    await conSalidasDiseno(outputs, [], async (fx) => {
      const prefsKey = "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(String(fx.room || "cuarto"));
      const antes = localStorage.getItem(prefsKey);
      const enMas = (key) => !!$$("#app details.salida").find((d) => d.dataset.key === key)?.closest("details.salidas-normales");
      try {
        localStorage.removeItem(prefsKey);
        await abrir("ajustes", true);
        salidasRecien = ["diseno/aire"];
        await abrir("estado");
        await until(() => $$("#app details.salida").find((d) => d.dataset.key === "diseno/bomba"), "la otra salida en Estado");
        await clic($("[data-mover-salida='mas']", salida("diseno/bomba")));
        await until(() => enMas("diseno/bomba"), "la otra salida no bajó a Más salidas");
        assert(!enMas("diseno/aire"), "mover otra salida bajó también a la recién guardada en la misma visita");
        await abrir("ajustes", true);
        await abrir("estado");
        await until(() => $$("#app details.salida").find((d) => d.dataset.key === "diseno/aire"), "la recién guardada en la segunda visita");
        assert(!enMas("diseno/aire"), "la salida con discrepancia quedó plegada en la segunda visita: la lista persistida la excluyó");
        assert(enMas("diseno/bomba"), "la salida que se mandó a Más salidas volvió a la vista en la segunda visita");
      } finally {
        salidasRecien = null;
        if (antes === null) localStorage.removeItem(prefsKey); else localStorage.setItem(prefsKey, antes);
      }
    });
  });
