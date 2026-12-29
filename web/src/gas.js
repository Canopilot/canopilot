// Gas de CO₂: cuánto abrió la válvula, los litros (con el caudal del regulador que se carga en Ajustes › Avisos) y lo
// gastado desde que se puso el tubo. Sólo cuenta: no manda nada a ningún equipo.
function tarjetaGas() {
  const valor = h("span", {}), cuerpo = h("div", {});
  const card = filaPlegable(L("Gas de CO₂", "CO₂ gas"), valor, {"data-gas": "", hidden: true}, cuerpo);
  const litros = (n) => fmt(n, n < 10 ? 1 : 0) + "\u00a0L";
  const kilos = (n) => fmt(n, n < 1 ? 2 : 1) + "\u00a0kg";
  const pintar = (u) => {
    const peso = num(""), contenido = num("");
    peso.dataset.campo = "tube_weight_kg"; contenido.dataset.campo = "tube_content_kg";
    const v = validator();
    v.check(peso, RULE.entre(0.1, 500, " kg")); v.check(contenido, RULE.entre(0.1, 500, " kg"));
    const nuevo = orderButton("tubo", L("Puse tubo nuevo", "I fitted a new tube"), () => {
      const body = {};
      if (peso.value.trim() !== "") body.weight_kg = Number(peso.value);
      if (contenido.value.trim() !== "") body.content_kg = Number(contenido.value);
      order("tubo", "co2/tube", body, null, () => go(), T.guardado);
    }, "");
    v.guard(nuevo);
    const t = u.tube;
    const filas = [];
    valor.textContent = L("Hoy ", "Today ") + (u.today.liters === null ? segs(Math.round(u.today.valve_s)) : litros(u.today.liters));
    filas.push(h("p", {"data-gas-hoy": ""}, L("Hoy: ", "Today: ") + segs(Math.round(u.today.valve_s)) + L(" de válvula", " of valve") +
      (u.today.liters === null ? "" : " · " + litros(u.today.liters))));
    if (u.flow_l_min === null) filas.push(h("p", {class: "mute"}, L("Cargá el caudal del regulador en Ajustes › Avisos para ver litros.", "Set the regulator flow in Settings › Alerts to see liters.")));
    if (t) {
      const desde = new Date(t.since * 1000).toLocaleDateString(IDIOMA === "en" ? "en-GB" : "es-AR", {day: "numeric", month: "short"});
      const partes = [L("Tubo desde ", "Tube since ") + desde, segs(Math.round(t.valve_s)) + L(" de válvula", " of valve")];
      if (t.liters !== null) partes.push(litros(t.liters));
      if (t.kg !== null) partes.push(kilos(t.kg) + L(" usados", " used"));
      filas.push(h("p", {"data-gas-tubo": ""}, partes.join(" · ")));
      if (t.days_left !== null) filas.push(h("p", {"data-gas-quedan": ""}, L("Quedan unos ", "About ") + Math.max(0, Math.round(t.days_left)) + L(" días", " days left")));
    } else filas.push(h("p", {class: "mute"}, L("Sin tubo anotado.", "No tube logged.")));
    cuerpo.replaceChildren(...filas,
      h("div", {class: "grid2"}, field(L("Peso del tubo (kg, opcional)", "Tube weight (kg, optional)"), peso), field(L("Contenido (kg, opcional)", "Content (kg, optional)"), contenido)),
      h("div", {class: "action"}, nuevo));
    card.hidden = false;
  };
  api("co2/usage").then((u) => { if (u && u.gas === true) pintar(u); }).catch(() => {});
  return card;
}
