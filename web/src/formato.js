const redondo = (v, dec) => { const k = 10 ** dec; return Math.round(v * k) / k; };

// Todo número que se lee lleva coma decimal. Los inputs siguen con punto: es lo que exige type=number (y cada navegador lo muestra a su gusto).
const fmt = (v, dec) => String(redondo(v, dec)).replace(".", L(",", "."));

const conUnidad = (v, variable) => VARS[variable] ? fmt(v, VARS[variable].dec) + "\u00a0" + VARS[variable].unidad : fmt(v, 1);

// La causa de una salida trae claves internas del master (controlador:hr (in_band), regla:x, luz:horario, manual). El master las deja así para el
// CSV y el log; acá se leen por el nombre que la web les da: "Ambiente de humedad · en objetivo", "Regla «x»", "Horario de luz", "Manual".
// Lo que no se conoce (un controlador que ya no está, una causa nueva) sale tal cual. `controladores` es state.controllers.
const bajo = (n) => /^[A-ZÁÉÍÓÚ]{2}/.test(n) ? n : n.charAt(0).toLowerCase() + n.slice(1);

const segs = (s) => s >= 3600 ? fmt(s / 3600, 1) + "\u00a0h" : s >= 60 ? Math.round(s / 60) + "\u00a0min" : s + "\u00a0s";

const inicial = (s) => s ? s[0].toUpperCase() + s.slice(1) : s;

// ---- Física del aire: la misma cuenta que components/cp_core/vpd.cpp ----
const svp = (t) => 0.61094 * Math.exp(17.625 * t / (t + 243.04));

const pausaTexto = (d) => d.watch_paused !== true ? "" : d.watch_pause_until === -1 ? L("avisos pausados hasta reactivar", "alerts paused until re-enabled") : d.watch_pause_until > 0 ? L("avisos pausados hasta ", "alerts paused until ") + horaDeEpoch(d.watch_pause_until) : L("avisos pausados", "alerts paused");
