// Curvas de 24 h de las tarjetas de Estado: el historial del master, pedido al entrar y cada cinco minutos.
const CURVAS_CADA_MS = 300000, CURVA_BALDES = 96;
// El alto mínimo que representa la curva: sin esto, una décima de ruido ocuparía la tarjeta entera.
const CURVA_RANGO_MIN = {temp: 2, rh: 6, vpd: 0.2, co2: 100};
let curvasEstado = null, pidiendoCurvas = "";
// Tramos sin luz entre desde y hasta (epoch del master). luz: {prende, largo, ahora} en minutos del día y epoch de ese «ahora».
function nochesEntre(desde, hasta, luz) {
  if (!luz) return [];
  const DIA = 86400, prende = luz.epoch + (luz.prende - luz.ahora) * 60, oscuridad = DIA - luz.largo * 60, noches = [];
  if (oscuridad <= 0) return [];
  for (let fin = prende - Math.ceil((prende - desde) / DIA) * DIA; fin - oscuridad < hasta; fin += DIA) {
    const a = Math.max(desde, fin - oscuridad), b = Math.min(hasta, fin);
    if (b > a) noches.push([a, b]);
  }
  return noches;
}
// El horario de la fase, para sombrear la noche. null: sin horario o sin hora confiable no hay noche que marcar.
function horarioDeLuz(s, fase) {
  const reloj = relojMaster(s.time), prende = /^(\d\d):(\d\d)/.exec(fase?.lights_on || "");
  if (s.light.mode !== "schedule" || !reloj || !prende || !(fase.light_minutes > 0) || !Number.isFinite(s.time.epoch)) return null;
  return {epoch: s.time.epoch, ahora: Number(reloj[1]) * 60 + Number(reloj[2]), prende: Number(prende[1]) * 60 + Number(prende[2]), largo: fase.light_minutes};
}
function dibujoCurva(puntos, variable, desde, hasta, luz) {
  const suma = new Map();
  for (const [t, v] of puntos) {
    const i = Math.floor((t - desde) / (hasta - desde) * CURVA_BALDES);
    if (!Number.isFinite(v) || i < 0 || i >= CURVA_BALDES) continue;
    const b = suma.get(i) || [0, 0];
    suma.set(i, [b[0] + v, b[1] + 1]);
  }
  const medias = [...suma].sort(([a], [b]) => a - b).map(([i, [v, n]]) => [i + 0.5, v / n]);
  if (medias.length < 2) return "";
  const valores = medias.map(([, v]) => v), centro = (Math.max(...valores) + Math.min(...valores)) / 2;
  const rango = Math.max(Math.max(...valores) - Math.min(...valores), CURVA_RANGO_MIN[variable] || 0) || 1;
  const x = (t) => ((t - desde) / (hasta - desde) * CURVA_BALDES).toFixed(1);
  // Un hueco de más de media hora corta la línea.
  const linea = medias.map(([i, v], n) => (n && i - medias[n - 1][0] <= 2 ? "L" : "M") + i + " " + (20 - (v - centro) / rango * 34).toFixed(1)).join("");
  return `<svg viewBox="0 0 ${CURVA_BALDES} 40" preserveAspectRatio="none" aria-hidden="true">`
    + nochesEntre(desde, hasta, luz).map(([a, b]) => `<rect class="curva-noche" x="${x(a)}" y="0" width="${(x(b) - x(a)).toFixed(1)}" height="40"/>`).join("")
    + `<path d="${linea}"/></svg>`;
}
function pintarCurvasEstado() {
  for (const el of document.querySelectorAll("#app [data-curva]")) {
    const dibujo = curvasEstado?.dibujos.get(el.dataset.curva);
    if (dibujo !== undefined && el._dibujo !== dibujo) { el.innerHTML = dibujo; el._dibujo = dibujo; }
  }
}
// Sin historial la tarjeta queda sin curva y se vuelve a intentar a los cinco minutos.
async function pedirCurvasEstado(claves, luz) {
  const firma = claves.join();
  if (!firma || pidiendoCurvas === firma || (curvasEstado?.firma === firma && Date.now() - curvasEstado.hora < CURVAS_CADA_MS)) return;
  pidiendoCurvas = firma;
  try {
    const d = await api("history?hours=24&keys=" + claves.map(encodeURIComponent).join(","));
    curvasEstado = {firma, hora: Date.now(), dibujos: new Map(claves.map((k) => [k, dibujoCurva(d.series?.[k] || [], variableDe(k), d.from, d.to, luz)]))};
  } catch {
    curvasEstado = {firma, hora: Date.now(), dibujos: curvasEstado?.firma === firma ? curvasEstado.dibujos : new Map()};
  } finally { pidiendoCurvas = ""; }
  pintarCurvasEstado();
}
