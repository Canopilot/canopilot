let cargaLimites = null, limitesFallaron = false, proximoIntentoLimites = 0;
async function cargarLimites() {
  if (cargaLimites) return cargaLimites;
  cargaLimites = api("limits").catch(() => null).then((j) => {
    if (j?.atajo_minutos) LIM = j;
    limitesFallaron = !j?.atajo_minutos;
  }).finally(() => { cargaLimites = null; });
  return cargaLimites;
}
function reintentarLimites() {
  if (!limitesFallaron || cargaLimites || Date.now() < proximoIntentoLimites) return;
  proximoIntentoLimites = Date.now() + 6000;
  cargarLimites();
}
async function iniciarWeb() {
  // La contraseña de fábrica ya está activa: no hay pantalla de alta. Si el master no contesta, lo dice go().
  $("#entrada").hidden = true;
  $("#interfaz").hidden = false;
  // Sin hora propia, el master puede tomar la del navegador.
  api("time", {epoch: Math.floor(Date.now() / 1000)}).catch(() => {});
  cargarAcceso();
  await cargarLimites();
  await sincronizarPreferencias().catch(() => false);
  document.addEventListener("visibilitychange", () => {
    if (document.visibilityState !== "visible") return;
    sincronizarPreferencias().then((ok) => {
      if (ok && ["estado", "graficos"].includes(pantallaActual) && !pendiente?.()) go();
    }).catch(() => {});
  });
  go();
}

// Puente: el módulo ES (cierre.html) lo llama después de cargar. Los servicios entran por parámetro o van
// explícitos; generation y el ciclo quedan en el script clásico, como en la 0.9.
// graficosApp y VARIABLES_UNIFICADO los usan el script clásico (comun-app.js, equipos.js) y el puente.
let graficosApp = null, VARIABLES_UNIFICADO = [];
function iniciarCanopilot(crearReloj, crearPantallaCamara, crearGraficos) {
  const reloj = crearReloj({leerAncla: () => anclaHora, ahoraMs: () => performance.now(), parsear: relojMaster});
  // fetch y los timers se buscan al llamar, no al armar: los tests (y la página) los cambian después de cargar.
  const servicios = {L, h, hace, segs, api, fusionarPorId, field, quitarBoton, sumFlecha, reloj, document, performance, URL, AbortController,
    fetch: (...a) => fetchConSesion(...a), setTimeout: (...a) => setTimeout(...a), clearTimeout: (...a) => clearTimeout(...a),
    plazoMs: () => API_MS, render: (...hijos) => renderApp(generation, ...hijos),
    // Gráficos: dependencias por nombre, como las usa la factory (comun-base y comun-app).
    $, BANDA_DE_FABRICA, IDIOMA, T, VARS, ayuda, causa, conUnidad, enlacesDeSalidas, escribirPreferencias, fmt, go, inicial,
    insigniaFranja, leerPreferencias, lugarDe, nombreClave, nombreFase, nombreMedicion, nombrePunto, nombreSalidaVisible,
    get nombresPuntosVisibles() { return nombresPuntosVisibles; }, nombresSalidas, nombresSensores, location, objetivoDeFase, p2, prendidoApagado, renderApp, salidaDisponible, esSalidaDeIluminacion, text, toast,
    STATE_MS, hashAncla, textoHistorial, puntosComparables, puntoGeneral, icono,
    get timer() { return timer; }, set timer(v) { timer = v; },
    topeSenales, topeVistas, variableDe};
  const ciclo = (gen) => ({activo: () => gen === generation, renovar: () => pintarCamara(++generation)});
  pintarCamara = async (gen) => {
    const estadoCamara = await api("state");
    if (gen !== generation) return;
    if (estadoCamara.cameras === false) {
      renderApp(gen, h("section", {class: "card"}, h("h2", {}, T.camara),
        h("p", {}, L("Disponible en el master de PC.", "Available on the PC master."))));
      return;
    }
    return crearPantallaCamara(servicios, ciclo(gen));
  };
  graficosApp = crearGraficos(servicios);
  VARIABLES_UNIFICADO = graficosApp.VARIABLES_UNIFICADO;
  pintarGraficos = (gen) => graficosApp.pintar(gen);
  window.addEventListener("resize", graficosApp.redibujar);
  iniciarWeb();
}
