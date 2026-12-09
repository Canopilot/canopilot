/* eslint no-unused-vars: "off" -- Fragmento del modulo concatenado: sus funciones se usan en los siguientes archivos de ORDEN.txt. */
// AAAA-MM-DD de la hora del celular: toISOString() es UTC y a las 21:30 de Argentina ya dice mañana.
const fechaLocal = (d = new Date()) => d.getFullYear() + "-" + String(d.getMonth() + 1).padStart(2, "0") + "-" + String(d.getDate()).padStart(2, "0");

// Segundos de diferencia entre la hora del master (state.time.local) y UTC: los ejes van en la hora de la sala, no en la del navegador.
const desfaseLocal = (t) => {
  const m = /^(\d+)-(\d+)-(\d+) (\d+):(\d+)/.exec(t.local || "");
  return m ? Math.round((Date.UTC(m[1], m[2] - 1, m[3], m[4], m[5]) / 1000 - t.epoch) / 900) * 900 : 0;
};
const etiquetaHusoGrafico = (time, p2) => { const off = desfaseLocal(time); return etiquetaOffsetGrafico(off, p2); };
const etiquetaOffsetGrafico = (off, p2) => "UTC" + (off < 0 ? "−" : "+") + p2(Math.floor(Math.abs(off) / 3600)) + ":" + p2(Math.floor(Math.abs(off) / 60) % 60);
const fechaInputMasterGrafico = (epoch, off, p2) => {
  const d = new Date((epoch + off) * 1000);
  return d.getUTCFullYear().toString().padStart(4, "0") + "-" +
    p2(d.getUTCMonth() + 1) + "-" + p2(d.getUTCDate()) + "T" +
    p2(d.getUTCHours()) + ":" + p2(d.getUTCMinutes());
};
const epochInputMaster = (value, off) => {
  const match = /^(\d{4})-(\d{2})-(\d{2})T(\d{2}):(\d{2})$/.exec(value || "");
  if (!match) return null;
  const [year, month, day, hour, minute] = match.slice(1).map(Number);
  const date = new Date(0);
  date.setUTCFullYear(year, month - 1, day);
  date.setUTCHours(hour, minute, 0, 0);
  const exact = date.getUTCFullYear() === year && date.getUTCMonth() === month - 1 &&
    date.getUTCDate() === day && date.getUTCHours() === hour &&
    date.getUTCMinutes() === minute;
  return exact ? date.getTime() / 1000 - off : null;
};
const horaDeGrafico = (t, off, p2) => { const d = new Date((t + off) * 1000); return p2(d.getUTCHours()) + ":" + p2(d.getUTCMinutes()); };
// En un rango de una hora o menos un minuto pesa: la hora lleva los segundos.
const horaRangoGrafico = (t, off, d, p2) => horaDeGrafico(t, off, p2) + (d.to - d.from <= 3600 ? ":" + p2(new Date((t + off) * 1000).getUTCSeconds()) : "");
const diaDeGrafico = (t, off, p2) => { const d = new Date((t + off) * 1000); return p2(d.getUTCDate()) + "/" + p2(d.getUTCMonth() + 1); };
const momentoDeGrafico = (t, off, p2) => diaDeGrafico(t, off, p2) + " " + horaDeGrafico(t, off, p2);
// Marcas "lindas" del eje: 1, 2 o 5 por potencia de 10, unas n (4 a 6 con el n de siempre).
function marcasEje(lo, hi, n = 5) {
  const paso0 = (hi - lo) / n, pot = 10 ** Math.floor(Math.log10(paso0));
  const paso = [1, 2, 5, 10].map((m) => m * pot).find((p) => p >= paso0 - 1e-12);
  const out = [];
  for (let k = Math.ceil(lo / paso - 1e-9); k * paso <= hi + paso * 1e-9; k++) out.push(k * paso);
  return out;
}
// Horas redondas de la sala dentro del rango: cada hora (6 h), cada 4 h (24 h) o a la medianoche (7 d).
function marcasTiempo(d, off) {
  const paso = d.hours <= 6 ? 3600 : d.hours <= 24 ? 4 * 3600 : 86400, out = [];
  for (let t = Math.ceil((d.from + off) / paso) * paso - off; t <= d.to; t += paso) out.push(t);
  return out;
}
const minutoDeReloj = (s) => { const m = /^(\d{2}):(\d{2})$/.exec(s || ""); return m && Number(m[1]) < 24 && Number(m[2]) < 60 ? Number(m[1]) * 60 + Number(m[2]) : null; };
const moduloPositivo = (n, m) => ((n % m) + m) % m;
function horasYMinutos(s) {
  const m = Math.round(s / 60), dias = Math.floor(m / 1440), h = Math.floor((m % 1440) / 60), min = m % 60;
  if (dias) return dias + " d" + (h ? " " + h + "\u00a0h" : "");
  if (h) return h + "\u00a0h" + (min ? " " + min + "\u00a0min" : "");
  return min + "\u00a0min";
}
