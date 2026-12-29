// Cámaras: la última foto guardada primero; después frames uno por vez (el siguiente cuando llega el anterior
// y pasó live_interval_s). Sin conexión: se conserva la foto y se reintenta cada 10 s. Pestaña oculta o pantalla
// dejada: se corta. Galería: los 3 días más recientes con fotos, o el día elegido; config por cámara.
// El reloj y el ciclo (`activo`, `renovar`) llegan de afuera. Conducta de la 0.9: una acción vieja no pinta.
export async function crearPantallaCamara(servicios, ciclo) {
  const { L, h, hace, segs, api, field, fusionarPorId, quitarBoton, sumFlecha, render, reloj, toast,
    plazoMs, document, fetch, performance, URL, setTimeout, clearTimeout, AbortController } = servicios;
  const REINTENTO_MS = 10000;
  let mutacionEnVuelo = false;
  const accionActual = () => ciclo.accion ? ciclo.accion() : ciclo;
  const accionVigente = (accion) => accion.vigente ? accion.vigente() : accion.activo();
  const CAMPOS = [
    ["name", L("Nombre", "Name"), {type: "text"}],
    ["host", "Host", {type: "text"}],
    ["port", L("Puerto", "Port"), {type: "number", min: 1, max: 65535}],
    ["photos_per_day", L("Fotos por día (0-48)", "Photos per day (0-48)"), {type: "number", min: 0, max: 48}],
    ["live_interval_s", L("Intervalo en vivo (s, 1-60)", "Live interval (s, 1-60)"), {type: "number", min: 1, max: 60}],
  ];
  const fotoDe = (id, date, file) => `/cp/api/cameras/${id}/photos/${date}/${file}`;
  const horaDeFoto = (file) => `${file.slice(0, 2)}:${file.slice(2, 4)}:${file.slice(4, 6)}`;
  const edadFoto = (c) => {
    const ahora = reloj.ahora();
    if (ahora === null || !c.last_photo) return null;
    const [y, mes, dia] = c.last_photo.date.split("-").map(Number), f = c.last_photo.file;
    return Math.max(0, Math.floor((ahora - Date.UTC(y, mes - 1, dia, Number(f.slice(0, 2)), Number(f.slice(2, 4)), Number(f.slice(4, 6)))) / 1000));
  };
  // segs llega a horas (72 h): desde un día, "hace 3 días".
  const haceTexto = (s) => {
    const dias = Math.floor(s / 86400);
    return hace(dias >= 1 ? (dias === 1 ? L("1 día", "1 day") : dias + L(" días", " days")) : segs(s));
  };
  const programa = (n) => n === 0 ? L("sin fotos programadas", "no photos scheduled") : n === 1 ? L("1 foto por día", "1 photo per day") : `${n} ${L("fotos por día", "photos per day")}`;
  const fechaTexto = (c) => {
    if (!c.last_photo) return L("Sin fotos guardadas", "No saved photos") + " · " + programa(c.photos_per_day);
    const s = edadFoto(c);
    return `${c.last_photo.date} ${horaDeFoto(c.last_photo.file)}` + (s === null ? "" : " · " + haceTexto(s)) + " · " + programa(c.photos_per_day);
  };
  const sinUltimaFoto = (c) => { const r = {...c}; delete r.last_photo; return r; };

  // Sin foto: recuadro del alto de una foto 4:3 con el texto mute (la imagen rota no se muestra).
  const visorFoto = (c, src) => src
    ? h("img", {class: "camara-foto", alt: L(`Última foto de ${c.name}`, `Last photo from ${c.name}`), src})
    : h("p", {class: "camara-sinfoto mute"}, L("Todavía no hay foto", "No photo yet"));
  // Pone la foto; si el visor estaba sin foto, reemplaza el recuadro por la imagen.
  const fijarFoto = (card, c, src) => {
    const img = card.querySelector("img.camara-foto");
    if (img) img.src = src; else card.querySelector(".camara-visor").replaceChildren(visorFoto(c, src));
  };
  function vivo(card, c) {
    const estado = (txt, tono) => { const e = card.querySelector(".camara-estado"); if (e) { e.textContent = txt; e.className = "chip camara-estado" + (tono ? " " + tono : ""); } };
    const avisoOffline = () => card.querySelector("img.camara-foto") ? L("Se muestra la última foto; reintento en 10 s.", "Showing the last photo; retrying in 10 s.") : L("Reintento en 10 s.", "Retrying in 10 s.");
    let pendiente = null, enCurso = false, ultima = null, listenerActivo = false;
    const quitarVisibilidad = () => {
      if (listenerActivo) { document.removeEventListener("visibilitychange", alCambiarVisibilidad); listenerActivo = false; }
    };
    const pinta = (sel, txt) => { const e = card.querySelector(sel); if (e) e.textContent = txt; };
    const programar = (ms) => { if (ciclo.activo() && !document.hidden) pendiente = setTimeout(pedir, ms); };
    const pedir = async () => {
      pendiente = null;
      if (!ciclo.activo()) { quitarVisibilidad(); if (ultima) URL.revokeObjectURL(ultima); ultima = null; return; }
      if (document.hidden || enCurso) return;
      enCurso = true;
      const t0 = performance.now(), ctl = new AbortController(), corte = setTimeout(() => ctl.abort(), plazoMs());
      let espera = REINTENTO_MS;
      try {
        const r = await fetch(`/cp/api/cameras/${c.id}/frame`, {cache: "no-store", signal: ctl.signal});
        if (r.ok) {
          const nueva = URL.createObjectURL(await r.blob());
          if (!ciclo.activo()) { URL.revokeObjectURL(nueva); if (ultima) URL.revokeObjectURL(ultima); ultima = null; }
          else {
            fijarFoto(card, c, nueva);
            if (ultima) URL.revokeObjectURL(ultima);
            ultima = nueva;
            estado(L("En vivo", "Live"), "bueno"); pinta(".camara-aviso", "");
            espera = Math.max(0, c.live_interval_s * 1000 - (performance.now() - t0));
          }
        } else if (ciclo.activo() && r.status === 503) {
          estado(L("Sin conexión", "Offline"), "bad"); pinta(".camara-aviso", avisoOffline());
        } else if (ciclo.activo()) {
          estado(L("Error de la cámara", "Camera error"), "bad"); pinta(".camara-aviso", L(`Error ${r.status} al pedir el frame; reintento en 10 s.`, `Error ${r.status} requesting the frame; retrying in 10 s.`));
        }
      } catch {
        if (ciclo.activo()) { estado(L("Sin conexión", "Offline"), "bad"); pinta(".camara-aviso", L("Sin respuesta; reintento en 10 s.", "No response; retrying in 10 s.")); }
      } finally {
        clearTimeout(corte);
        enCurso = false;
        if (!ciclo.activo()) { quitarVisibilidad(); if (ultima) URL.revokeObjectURL(ultima); ultima = null; }
      }
      if (ciclo.activo()) pinta(".camara-fecha", fechaTexto(c));
      programar(espera);
    };
    const alCambiarVisibilidad = () => {
      if (!ciclo.activo()) { quitarVisibilidad(); return; }
      if (document.hidden) { clearTimeout(pendiente); pendiente = null; return; }
      if (pendiente === null && !enCurso) pedir();
    };
    document.addEventListener("visibilitychange", alCambiarVisibilidad);
    listenerActivo = true;
    if (!document.hidden) pedir();
  }

  const solicitudesGaleria = new WeakMap();
  async function pintarGaleria(card, c, fecha = "") {
    const solicitud = (solicitudesGaleria.get(card) || 0) + 1;
    solicitudesGaleria.set(card, solicitud);
    const vigente = () => ciclo.activo() && solicitudesGaleria.get(card) === solicitud;
    const cajon = card.querySelector(".camara-galeria");
    try {
      const g = await api(`cameras/${c.id}/photos` + (fecha ? `?date=${fecha}` : ""));
      if (!vigente()) return;
      // Sin día elegido: los 3 más recientes con fotos, cada uno en su grupo. Con día elegido: sólo ese.
      const dias = [...g.dates].sort().reverse(), mostrar = fecha ? [g.date] : dias.slice(0, 3);
      const archivos = await Promise.all(mostrar.map((d) => (d === g.date ? g.files : api(`cameras/${c.id}/photos?date=${d}`).then((x) => x.files))));
      if (!vigente()) return;
      const hoy = reloj.fecha(), ayer = hoy && new Date(Date.parse(hoy + "T00:00:00Z") - 86400000).toISOString().slice(0, 10);
      const rotulo = (d) => (d === hoy ? L("Hoy", "Today") : d === ayer ? L("Ayer", "Yesterday") : `${d.slice(8, 10)}/${d.slice(5, 7)}`);
      cajon.replaceChildren(
        field(L("Día", "Day"), h("select", {class: "camara-dia", onchange: (e) => pintarGaleria(card, c, e.currentTarget.value)},
          h("option", {value: ""}, L("Últimos 3 días", "Last 3 days")), dias.map((d) => h("option", {value: d}, d)))),
        ...mostrar.map((d, i) => h("section", {class: "camara-grupo"},
          h("h3", {}, `${rotulo(d)} · ${archivos[i].length} ${archivos[i].length === 1 ? L("foto", "photo") : L("fotos", "photos")}`),
          h("div", {class: "camara-fotos"}, archivos[i].map((f) => h("a", {class: "camara-miniatura", href: fotoDe(c.id, d, f), target: "_blank", rel: "noopener", "data-camara-foto": f},
            h("img", {src: fotoDe(c.id, d, f), alt: f, loading: "lazy"})))))));
      cajon.querySelector(".camara-dia").value = fecha;
    } catch (e) {
      if (vigente()) cajon.replaceChildren(h("p", {class: "camara-error"}, L("No se pudo cargar la galería: ", "The gallery could not be loaded: ") + e.message));
    }
  }

  async function sacarFoto(boton, c) {
    const card = boton.closest("[data-camara-id]");
    const resultado = card.querySelector(".camara-captura");
    resultado.textContent = "";
    boton.disabled = true;
    try {
      const r = await api(`cameras/${c.id}/photo`, {});
      if (!ciclo.activo()) return;
      if (r.date && r.file) {
        c.last_photo = {date: r.date, file: r.file};
        fijarFoto(card, c, fotoDe(c.id, r.date, r.file));
        card.querySelector(".camara-fecha").textContent = fechaTexto(c);
      }
      resultado.textContent = L("Foto guardada.", "Photo saved.");
      pintarGaleria(card, c);
    } catch (e) {
      if (ciclo.activo()) resultado.textContent = L("No se pudo sacar la foto: ", "The photo could not be taken: ") + e.message;
    } finally { boton.disabled = false; }
  }

  const mandarLista = async (lista, mia) =>
    api("cameras", fusionarPorId(lista.map(sinUltimaFoto), mia.map(sinUltimaFoto), (await api("cameras")).map(sinUltimaFoto)));

  async function guardar(boton, c, lista) {
    const accion = accionActual();
    const pantallaVigenteAlGuardar = ciclo.activo();
    const card = boton.closest("[data-camara-id]"), msg = card.querySelector(".camara-guardado");
    if (mutacionEnVuelo) return;
    mutacionEnVuelo = true;
    const nuevo = sinUltimaFoto(c);
    for (const [key, , attrs] of CAMPOS) {
      const v = card.querySelector(`.camara-config [name="${key}"]`).value;
      nuevo[key] = attrs.type === "number" ? Number(v) : v.trim();
    }
    boton.disabled = true;
    try {
      await mandarLista(lista, lista.map((x) => x === c ? nuevo : x));
      if (!accionVigente(accion)) return;
      Object.assign(c, nuevo);
      card.querySelector(".camara-fecha").textContent = fechaTexto(c);
      card.querySelector(".camara-nombre").textContent = c.name;
      msg.textContent = L("Guardado.", "Saved.");
      if (!pantallaVigenteAlGuardar) accion.renovar();
    } catch (e) {
      if (ciclo.activo()) msg.textContent = L("No se guardó: ", "Not saved: ") + e.message;
    } finally {
      mutacionEnVuelo = false;
      boton.disabled = false;
    }
  }

  // Quitar y agregar mandan la lista entera (el backend la reemplaza): la pantalla se vuelve a cargar al terminar.
  async function quitar(boton, c, lista) {
    const accion = accionActual();
    const card = boton.closest("[data-camara-id]"), aviso = card.querySelector(".camara-aviso");
    if (mutacionEnVuelo) return;
    mutacionEnVuelo = true;
    boton.disabled = true;
    try {
      await mandarLista(lista, lista.filter((x) => x !== c));
      const i = lista.indexOf(c);
      if (i >= 0) lista.splice(i, 1);
      if (accionVigente(accion)) accion.renovar();
    } catch (e) {
      if (ciclo.activo()) aviso.textContent = L("No se quitó: ", "Not removed: ") + e.message;
    } finally {
      mutacionEnVuelo = false;
      boton.disabled = false;
    }
  }

  function tarjeta(c, lista) {
    const foto = c.last_photo ? fotoDe(c.id, c.last_photo.date, c.last_photo.file) : null;
    const botonQuitar = quitarBoton(L("Quitar cámara", "Remove camera"), () => quitar(botonQuitar, c, lista));
    return h("article", {class: "card camara", "data-camara-id": c.id},
      h("div", {class: "card-head"}, h("h2", {class: "camara-nombre"}, c.name), h("span", {class: "chip camara-estado", role: "status"}, L("Conectando…", "Connecting…"))),
      h("div", {class: "camara-visor"}, visorFoto(c, foto)),
      h("p", {class: "camara-fecha mute"}, fechaTexto(c)),
      h("p", {class: "camara-aviso mute"}),
      h("button", {onclick: (e) => sacarFoto(e.currentTarget, c)}, L("Sacar foto", "Take photo")),
      h("p", {class: "camara-captura mute", role: "status"}),
      h("div", {class: "camara-galeria"}, L("Cargando galería…", "Loading gallery…")),
      h("details", {class: "camara-config"},
        h("summary", {}, L("Configurar", "Configure")),
        h("div", {class: "grid2"}, CAMPOS.map(([key, rotulo, attrs]) => field(rotulo, h("input", {name: key, ...attrs, value: c[key]})))),
        h("button", {class: "camara-guardar", onclick: (e) => guardar(e.currentTarget, c, lista)}, L("Guardar", "Save")),
        h("p", {class: "camara-guardado", role: "status"}),
        botonQuitar));
  }

  // Alta: nombre e IP; el id es el primero libre cam<k>, que no esté en la lista ni tenga carpeta de fotos (una cámara
  // quitada deja sus fotos y la nueva no las hereda). El resto queda en los defaults de camera.h.
  function alta(lista, conFotos) {
    const usados = new Set([...lista.map((c) => c.id), ...conFotos]);
    let k = 1;
    while (usados.has(`cam${k}`)) k++;
    const id = `cam${k}`;
    const titulo = L("Agregar cámara", "Add camera");
    const campos = [
      h("p", {class: "mute"}, L("Usar el puerto de snapshot JPEG por HTTP (8080 por defecto).", "Use the HTTP JPEG snapshot port (8080 by default).")),
      h("div", {class: "grid2"}, field(L("Nombre", "Name"), h("input", {name: "name", autocomplete: "off"})),
        field(L("IP o nombre de red", "IP or network name"), h("input", {name: "host", autocomplete: "off", placeholder: "192.168.1.40:8080"}))),
      h("div", {class: "action"}, h("button", {class: "camara-agregar", onclick: (e) => agregar(e.currentTarget, id, lista)}, titulo)),
      h("p", {class: "camara-alta-msg", role: "status"})
    ];
    return lista.length
      ? h("details", {class: "card alta-editor camara-alta"}, sumFlecha(titulo), ...campos)
      : h("section", {class: "card camara-alta"}, h("h2", {}, titulo),
        h("p", {class: "mute"}, L("Las fotos programadas se toman durante las horas de luz.", "Scheduled photos are taken during daylight hours.")), ...campos);
  }

  // La IP puede venir pegada como URL ("http://192.168.1.50:8081/snapshot"): se queda con host y puerto. Sin puerto, 8080.
  // Puerto no numérico: NaN, y agregar lo rechaza sin mandar nada.
  function hostYPuerto(texto) {
    const hostPuerto = texto.trim().replace(/^https?:\/\//i, "").split("/")[0];
    const i = hostPuerto.lastIndexOf(":");
    if (i < 0) return {host: hostPuerto, puerto: 8080};
    const txt = hostPuerto.slice(i + 1);
    return {host: hostPuerto.slice(0, i), puerto: /^\d+$/.test(txt) ? Number(txt) : NaN};
  }

  function errorPrueba(e) {
    if (e.status === 422) return L("El puerto no devuelve JPEG. Revisar el modo snapshot.", "This port does not return JPEG. Check snapshot mode.");
    if (e.status === 504) return L("La cámara no respondió a tiempo.", "The camera did not respond in time.");
    if (e.status === 503) return L("No se pudo conectar a la cámara.", "Could not connect to the camera.");
    if (e.status === 400) return L("Revisar la dirección y el puerto.", "Check the address and port.");
    return L("El master no confirmó el snapshot.", "The master did not confirm the snapshot.");
  }

  async function agregar(boton, id, lista) {
    const accion = accionActual();
    const altaNodo = boton.closest(".camara-alta"), msg = altaNodo.querySelector(".camara-alta-msg");
    if (mutacionEnVuelo || lista.some((x) => x.id === id)) return;
    const nombreCampo = altaNodo.querySelector('[name="name"]'), hostCampo = altaNodo.querySelector('[name="host"]');
    const name = nombreCampo.value.trim(), entrada = hostCampo.value.trim(), {host, puerto} = hostYPuerto(entrada);
    if (!name || !host) { msg.textContent = L("Falta el nombre o la IP.", "The name or the IP is missing."); return; }
    if (!Number.isInteger(puerto) || puerto < 1 || puerto > 65535) { msg.textContent = L("El puerto tiene que ser de 1 a 65535.", "The port must be from 1 to 65535."); return; }
    mutacionEnVuelo = true;
    boton.setAttribute("aria-disabled", "true");
    msg.textContent = L("Probando snapshot…", "Testing snapshot…");
    let guardando = false;
    try {
      const prueba = await api("cameras/probe", {host, port: puerto});
      if (!accionVigente(accion)) return;
      if (nombreCampo.value.trim() !== name || hostCampo.value.trim() !== entrada) {
        msg.textContent = L("Cambió el borrador. Volver a probar.", "The draft changed. Test again.");
        return;
      }
      if (prueba?.ok !== true) throw new Error();
      const nueva = {id, name, host, port: puerto, photos_per_day: 4, live_interval_s: 1};
      guardando = true;
      msg.textContent = L("JPEG recibido. Guardando…", "JPEG received. Saving…");
      await mandarLista(lista, [...lista, nueva]);
      lista.push(nueva);
      if (accionVigente(accion)) {
        toast?.(L("Cámara agregada.", "Camera added."));
        accion.renovar();
      }
    } catch (e) {
      if (accionVigente(accion)) msg.textContent = guardando ? L("No se agregó: ", "Not added: ") + e.message : errorPrueba(e);
    } finally {
      mutacionEnVuelo = false;
      boton.setAttribute("aria-disabled", "false");
    }
  }

  const [lista, conFotos] = await Promise.all([api("cameras"), api("cameras/photo-ids")]);
  if (!ciclo.activo()) return;
  const tarjetas = lista.map((c) => tarjeta(c, lista));
  render(h("section", {class: "camaras"}, ...tarjetas, alta(lista, conFotos)));
  if (!ciclo.activo()) return;
  lista.forEach((c, i) => { vivo(tarjetas[i], c); pintarGaleria(tarjetas[i], c); });
}
