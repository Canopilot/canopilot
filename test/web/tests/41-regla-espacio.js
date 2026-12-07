// El id «Deshu pre noche » lleva un espacio al final. El hash tiene que conservarlo y la pantalla tiene que buscar ese id.
await test("regla: un id con espacio final se encuentra", async () => {
    const id = "Deshu pre noche ";
    const hash = "#control/reglas/" + encodeURIComponent(id);
    assert(hashControl("reglas", id) === hash, "el hash se comio el espacio: " + hashControl("reglas", id));
    const quien = quienDe({owner: "regla", on: true, cause: "regla:" + id}, {controllers: []});
    assert(quien.texto === "Regla «" + id + "»", "el texto corto el id: " + quien.texto);
    assert(quien.href === hash, "el enlace corto el id: " + quien.href);
    assert(causa("regla:" + id) === "regla «" + id + "»", "la causa corto el id: " + causa("regla:" + id));
    const tarjeta = h("div", {"data-regla": id});
    $("#app").append(tarjeta);
    try {
      resaltarItem(generation, id);
      assert(tarjeta.classList.contains("resaltado"), "no resalto el id con espacio");
      assert(tarjeta.getAttribute("data-regla") === id, "el atributo perdio el espacio");
      location.hash = hash;
      await until(() => idActual === id, "idActual quedo en " + JSON.stringify(idActual));
    } finally {
      tarjeta.remove();
      if (location.hash !== "#estado") location.hash = "#estado";
    }
});
