"use strict";
document.documentElement.lang = IDIOMA;
// lo que viene de fábrica (reglas del master, entidades del firmware) se dice en el idioma de la web mientras nadie
// lo edite; un nombre escrito por el usuario no coincide con éstos y queda como está.
const FABRICA_EN = {"Fuga de luz": "Light leak", "Lámparas antes del día": "Lamps before day", "Luces dim": "Dimmable lights", "Lamparas": "Lamps", "Lámparas": "Lamps"};
// Avisos del master (en castellano). Sólo en inglés. Cada plantilla es la frase entera (^…$): si no coincide
// entera, queda como llega, así no sale mitad y mitad. Los nombres y números se conservan con $1, $2…
const ROL_A_TOPE_EN = {deshumidificador: "dehumidifier", humidificador: "humidifier", extractor: "extractor", aire: "air conditioner", calefactor: "heater"};
const TRADUCCIONES_AVISOS = [
  {re: /^Temperatura sobre el objetivo: (.+?) en (.+?) \(objetivo (.+?)\) durante (\d+) min$/, en: "Temperature above target: $1 in $2 (target $3) for $4 min"},
  {re: /^Temperatura bajo el objetivo: (.+?) en (.+?) \(objetivo (.+?)\) durante (\d+) min$/, en: "Temperature below target: $1 in $2 (target $3) for $4 min"},
  {re: /^Humedad sobre el objetivo: (.+?) en (.+?) \(objetivo (.+?)\) durante (\d+) min$/, en: "Humidity above target: $1 in $2 (target $3) for $4 min"},
  {re: /^Aire seco respecto del objetivo: (.+?) en (.+?) \(objetivo (.+?)\) durante (\d+) min$/, en: "Dry air relative to target: $1 in $2 (target $3) for $4 min"},
  {re: /^CO2 sobre el objetivo: (.+?) en (.+?) \(objetivo (.+?)\) durante (\d+) min$/, en: "CO2 above target: $1 in $2 (target $3) for $4 min"},
  {re: /^Desvío respecto del objetivo resuelto en (.+)$/, en: "Deviation from target resolved in $1"},
  {re: /^(.+?) sin señal$/, en: "$1 has no signal"},
  {re: /^Regla «(.+?)» en revisión: (.+?) ya no tiene la opción «(.+?)»$/, en: "Rule «$1» needs review: $2 no longer has the option «$3»"},
  {re: /^Se cayó la sala: (\d+) equipos sin señal desde las (\d\d:\d\d)$/, en: "Room down: $1 devices without signal since $2"},
  {re: /^Se cayó la sala: (\d+) equipos sin señal hace (\d+) min$/, en: "Room down: $1 devices without signal for $2 min"},
  {re: /^El master estuvo sin atender (\d+) min$/, en: "The master was not attending for $1 min"},
  {re: /^Volvió la sala tras (\d+) min$/, en: "The room is back after $1 min"},
  {re: /^Volvió la sala$/, en: "The room is back"},
  {re: /^Lámpara caída: la luz medida bajó (\d+) % o más en todos los sensores hace (\d+) min$/, en: "Lamp down: the measured light dropped $1 % or more in all sensors for $2 min"},
  {re: /^El historial no se puede guardar en el disco: (\d+) filas? en memoria$/, en: "The history cannot be saved to the disk; rows in memory: $1"},
  {re: /^El historial no se puede guardar en el disco: (\d+) filas? en memoria; se perdi(?:ó|eron) (\d+) filas?$/, en: "The history cannot be saved to the disk; rows in memory: $1; rows lost: $2"},
  {re: /^Se perdi(?:ó|eron) (\d+) filas? del historial: el disco no las? aceptó y no entr(?:ó|aron) en la memoria$/, en: "History rows lost: $1; the disk did not take them and there was no room in memory"},
  {re: /^El historial no se puede guardar en la tarjeta SD: (\d+) filas? en memoria$/, en: "The history cannot be saved to the SD card; rows in memory: $1"},
  {re: /^El historial no se puede guardar en la tarjeta SD: (\d+) filas? en memoria; se perdi(?:ó|eron) (\d+) filas?$/, en: "The history cannot be saved to the SD card; rows in memory: $1; rows lost: $2"},
  {re: /^Se perdi(?:ó|eron) (\d+) filas? del historial: la tarjeta SD no las? aceptó y no entr(?:ó|aron) en la memoria$/, en: "History rows lost: $1; the SD card did not take them and there was no room in memory"},
  {re: /^La luz medida volvió$/, en: "The measured light is back"},
  {re: /^El aire está en su mínima, (.+?), y el canopy sigue en (.+?); objetivo (.+)$/, en: "The air conditioner is at its minimum, $1, and the canopy is still at $2; target $3"},
  {re: /^Tope de CO₂ por hora alcanzado \((\d+) s\)$/, en: "Hourly CO₂ cap reached ($1 s)"},
  {re: /^Hay saldo de CO₂ por hora de nuevo$/, en: "There is hourly CO₂ allowance again"},
  {re: /^Controlador (.+?) sin dato válido: apagó sus salidas$/, en: "Controller $1 has no valid reading: its outputs were turned off"},
  {re: /^Controlador (.+?) sin dato válido$/, en: "Controller $1 has no valid reading"},
  {re: /^(.+?) está en manual hace más de 12 h$/, en: "$1 has been in manual mode for over 12 h"},
  {re: /^(.+?) no volvió a manual \(prendido\) al reiniciar el master: (.+)$/, en: "$1 did not return to manual (on) after the master restarted: $2"},
  {re: /^(.+?) no volvió a manual \(apagado\) al reiniciar el master: (.+)$/, en: "$1 did not return to manual (off) after the master restarted: $2"},
  {re: /^No se pudieron guardar los manuales: si el master reinicia, puede faltar uno o volver uno ya soltado$/, en: "Manual orders could not be saved: if the master restarts, one may be missing or one already released may come back"},
  // «a tope»: sin rótulo la salida se nombra por su rol («el deshumidificador»), que también se traduce.
  ...[["el tanque lleno, ", "a full tank, "], ["el tanque vacío, ", "an empty tank, "], ["", ""]].map(([tanque, tank]) => ({
    re: new RegExp("^Ayer (.+?) estuvo prendido (\\d+) % del tiempo: revis(?:á|ar) el equipo \\(puede no dar abasto, tener " + tanque + "una falla o estar apagado\\)$"),
    en: (m, nombre, pct) => "Yesterday " + nombre.replace(/^el (deshumidificador|humidificador|extractor|aire|calefactor)/, (x, rol) => "the " + ROL_A_TOPE_EN[rol])
      + " was on " + pct + " % of the time: check the device (it may be undersized, have " + tank + "a fault or be switched off)"})),
  {re: /^(.+?) y (.+?) no coinciden: (.+?) °C y (.+?) % HR de diferencia$/, en: "$1 and $2 disagree: $3 °C and $4 % RH difference"},
  {re: /^Nombre repetido: (.+?) en (.+?), ya está en (.+)$/, en: "Duplicate name: $1 at $2, already at $3"},
  {re: /^No se pudo guardar la marca del turno de riego; no se inicia\.$/, en: "The irrigation run marker could not be saved; the run will not start."},
  {re: /^La válvula de la zona (\d+) no confirmó$/, en: "The valve in zone $1 did not confirm"},
  {re: /^Riego cortado \(zona (\d+)\): el nodo no confirmó (.+?) en (\d+) s$/, en: "Irrigation stopped (zone $1): the node did not confirm $2 within $3 s"},
  {re: /^El CO2 está (\d+) ppm bajo su objetivo hace más de 1 h con la válvula pidiendo: ¿garrafa vacía, llave cerrada, regulador chico o la sala pierde\?$/, en: "CO2 has been $1 ppm below its target for over 1 h with the valve asking: empty cylinder, closed tap, undersized regulator or a leaky room?"},
  {re: /^El CO2 está en (\d+) ppm con la válvula pulsando: ¿garrafa vacía o llave cerrada\?$/, en: "CO2 is at $1 ppm with the valve pulsing: empty cylinder or closed tap?"},
  {re: /^El CO2 no sube con los pulsos hace 1 h: ¿garrafa vacía, llave cerrada, regulador chico o la sala pierde\?$/, en: "CO2 has not risen with the pulses for 1 h: empty cylinder, closed tap, undersized regulator or room leak?"},
  {re: /^CO2 bloqueado: la lectura pasó los (.+?) ppm\. Se desbloquea solo cuando baje de (.+?) ppm\.$/, en: "CO2 blocked: the reading exceeded $1 ppm. Unblocks automatically below $2 ppm."},
  {re: /^CO2 bloqueado: sube con la válvula cerrada\. Cerr(?:á|ar) la llave de la garrafa y revis(?:á|ar) la válvula y el regulador\. Se desbloquea solo cuando deje de subir\.$/, en: "CO2 blocked: rising with the valve closed. Close the cylinder tap and check the valve and regulator. Unblocks automatically when it stops rising."},
  {re: /^CO2 bloqueado: el sensor de CO2 repite exactamente el mismo número hace (.+?) min; puede estar trabado\. Se desbloquea solo cuando la lectura se mueva\.$/, en: "CO2 blocked: the CO2 sensor has repeated exactly the same number for $1 min; it may be stuck. Unblocks automatically when the reading changes."},
  {re: /^CO2 bloqueado: el sensor de CO2 da lecturas que saltan sin sentido \(¿mojado o dañado\?\)\. Se desbloquea solo después de (.+?) min de lecturas normales\.$/, en: "CO2 blocked: the CO2 sensor readings jump erratically (wet or damaged?). Unblocks automatically after $1 min of normal readings."},
  {re: /^CO2 bloqueado: la puerta lleva (.+?) min abierta, así que no entra gas\. Se desbloquea solo cuando se cierre la puerta\.$/, en: "CO2 blocked: the door has been open for $1 min, so no gas is injected. Unblocks automatically when the door closes."},
  {re: /^CO2 bloqueado: la puerta no informa \(su equipo no da señal o el sensor no tiene lectura\), así que no se sabe si está abierta y no entra gas\. Se desbloquea solo cuando la puerta vuelva a informar\.$/, en: "CO2 blocked: the door is not reporting (its device has no signal or the sensor has no reading), so its position is unknown and no gas is injected. Unblocks automatically when the door reports again."},
  {re: /^sin lectura de CO2$/, en: "no CO2 reading"},
  {re: /^sin sensor de CO2$/, en: "no CO2 sensor"},
  {re: /^CO2 en el tope de (\d+) ppm$/, en: "CO2 at the limit of $1 ppm"},
  {re: /^CO2 desbloqueado: la lectura bajó de (.+?) ppm\.$/, en: "CO2 unblocked: the reading fell below $1 ppm."},
  {re: /^(.+?) sin lectura hace (\d+) min$/, en: "$1 no reading for $2 min"},
  {re: /^Luz detectada en la noche hace (\d+) min: (.+?) marca (.+)$/, en: "Light detected at night for $1 min: $2 reads $3"},
  {re: /^Salida de luz prendida en la noche hace (\d+) min: (.+)$/, en: "Light output on at night for $1 min: $2"},
  // Texto anterior: sigue en el historial restaurado de un master viejo.
  {re: /^Luz prendida en la noche hace (\d+) min: (.+?) marca (.+)$/, en: "Light on at night for $1 min: $2 reads $3"},
  {re: /^Luz prendida en la noche hace (\d+) min: (.+?) prendida$/, en: "Light on at night for $1 min: $2 on"},
  {re: /^Temperatura alta: (.+?) en (.+?) \(avisa desde (.+?), se cierra tras (\d+) min bajo (.+)\)$/, en: "High temperature: $1 in $2 (alerts from $3, clears after $4 min below $5)"},
  {re: /^Temperatura baja: (.+?) en (.+?) \(avisa por debajo de (.+?), se cierra tras (\d+) min sobre (.+)\)$/, en: "Low temperature: $1 in $2 (alerts below $3, clears after $4 min above $5)"},
  {re: /^Temperatura alta: (.+?) en (.+?) \(avisa desde (.+)\)$/, en: "High temperature: $1 in $2 (alerts from $3)"},
  {re: /^Temperatura baja: (.+?) en (.+?) \(avisa por debajo de (.+)\)$/, en: "Low temperature: $1 in $2 (alerts below $3)"},
  {re: /^Puerta abierta hace (\d+) min$/, en: "Door open for $1 min"},
  {re: /^Puerta cerrada$/, en: "Door closed"},
  {re: /^Riego en pausa hace 1 h$/, en: "Irrigation paused for 1 h"},
  {re: /^Temperatura normal de nuevo$/, en: "Temperature back to normal"},
  {re: /^Humedad alta: (.+?) \(límite (.+)\)$/, en: "High humidity: $1 (limit $2)"},
  {re: /^Humedad normal de nuevo$/, en: "Humidity back to normal"},
  {re: /^Ya no hay luz en la noche$/, en: "No more light at night"},
  {re: /^(.+) no prendió después de reiniciarse su nodo: aceptó la orden hace (\d+) min y sigue apagada$/, en: "$1 did not turn on after its node restarted: it accepted the command $2 min ago and is still off"},
  {re: /^(.+) lleva más de 10 min sin prender en horario de luz$/, en: "$1 has not turned on for more than 10 min during light hours"},
  {re: /^(.+) prendió$/, en: "$1 turned on"},
  {re: /^(.+) se apagó en el equipo: la luz queda en mantenimiento hasta «Reanudar alimentación»$/, en: "$1 was turned off at the device: the light stays in maintenance until “Resume power”"},
  {re: /^Alimentación de la luz reanudada$/, en: "Light power resumed"},
  {re: /^CO2 desbloqueado: dejó de subir con la válvula cerrada\.$/, en: "CO2 unblocked: it stopped rising with the valve closed."},
  {re: /^CO2 desbloqueado: el sensor de CO2 volvió a moverse\.$/, en: "CO2 unblocked: the CO2 sensor moved again."},
  {re: /^CO2 desbloqueado: el sensor de CO2 da lecturas normales\.$/, en: "CO2 unblocked: the CO2 sensor reads normally."},
  {re: /^CO2 desbloqueado: se cerró la puerta\.$/, en: "CO2 unblocked: the door was closed."},
  {re: /^CO2 desbloqueado: la puerta volvió a informar\.$/, en: "CO2 unblocked: the door reports again."},
  {re: /^(.+) perdió la salida asignada: (.+)$/, en: "$1 lost its assigned output: $2"},
  {re: /^(.+) perdió el sensor configurado: (.+)$/, en: "$1 lost its configured sensor: $2"},
  {re: /^(.+): la válvula de CO₂ \((.+)\) está en NC y sin corriente en el relé queda abierta\. Pasar?la a NA$/, en: "$1: the CO₂ valve ($2) is on NC and stays open when the relay has no power. Set it to NO"},
  {re: /^La válvula de CO₂ ya no está en NC$/, en: "The CO₂ valve is no longer on NC"},
  {re: /^Lectura descartada fuera de rango: (.+)$/, en: "Out-of-range reading discarded: $1"},
  {re: /^La lectura volvió al rango válido: (.+)$/, en: "Reading back in the valid range: $1"},
];
// Atajos de fábrica (components/cp_core/restoration.cpp): sólo se traducen si el id y el nombre son los de fábrica;
// un atajo que el usuario renombró queda con su nombre.
const ATAJOS_DE_FABRICA = {
  presencia: {es: "Estoy en la sala", en: "I'm in the room"},
  fumigar: {es: "Fumigar", en: "Fumigate"},
};
// Iconos propios: trazo de 1,8 px en una grilla de 24, sin biblioteca. Los decorativos van con aria-hidden; el texto dice lo mismo.
const ICONOS = {
  // La marca de Canopilot (web/icono.svg) en trazo: la C con el horizonte de la copa.
  canopilot: '<path d="M17.66 6.84A8 8 0 1 0 17.66 18.16" stroke-width="2.2"/><path d="M6.77 14.2a2.62 1.7 0 0 1 5.23 0a2.62 1.7 0 0 1 5.23 0A5.5 5.5 0 0 1 6.77 14.2Z" fill="currentColor" stroke="none"/><path d="M7.4 10.2h1.8l2.8 1.9 2.8-1.9h1.8" stroke-width="1.7"/><path d="M10.6 1.2h2.8L12 2.9Z" fill="currentColor" stroke="none"/>',
  camara: '<path d="M4 8h3l2-3h6l2 3h3v11H4z"/><circle cx="12" cy="13" r="3.5"/>',
  brote: '<path d="M12 21v-9"/><path d="M12 12c0-4 3-6.5 7.5-6.5 0 4-3 6.5-7.5 6.5z"/><path d="M12 15.5c0-3-2-5-6-5 0 3 2 5 6 5z"/>',
  estado: '<path d="M3 12.5h4L9.5 6l5 12.5 2.5-6h4"/>',
  control: '<path d="M4 7h9M17 7h3M4 17h3M11 17h9"/><circle cx="15" cy="7" r="2"/><circle cx="9" cy="17" r="2"/>',
  grafico: '<path d="M4 4v16h16"/><path d="M8 15l3.5-4.5 3 3L19 7"/>',
  mas: '<circle cx="5.5" cy="12" r="1.4"/><circle cx="12" cy="12" r="1.4"/><circle cx="18.5" cy="12" r="1.4"/>',
  cerrar: '<path d="M6 6l12 12M18 6L6 18"/>',
  sol: '<circle cx="12" cy="12" r="4"/><path d="M12 2.5v2M12 19.5v2M4.6 4.6L6 6M18 18l1.4 1.4M2.5 12h2M19.5 12h2M4.6 19.4L6 18M18 6l1.4-1.4"/>',
  luna: '<path d="M20 14.5A8.5 8.5 0 0 1 9.5 4a8.5 8.5 0 1 0 10.5 10.5z"/>',
  reloj: '<circle cx="12" cy="12" r="9"/><path d="M12 7v5l3 2"/>',
  mano: '<path d="M8 13V6.5a1.5 1.5 0 0 1 3 0V11M11 11V4.5a1.5 1.5 0 0 1 3 0V11M14 11V6a1.5 1.5 0 0 1 3 0v8c0 4-2.5 7-6 7-2.6 0-4-1.2-5.5-3.6L4 14.5a1.5 1.5 0 0 1 2.6-1.4L8 15"/>',
  pausa: '<circle cx="12" cy="12" r="9"/><path d="M10 9v6M14 9v6"/>',
  alerta: '<path d="M12 3.5l9.5 16.5h-19z"/><path d="M12 10v4.5M12 17.2v.3"/>',
  check: '<circle cx="12" cy="12" r="9"/><path d="M8 12.5l2.7 2.7L16 9.5"/>',
  chevron: '<path d="M9 6l6 6-6 6"/>',
  abajo: '<path d="M6 9l6 6 6-6"/>',
  gota: '<path d="M12 3.5c3.5 4.5 6 7.5 6 10.5a6 6 0 0 1-12 0c0-3 2.5-6 6-10.5z"/>',
  termometro: '<path d="M10 14.5V5a2 2 0 0 1 4 0v9.5a4 4 0 1 1-4 0z"/>',
  aire: '<path d="M3 9h11a2.5 2.5 0 1 0-2.5-2.5M3 14h15a2.5 2.5 0 1 1-2.5 2.5M3 19h7"/>',
  enchufe: '<path d="M9 3v5M15 3v5M7 8h10v3a5 5 0 0 1-10 0z"/><path d="M12 16v5"/>',
  co2: '<circle cx="8.5" cy="15" r="4.5"/><circle cx="16.5" cy="7" r="3"/><circle cx="18" cy="16.5" r="2"/><circle cx="9.5" cy="5" r="1.2"/>',
  equipo: '<rect x="4" y="4" width="16" height="16" rx="3"/><path d="M8 8h8M8 12h5M8 16h3"/>',
  reglas: '<path d="M4 6h5v5h6M15 6h5M15 16h5M9 11v7H4"/><circle cx="15" cy="11" r="2"/>',
  ajustes: '<path d="M10.44 5.49L10.64 2.90L13.36 2.90L13.56 5.49L15.50 6.29L17.47 4.60L19.40 6.53L17.71 8.50L18.51 10.44L21.10 10.64L21.10 13.36L18.51 13.56L17.71 15.50L19.40 17.47L17.47 19.40L15.50 17.71L13.56 18.51L13.36 21.10L10.64 21.10L10.44 18.51L8.50 17.71L6.53 19.40L4.60 17.47L6.29 15.50L5.49 13.56L2.90 13.36L2.90 10.64L5.49 10.44L6.29 8.50L4.60 6.53L6.53 4.60L8.50 6.29z"/><circle cx="12" cy="12" r="2.8"/>',
  lampara: '<path d="M9 18h6M10 21h4"/><path d="M12 3a6 6 0 0 0-3.5 10.9c.6.5 1 1.2 1 2.1h5c0-.9.4-1.6 1-2.1A6 6 0 0 0 12 3z"/>',
  comparar: '<path d="M3 15c3 0 3-7 6-7s3 7 6 7 3-7 6-7"/><path d="M3 19h18" stroke-dasharray="3 3"/>',
  guardar: '<path d="M7 4h10v16l-5-4-5 4z"/>',
  bajar: '<path d="M12 4v11M7.5 10.5L12 15l4.5-4.5M5 20h14"/>',
  rayo: '<path d="M13 3L5 13.5h6L10 21l8.5-10.5h-6z"/>',
  recargar: '<path d="M19.6 12a7.6 7.6 0 1 1-2.2-5.4L20 9.2"/><path d="M20 4.5v4.7h-4.7"/>',
  lapiz: '<path d="M4.5 19.5l1-4.2L15.8 5a2 2 0 0 1 2.9 0l.3.3a2 2 0 0 1 0 2.9L8.7 18.5z"/><path d="M14 6.8l3.2 3.2"/>'
};
// El triángulo late una vez cuando un problema aparece con la pantalla ya abierta; al entrar a una pantalla y en cada redibujo, no.
// renderApp cuenta los dibujos de cada visita; cada problema se reconoce por lo que tiene antes (su título) y su motivo.
const latidos = {gen: null, desde: 0, dibujo: 0, vistos: new Map()};
const claveLatido = (marca) => (marca.previousSibling?.textContent || "") + "|" + marca.title;
function latir(marca) { marca.classList.remove("latido"); void marca.offsetWidth; marca.classList.add("latido"); }
document.getElementById("marca").append(icono("canopilot"));
// Los rótulos fijos de cuerpo.html, para los lectores de pantalla, en el idioma de la web.
for (const [sel, rotulo] of [[".brand", L("Canopilot: ir a Estado", "Canopilot: go to Status")], ["#nav", L("Todas las pantallas", "All screens")],
  ["#atajos", L("Accesos", "Quick access")]]) document.querySelector(sel)?.setAttribute("aria-label", rotulo);
// Caché de portada y salidas por URL y sala; el master las comparte entre dispositivos.
// La última selección sigue local. Las vistas antiguas se migran al master (ver graficos).
// Sólo guardan keys técnicas; los nombres visibles nunca cambian la identidad de una señal.
const clavePreferencias = (room) => "cp-preferencias-web-v1:" + encodeURIComponent(location.origin) + ":" + encodeURIComponent(String(room || "cuarto"));
// Los órdenes de fábrica anteriores se guardaban aunque nadie los eligiera: se toman como de fábrica.
// normalizarPortada agrega al final las tarjetas nuevas antes de comparar (por eso el primero termina en avisos).
const IDS_PORTADA = TARJETAS_PORTADA.map(([id]) => id);
const ORDENES_PORTADA_ANTERIORES = new Set(["pendientes,atajos,fase,mediciones,salidas,riego,sensores,notas,avisos",
  "pendientes,fase,mediciones,atajos,salidas,riego,sensores,avisos,notas",
  "pendientes,fase,mediciones,atajos,salidas,avisos,riego,sensores,notas",
  "fase,mediciones,aire,atajos,salidas,avisos,riego,sensores,notas,pendientes",
  "fase,mediciones,atajos,salidas,avisos,aire,riego,sensores,notas,pendientes",
  "fase,mediciones,atajos,salidas,avisos,aire,riego,sensores,pendientes,notas",
  "mediciones,fase,atajos,salidas,avisos,riego,sensores,notas,pendientes",
  "fase,mediciones,salidas,avisos,aire,riego,notas,atajos,pendientes,sensores",
  "fase,mediciones,sensores,aire,salidas,avisos,atajos,notas,riego,pendientes",
  "fase,mediciones,aire,salidas,avisos,atajos,notas,riego,pendientes,sensores",
  "fase,mediciones,aire,salidas,avisos,riego,atajos,notas,pendientes,sensores"]
  // Aire dejó de ser una tarjeta: se compara sin las que ya no están.
  .map((orden) => orden.split(",").filter((id) => IDS_PORTADA.includes(id)).join()));
const portadaPorDefecto = () => ({visibles: [...IDS_PORTADA], orden: [...IDS_PORTADA]});
function normalizarPortada(raw) {
  if (!raw || typeof raw !== "object") return portadaPorDefecto();
  const unicos = (xs) => [...new Set(xs.map((id) => id === "presencia" || id === "tareas" ? "atajos" : id).filter((id) => IDS_PORTADA.includes(id)))];
  // Si existían ambas tarjetas, la combinada conserva el lugar de Atajos. Cualquiera de las dos visibles la deja visible.
  const orden = Array.isArray(raw.orden) ? unicos(raw.orden.includes("atajos") || raw.orden.includes("presencia") ? raw.orden.filter((id) => id !== "tareas") : raw.orden) : [];
  // El orden guardado lleva todas las tarjetas que existían: la que falta es nueva y entra visible.
  const nuevas = orden.length ? IDS_PORTADA.filter((id) => !orden.includes(id)) : [];
  for (const id of IDS_PORTADA) if (!orden.includes(id)) orden.push(id);
  // Un orden de fábrica viejo, completo, sigue siendo de fábrica aunque después hayan aparecido tarjetas.
  // Un recorte elegido por el usuario no: coincide en el orden relativo y no es la lista de fábrica.
  const deFabrica = (ids) => ORDENES_PORTADA_ANTERIORES.has(ids.join()) || ids.join() === IDS_PORTADA.join();
  if (deFabrica(orden) || (nuevas.length && deFabrica(orden.filter((id) => !nuevas.includes(id))))) orden.splice(0, orden.length, ...IDS_PORTADA);
  return {visibles: Array.isArray(raw.visibles) ? unicos([...raw.visibles, ...nuevas]) : [...IDS_PORTADA], orden};
}
function aplicarTema(tema = temaGuardado()) {
  const raiz = document.documentElement;
  if (tema === "sistema") delete raiz.dataset.theme; else raiz.dataset.theme = tema === "oscuro" ? "dark" : "light";
  // El color de la barra del navegador acompaña a la cabecera del tema que queda a la vista.
  const color = getComputedStyle(raiz).getPropertyValue("--head").trim();
  const meta = document.querySelector('meta[name="theme-color"]');
  if (meta && color) meta.setAttribute("content", color);
}
aplicarTema();
matchMedia("(prefers-color-scheme: dark)").addEventListener("change", () => { if (temaGuardado() === "sistema") aplicarTema("sistema"); });
const DUENO = {manual: L("Manual", "Manual"), regla: L("regla", "rule"), riego: L("riego", "irrigation"), controlador: L("ambiente", "climate"), respaldo: L("respaldo", "backup"), base: L("orden puntual", "one-off command")};
const p2 = (n) => String(n).padStart(2, "0");
// Tiempo en objetivo hoy (dentro de la banda), d\u00eda y noche por separado, desde el `today` de GET /controllers.
// Una mitad con menos de una hora de datos (total en minutos) no se nombra: el primer d\u00eda un "d\u00eda 0 %" de pocos
// minutos asusta y no dice nada. Sin ninguna, no hay l\u00ednea (un "sin datos \u00b7 sin datos" no dice nada).
const MIN_MINUTOS_BANDA = 60;
// Insignia de franja: sol de día, luna (cuarto) de noche. No es un botón: dice qué objetivo rige. La palabra va
// oculta para lectores de pantalla y búsquedas de texto.
const SVG_FRANJA = {
  day: '<svg viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><circle cx="12" cy="12" r="5"/><g stroke="currentColor" stroke-width="2" stroke-linecap="round"><path d="M12 1.5v3M12 19.5v3M1.5 12h3M19.5 12h3M4.6 4.6l2.1 2.1M17.3 17.3l2.1 2.1M4.6 19.4l2.1-2.1M17.3 6.7l2.1-2.1"/></g></svg>',
  night: '<svg viewBox="0 0 24 24" fill="currentColor" aria-hidden="true"><path d="M15 3a9 9 0 1 0 6 15.5A7.5 7.5 0 0 1 15 3z"/></svg>',
};
// Destino de un aviso: segmentos ya estructurados (ref) o la gramática de la clave. Un rótulo visible no es clave.
const PANTALLAS_REF = {dispositivos: 1, riego: 1, ajustes: 1, aire: 1};
const SUBS_REF = {ambiente: 1, reglas: 1, atajos: 1, tareas: 1};
const CO2_SUELTO = {"co2-alto": 1, "co2-sube_cerrada": 1, "co2-congelado": 1, "co2-erratico": 1, "co2-puerta": 1, "co2-puerta_sin_lectura": 1};
// Motivos que requieren atención en Aire y en Salidas.
const AIRE_SALIDA_ENFRIANDO_C = 6;
const AIRE_SALIDA_SIN_FRIO_C = 3;
// Lo del aire en una línea, en palabras: a cuánto lo pone el master (la consigna que le manda al equipo) y cómo está
// el canopy contra su objetivo. «Canopy 24,8 °C, objetivo 24 · le pide 23 °C». El motivo, si hay, va aparte.
// «le pide» sólo mientras el master le manda: parado (sin protocolo, buscando, apagado...) parecería que enfría.
const AIRE_MANDA = new Set(["", "sin_respuesta", "sin_canopy"]);
function enlacesDe(devices) {
  const out = [];
  for (const d of devices || []) for (const l of d.links || []) if (l && typeof l.key === "string" && l.key && l.entity && d.id) out.push({id: d.id, key: l.key, entity: l.entity, role: l.role || ""});
  return out;
}
function enlaceSenal(sensorKey, devices) {
  const hit = enlacesDe(devices).find((l) => l.key === sensorKey);
  return hit ? hashAncla("dispositivos", hit.id, hit.entity) : null;
}
function refDe(ref, devices) {
  if (!Array.isArray(ref) || ref.length < 2 || ref.length > 3 || !ref.every((p) => typeof p === "string" && p !== "")) return null;
  if (ref[0] === "reasignar" && ref.length === 2) return hashReasignar(ref[1]);
  if (ref[0] === "senal" && ref.length === 2) return enlaceSenal(ref[1], devices);
  if (ref[0] === "salida" && ref.length === 2) return hashSalida(ref[1]);
  if (ref[0] === "control" && ref.length === 3 && SUBS_REF[ref[1]]) return hashControl(ref[1], ref[2]);
  if (PANTALLAS_REF[ref[0]]) return hashAncla(...ref);
  return null;
}
function claveAviso(key) {
  if (key.endsWith(":suelto")) { const base = key.slice(0, -7); if (CO2_SUELTO[base]) return base; }
  return key;
}
function restoClave(key, pref) { return key.startsWith(pref) ? key.slice(pref.length) : null; }
function destinoDeClave(key, devices) {
  const fijos = {"temp-alta": ["control", "ambiente"], "temp-baja": ["control", "ambiente"], "co2-alto": ["ajustes", "avisos", "co2_max_ppm"], "co2-sube_cerrada": ["ajustes", "avisos", "co2_rise_ppm_min"], "co2-puerta": ["ajustes", "avisos", "co2_door_min"], "co2-puerta_sin_lectura": ["ajustes", "avisos", "co2_door_min"], "riego-marca": ["ajustes", "historial"]};
  if (fijos[key]) return hashAncla(...fijos[key]);
  const senal = restoClave(key, "sin-senal:");
  if (senal !== null) return senal ? hashAncla("dispositivos", senal, "host") : null;
  const lectura = restoClave(key, "sin-lectura:");
  if (lectura !== null) return lectura ? enlaceSenal(lectura, devices) : null;
  const binario = restoClave(key, "puerta:") ?? restoClave(key, "falla:");
  if (binario !== null) {
    const corte = binario.indexOf("#"), sensor = corte < 0 ? binario : binario.slice(0, corte);
    return sensor ? enlaceSenal(sensor, devices) : null;
  }
  const par = restoClave(key, "discrepan:");
  if (par !== null) {
    const punto = par.split("|")[0];
    const hit = punto ? enlacesDe(devices).find((l) => lugarDe(l.key) === punto && variableDe(l.key) === "temp") : null;
    return hit ? hashAncla("dispositivos", hit.id, hit.entity) : hashAncla("ajustes", "avisos", "pair_diff_temp_c");
  }
  for (const pref of ["no-enviada:", "sin-flujo:", "manual-largo:", "manual-perdido:"]) {
    const salida = restoClave(key, pref);
    if (salida !== null) return salida ? hashSalida(salida) : null;
  }
  const ambiente = restoClave(key, "sin-dato:");
  if (ambiente !== null) return ambiente ? hashControl("ambiente", ambiente) : null;
  const regla = restoClave(key, "regla:");
  if (regla !== null) { const corte = regla.indexOf(":"); return corte > 0 ? hashControl("reglas", regla.slice(0, corte)) : null; }
  if (key === "co2-congelado" || key === "co2-erratico") {
    const hits = enlacesDe(devices).filter((l) => l.role === "co2" || variableDe(l.key) === "co2");
    return hits.length === 1 ? hashAncla("dispositivos", hits[0].id, hits[0].entity) : null;
  }
  if (key === "co2-no-sube") {
    const hits = enlacesDe(devices).filter((l) => l.role === "co2_valvula");
    return hits.length === 1 ? hashSalida(hits[0].key) : null;
  }
  return null;
}
const CAUSA_PROPIA = /controlador:|regla:|luz:horario|riego:zona|^manual$/;
// OPCION_LAMPARA: un CH de la Potencia que forma parte del grupo Lámparas (ajuste del nodo, sin enlace propio).
const OPCION_SIN_FUNCION = "@sin_funcion", OPCION_ALIMENTACION = "@alimentacion", OPCION_LAMPARA = "@lampara";
// Lo que sigue al primer "/", en minúsculas y sin acentos; lo que no es [a-z0-9] pasa a "_", sin repetidos ni en los bordes.
function slugEntidad(entity) {
  return entity.slice(entity.indexOf("/") + 1).normalize("NFD").replace(/[̀-ͯ]/g, "").toLowerCase()
    .replace(/[^a-z0-9]+/g, "_").replace(/^_+|_+$/g, "");
}
// Tipo que dice un proyecto de firmware («canopilot.potencia» -> «Potencia»); el resto, por su nombre.
const TIPOS_PROYECTO = {"canopilot.clima": L("Clima", "Climate"), "canopilot.potencia": L("Potencia", "Power"), "canopilot.riego": L("Riego", "Irrigation"),
  "canopilot.aire": L("Aire", "Air"), "canopilot.co2": "CO₂", "canopilot.camara": L("Cámara", "Camera")};
const tipoDeProyecto = (proyecto) => TIPOS_PROYECTO[proyecto] || inicial(String(proyecto).replace(/^canopilot\./, ""));

let corteMasterDesde = null, ultimoCorteMaster = null;
const MOTIVO_MASTER = L("No disponible: el master no responde", "Unavailable: the master is not responding");
function actualizarConexionMaster(caido) {
  if (sinConexion === caido) return;
  if (caido) corteMasterDesde = horaDelMaster(anclaHora?.time, performance.now() - (anclaHora?.recibido ?? performance.now()), false);
  else if (corteMasterDesde) ultimoCorteMaster = {desde: corteMasterDesde};
  sinConexion = caido;
  if (!caido) corteMasterDesde = null;
  $("#app").dataset.masterOffline = String(caido);
  document.querySelectorAll("[data-requiere-master]").forEach(pintarDisponibilidadMaster);
  document.querySelectorAll("[data-confirmacion-manual]").forEach((el) => el._pintar());
  pintarDatosSinMaster();
  pintarContenidoSinMaster();
}
let salaPuntos = null;
let reintentarSlotsPuntoDesde = 0;
// «Guardando…» en el botón que disparó el guardado mientras el master responde. El clic se anota en captura
// porque Safari no le da el foco a un botón tocado. Vale sólo mientras se despacha ese clic: un guardado posterior
// (un change, un temporizador) no marca un botón viejo. Un botón que ya está ocupado (Guardar cambios) se deja.
let botonPulsado = null;
document.addEventListener("click", (e) => { botonPulsado = e.target.closest?.("button") || null; setTimeout(() => { botonPulsado = null; }); }, true);
function marcarGuardando(b = botonPulsado) {
  if (!b || !b.isConnected || b.getAttribute("aria-busy") === "true") return () => {};
  const hijos = [...b.childNodes], deshabilitado = b.disabled;
  b.replaceChildren(T.guardando); b.disabled = true; b.setAttribute("aria-busy", "true");
  return () => { b.replaceChildren(...hijos); b.disabled = deshabilitado; b.removeAttribute("aria-busy"); };
}
// ---- Errores al guardar: una caja junto al formulario (la fila del botón, o la barra de guardar) que queda hasta que
// el guardado sale bien o se descarta. Si el master dice qué dato falló (campo, data-campo en el input), se abre su
// plegable y el foco va a él. Además sale el toast de siempre; sin dónde poner la caja (un guardado que no salió de un
// botón), queda sólo el toast.
const erroresJunto = new WeakMap();
// Las fases de fábrica se llaman vege, flora y secado: a la vista van con su nombre. Una fase propia sale con inicial.
const NOMBRES_FASE = {vege: L("Vegetativo", "Vegetative"), flora: L("Floración", "Flowering"), secado: L("Secado", "Drying")};
// HH:MM:SS de 24 h (toLocaleTimeString("es-AR") da "03:15:47" a las 15:17 en algunos navegadores).
const horaLocal = (d) => d.toTimeString().slice(0, 8);
// Pausa de avisos de un equipo: "avisos pausados hasta 18:00" (hora local), "...hasta reactivar" o "" si no está en pausa.
const horaDeEpoch = (e) => horaLocal(new Date(e * 1000)).slice(0, 5);
// Un "?" con su explicación, para cualquier pantalla: ayuda(texto, nombre de lo que explica). Se abre con el mouse encima,
// con el foco (teclado) y con un toque (celular); se cierra con Esc, con un toque afuera o al salir. Hay uno abierto a la vez.
let ayudaAbierta = null;
// La portada del proyecto: GitHub Pages del repo de tools/sitio.mjs (REPO). Las ayudas enlazan a lo que las explica.
const SITIO = "https://canopilot.com/";
// En inglés, las páginas del sitio son .en.html y las anclas salen de los títulos en inglés.
const PROBALO = L("guias/recorrido-humedad.html#3-probalo-antes-de-comprar", "guias/recorrido-humedad.en.html#3-try-it-before-buying");
const CONFIGURARLO = L("guias/recorrido-humedad.html#5-configurarlo-en-el-master", "guias/recorrido-humedad.en.html#5-set-it-up-on-the-master");
const AYUDA_SITIO = {
  Banda: [PROBALO, L("La banda, en el recorrido de humedad", "The band, in the humidity walkthrough")],
  Diferencia: [PROBALO, L("La banda total, en el recorrido de humedad", "The total band, in the humidity walkthrough")],
  "Función": [L("aprender/13-web-del-master.html#teoría-mínima", "aprender/13-web-del-master.en.html#core-theory"), L("Qué es la función, en la lección 13", "What the function is, in lesson 13")],
  Fuente: [CONFIGURARLO, L("La fuente, en el recorrido de humedad", "The source, in the humidity walkthrough")],
  Cuenta: [CONFIGURARLO, L("Cómo se combinan los puntos, en el recorrido de humedad", "How the points are combined, in the humidity walkthrough")],
  prioridad: [PROBALO, L("Quién manda, en el recorrido de humedad", "Who is in charge, in the humidity walkthrough")],
  telegram: [L("guias/recorrido-clima-y-avisos.html#5-configurarlo-en-el-master", "guias/recorrido-clima-y-avisos.en.html#5-set-it-up-on-the-master"),
    L("Telegram, en el recorrido de clima y avisos", "Telegram, in the climate and alerts walkthrough")],
};
// Los rótulos en inglés llevan a lo mismo.
Object.assign(AYUDA_SITIO, {Band: AYUDA_SITIO.Banda, Difference: AYUDA_SITIO.Diferencia, Role: AYUDA_SITIO.Rol, Source: AYUDA_SITIO.Fuente, Combine: AYUDA_SITIO.Cuenta});
document.addEventListener("keydown", (e) => { if (e.key === "Escape" && ayudaAbierta) ayudaAbierta.cerrar(); });
document.addEventListener("pointerdown", (e) => { if (ayudaAbierta && !ayudaAbierta.wrap.contains(e.target)) ayudaAbierta.cerrar(); });
addEventListener("scroll", () => { if (ayudaAbierta) ayudaAbierta.cerrar(); }, true);
let salidasVisita = null;



