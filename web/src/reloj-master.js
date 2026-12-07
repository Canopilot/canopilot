// La hora civil y el restante vienen del mismo reloj del master. HH:MM omite los segundos: epoch los conserva.
const relojMaster = (t) => t.valid ? /(?:^| )(\d\d):(\d\d)(?::(\d\d))?$/.exec(t.local || "") : null;

// Presentación civil del master: nunca usa el huso ni el reloj de pared del navegador.
function horaDelMaster(t, avanceMs = 0, conSegundos = true) {
  const m = t && relojMaster(t);
  if (!m) return null;
  const ss = m[3] !== undefined ? Number(m[3]) : Number.isFinite(t.epoch) ? ((t.epoch % 60) + 60) % 60 : 0;
  const segundos = (Number(m[1]) * 3600 + Number(m[2]) * 60 + ss + Math.max(0, Math.floor(avanceMs / 1000))) % 86400;
  return p2(Math.floor(segundos / 3600)) + ":" + p2(Math.floor(segundos / 60) % 60) + (conSegundos ? ":" + p2(segundos % 60) : "");
}

// Se avanza desde la última hora recibida, con tiempo monotónico del cliente: su zona horaria y reloj civil no intervienen.
function pintarReloj() {
  $("#hora").hidden = pantallaActual !== "estado";
  if (!anclaHora) return;
  const t = anclaHora.time || {}, m = relojMaster(t);
  const segundos = m && (m[3] !== undefined ? Number(m[3]) : Number.isFinite(t.epoch) ? ((t.epoch % 60) + 60) % 60 : null);
  if (!m || segundos === null) { $("#hora").textContent = L("Sin hora", "Clock not set"); $("#hora").title = T.sinHora; $(".cycle-now")?.remove(); return; }
  const fecha = /^(\d{4})-(\d\d)-(\d\d) /.exec(t.local);
  const base = fecha ? Date.UTC(Number(fecha[1]), Number(fecha[2]) - 1, Number(fecha[3])) : 0;
  const avance = Math.max(0, Math.floor((performance.now() - anclaHora.recibido) / 1000));
  const d = new Date(base + (Number(m[1]) * 3600 + Number(m[2]) * 60 + segundos + avance) * 1000);
  const hora = p2(d.getUTCHours()) + ":" + p2(d.getUTCMinutes());
  // Hora estimada (el master no tiene SNTP) o sin conexión: el reloj sigue, pero va con ≈ y otro color.
  const estimada = !!t.est || sinConexion;
  $("#hora").textContent = (estimada ? "≈ " : "") + hora;
  $("#hora").classList.toggle("estimada", estimada);
  $("#hora").title = sinConexion ? L("Sin conexión: hora estimada desde el último dato del master", "No connection: time estimated from the master's last data") : t.est ? L("Hora estimada del master", "Master's estimated time") : L("Hora del master", "Master time");
  const ahora = $(".cycle-now"), label = $(".cycle-now-label");
  if (ahora && label) {
    ahora.style.left = ((d.getUTCHours() * 60 + d.getUTCMinutes()) / 14.4).toFixed(2) + "%";
    label.textContent = hora;
    label.style.transform = d.getUTCHours() < 2 ? "none" : d.getUTCHours() >= 22 ? "translateX(-100%)" : "";
  }
  // Una sola hora: con la barra de la fase la da su marca. La de arriba queda para la hora estimada o sin barra.
  if (ahora && label && !estimada) $("#hora").hidden = true;
}

function pintarEdades() {
  document.querySelectorAll(".edad-lectura").forEach((e) => {
    if (e.closest("details.equipo")?._enEdicion?.()) return;
    const s = Number(e.dataset.edad) + Math.max(0, Math.floor((performance.now() - Number(e.dataset.recibido)) / 1000));
    e.textContent = textoEdadLectura(s);
  });
}
