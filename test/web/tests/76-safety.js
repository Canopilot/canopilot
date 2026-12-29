await test("safety: separa apagado temporal y corte de mantenimiento", async () => {
  const posts = [];
  const f0 = window.fetch;
  window.fetch = (url, opts) => {
    if (opts?.method === "POST" && String(url).includes("/cp/api/light/maintenance")) {
      posts.push(JSON.parse(opts.body));
      return Promise.resolve(new Response("{}", {status: 200, headers: {"Content-Type": "application/json"}}));
    }
    return f0(url, opts);
  };
  luzVigente = {power: {key: "pot/lamparas", maintenance: false}};
  const node = manualControls({key: "pot/lamparas", on: true}, async () => {}, []);
  document.body.append(node);
  try {
    await clic($$("button", node).find((b) => b.textContent === "Apagar por 30 min"));
    await until(() => posts.length === 1, "no pidió apagado temporal");
    assert(JSON.stringify(posts[0]) === JSON.stringify({on: true, minutes: 30}), "body temporal: " + JSON.stringify(posts[0]));

    // El corte pide confirmación en su panel, sin window.confirm.
    const cortar = () => $$("button", node).find((b) => b.textContent === "Cortar alimentación (mantenimiento)");
    await clic(cortar());
    await until(() => visible($("[data-corte-panel]", node)), "el corte no abrió su panel");
    await clic($$("button", $("[data-corte-panel]", node)).find((b) => b.textContent === "Cancelar"));
    assert(posts.length === 1 && $("[data-corte-panel]", node).hidden, "cancelar el corte mandó una orden: " + JSON.stringify(posts));

    await clic(cortar());
    await until(() => visible($("[data-corte-panel]", node)), "el corte no reabrió su panel");
    await clic($$("button", $("[data-corte-panel]", node)).find((b) => b.textContent === "Confirmar corte"));
    await until(() => posts.length === 2, "no pidió corte de mantenimiento");
    assert(JSON.stringify(posts[1]) === JSON.stringify({on: true}), "body de mantenimiento: " + JSON.stringify(posts[1]));
  } finally {
    node.remove();
    window.fetch = f0; luzVigente = null;
  }
});

await test("safety: tras recuperar el estado pinta plazo, espera de reloj o reanudación manual", async () => {
  const nodes = [];
  const pintar = (power) => {
    luzVigente = {power: {key: "pot/lamparas", ...power}};
    const n = manualControls({key: "pot/dimmer", on: false, dimmable: true}, async () => {}, []);
    document.body.append(n); nodes.push(n);
    return n;
  };
  try {
    let n = pintar({maintenance: true, resume_in_s: 1800});
    assert(/Vuelve al horario en/.test(n.textContent), "no muestra el plazo restante: " + n.textContent);

    n = pintar({maintenance: true, resume_at_s: 1790000000});
    assert(/cuando el master recupere la hora y venza el plazo/.test(n.textContent), "no explica la espera del reloj: " + n.textContent);

    n = pintar({maintenance: true});
    assert(n.textContent.includes("Alimentación cortada (mantenimiento) · Tocar Reanudar"), "no explica cómo reanudar: " + n.textContent);
    assert($$("button", n).length === 1 && $$("button", n)[0].textContent === "Reanudar",
      "el mantenimiento indefinido ofrece acciones ambiguas: " + n.textContent);
  } finally {
    nodes.forEach((n) => n.remove());
    luzVigente = null;
  }
});
