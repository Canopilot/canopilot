**Español** · [English](API.en.md)

# API del master

Contrato HTTP del master: el mismo en el ESP32 (`cp_master`) y en la PC (`sim/master_host`), porque los dos usan
`cp_core`. La web del master es un cliente más de esta API.
Prefijo `/cp/api`. JSON UTF-8. GET consulta, POST modifica. Con contraseña habilitada, la web y la API
piden Basic auth (`admin`). Sin credenciales válidas devuelven 401 `{"ok":false,"error":"falta la contraseña"}`.
`GET /ping` es público. Una instalación nueva arranca con el usuario `admin` y la contraseña `canopilot` ya activos.
POST recibe un objeto JSON; JSON inválido: 400. Ruta inexistente: 404.
Errores: `{"ok":false,"error":"mensaje"}`; éxito de escritura: `{"ok":true}` salvo indicación.
Un 500 que empieza con «Aplicado, pero no se pudo guardar» dice que el cambio ya rige y se pierde al reiniciar el master.

En el master ESP32, el plazo HTTP distingue un pedido pendiente de otro ya iniciado.
Si vence antes de empezar, responde 503 y declara que no se ejecutó; el loop descarta ese pedido.
Si vence durante la ejecución, responde 503 con «resultado incierto»: la acción puede terminar.
La web consulta el estado después de ese resultado y mantiene el aviso; no reenvía el POST.
Una respuesta ya resuelta se usa sin prolongar indefinidamente la espera del handler.
Consultar estado informa lo disponible; no demuestra por sí solo un efecto físico.

## Contraseña de fábrica

La aplicación sigue entrando por `/cp/` con el desafío de autenticación cuando corresponde, sin bienvenida pública. El primer recorrido ofrece nombre de sala opcional y acceso al cambio de clave con `admin` visible; usa los mismos `POST /room` y `POST /settings` de Ajustes.

Una instalación nueva es un almacén donde faltan el respaldo `config`, la marca `formato` y todas las secciones
de configuración que el master carga al iniciar. El reloj, las vistas y el historial no cuentan. Un error de
lectura cuenta como estado existente, no como instalación nueva.

En ese caso el master deja activa la contraseña de fábrica — usuario `admin`, contraseña `canopilot` — y la guarda
en `settings` en el acto, así un reinicio no vuelve a tratarla como nueva. Hay que cambiarla en Ajustes → Acceso
(`POST /settings`). Una instalación que ya tenía configuración conserva su acceso, incluso con la contraseña apagada.

- `GET /ping` sigue público.
- `GET /state` publica `factory_password` (booleano): `true` sólo mientras la contraseña siga siendo la de fábrica
  y esté habilitada. Esa respuesta no incluye el texto de la contraseña.
- No hay ruta `/setup`. Sin credenciales, `GET` o `POST /setup` responden 401; con la autenticación vigente, 404.

## Cámara: prueba antes del alta (PC)

`GET /state` incluye `cameras`, la capacidad del master: PC y Raspberry Pi admiten capturas; en el ESP32 el menú no muestra Cámara y un enlace directo a `#camara` explica su ausencia.

`POST /cameras/probe` recibe `{"host":"192.168.1.40","port":8080}` y prueba un snapshot HTTP con `GET /`, con un plazo total de 5 s. Devuelve 200 `{"ok":true}` si recibe HTTP 200 y marcadores JPEG de inicio y fin, 400 por host/puerto inválido, 503 sin conexión, 504 por timeout o 422 por formato incompatible. Los errores usan `{"ok":false,"error":"mensaje"}`. No persiste cámaras ni fotos: el alta guarda la lista con `POST /cameras` sólo después de la prueba satisfactoria. HTTPS, RTSP y rutas personalizadas no están implementados. [Contrato y verificación](DESARROLLO.md#contratos-del-primer-recorrido-y-cámara).

## Luces sin hora confiable

En modo `schedule`, con `time.valid=false` o `time.est=true`, `GET /state` publica
`light.state="on"` mientras continúa la franja vigente y `"off"` después del corte
o si arranca sin una franja que continuar. `light.next_off_s` cuenta los segundos hasta
ese corte, redondeados hacia arriba, o vale `-1` si no hay corte pendiente.
`light.next_on_s` vale `-1`. El estado describe la decisión del horario.
Al arrancar sin hora confiable (o con hora estimada) hay una gracia de 60 s: `light.state="unknown"` y el horario
no manda ningún OFF ni ON a las luces; las salidas quedan como estén. Si la hora confiable llega dentro de la gracia,
decide el horario de siempre; a los 60 s sin hora se apagan («luz:horario sin hora»). Perder la hora después de
tenerla no usa la gracia. El CO₂ queda inhibido durante la gracia.
`POST /manual` rechaza con 409 un nuevo ON para una salida de luz mientras falte hora confiable.

## Alimentación de las luces

`GET`/`POST /room` traen `light_power_key` (la salida elegida, o null) y `light_power_auto` (de fábrica true). Con la
clave en null y `light_power_auto` en true, el master usa el único grupo «Lámparas» (`switch/Lámparas` sin función) de
un equipo confirmado de la sala, salvo con la regla `lamparas-antes-del-dia` activa o con dos grupos. false es
«Ninguna»: no maneja ninguna. `GET /state` trae en `light.power` la que usa (`key`) y la que usaría Automática
(`auto_key`), o null. La alimentación no pide sensor de luz.

## Altura de la lámpara

`GET /room` trae `lamp_height_cm` (distancia de la lámpara a la copa, o null), `lamp_height_at` (epoch de la medición, o
null si se anotó sin hora real) y `lamp_height_max_cm` (límite de aviso, o null = sin aviso). Los cambia
`POST /cp/api/light/height` con `{"cm":130,"max_cm":60,"actor":"web"}` (`cm` y `max_cm` opcionales, cada uno de 1 a 500 o
null; al menos uno): `cm` fija la fecha de la medición y deja un evento `altura` (valor `130`, o `sin medir` con null) en
el CSV; `max_cm` solo no deja evento. `POST /room` no pisa estos campos. Con límite y `cm` mayor que él, el aviso
`altura-lampara` está activo. Sólo registro: ninguna orden a equipos cambia. Fuera de rango: 400.

## Gas de CO₂: litros y tubo

`GET /cp/api/co2/usage` cuenta los segundos que se observó abierta la válvula de gas: `today.valve_s` (día local; 0 sin
hora real) y `tube.valve_s` (desde «Puse tubo nuevo»). Con el caudal del regulador cargado (`co2_flow_l_min` en
`POST /settings`, número de 0 a 100 L/min, de fábrica 0 = vacío) agrega `flow_l_min`, `today.liters`, `tube.liters` y
`tube.kg` (1 L ≈ 1,84 g a 20 °C y 1 atm); sin caudal son null y sólo hay segundos. `tube.days_left` sale sólo con
`content_kg`, caudal y 3 días enteros de datos desde el tubo (el master prendido el 90 % del día); si no, null. `gas` dice si la sala tiene válvula de CO₂.
`POST /cp/api/co2/tube` con `{"weight_kg":14.2,"content_kg":10,"actor":"web"}` (todo opcional, cada uno mayor que 0 y
hasta 500) anota «puse tubo nuevo»: fecha del master, cuenta del tubo en cero y un evento `tubo` en el CSV. Fuera de
rango: 400. Sin hora real del master: 409. Se guarda cada 10 min y al anotar el tubo, y sobrevive a un reinicio.
Sólo cuentas: ninguna orden a equipos cambia.

## VPD

Las lecturas son VPD del aire en kPa. Cada punto con `/temp` y `/rh` frescos publica
`<punto>/vpd`, incluyendo virtuales. Lo que decide (los controladores de VPD, las reglas, los objetivos de VPD de las fases y la
hoja mojada) usa el offset de hoja de la sala, `leaf_offset` en `GET`/`POST /room` (°C, de -15 a 15, de fábrica 0),
sólo con las luces prendidas. `GET /state` trae `leaf_offset_now`, el que vale en ese momento (0 a oscuras). Los
controladores ya no llevan `leaf_offset`: una config vieja sin el campo en la sala toma el del primer controlador de
VPD habilitado, lo guarda en la sala y después lo ignora.
Se deriva en cada tick; si falta o vence una entrada, VPD queda sin valor en ese mismo tick.
En una regla, tanto Cuando como Si sobre `<punto>/vpd` usan el VPD de hoja con el offset de la sala y las luces
prendidas. A oscuras, sin saber si hay luz o con offset 0, usan el del aire como antes. Las lecturas publicadas y
el historial siguen siendo del aire.

- `GET /state`: `{"sensors":[{"key":"clima/vpd","value":1.267,"age_s":0}]}` (extracto).
  Sin valor: `"value":null`. Un sensor binario (puerta, falla) publica sólo al cambiar: conserva su último `value` mientras
  su equipo responda. Sin parámetros ni errores propios.
- `GET /data?key=clima%2Fvpd`: `{"key":"clima/vpd","samples":[[1790700000,1.267]]}`.
  Sin muestras: `"samples":[]`; sin key: `{"keys":["clima/vpd"]}`. La lista también trae `catalog`: `{key, point, variable, label, unit}` de las claves físicas confirmadas; sin metadata no se inventa magnitud.
- `GET /export?date=2026-09-29` (host): CSV diario, incluye filas `sensor,clima/vpd,1.27`.
  404 si no hay archivo. Muestreo de sensores cada 60 s, ring de 360 muestras por clave.

## Banda efectiva de los controladores

`GET /controllers` devuelve en cada controlador `band` como banda efectiva, es decir, la histéresis
total que usa el control, con bordes en `target ± band/2`. El piso depende de la variable: temperatura
2 °C, HR 5 puntos porcentuales, VPD 0,2 kPa y CO₂ 100 ppm. Por ejemplo, una banda de temperatura de
1 °C se usa como 2 °C.

Al cargar una configuración vieja con una banda menor que el piso, el master la acepta y eleva la
banda efectiva al piso para no dejar la sala sin control. En `GET /controllers`, `band_piso:true`
indica que ocurrió esa corrección; si no hubo corrección, el campo se omite. La web también muestra
la banda efectiva y no permite guardar un valor inferior al piso.

`POST /controllers` reemplaza la lista entera: un controlador que no viene se borra. Con
`{"patch":true,"controllers":[{"id":"a","targets":[...]}]}` se reemplazan sólo los `targets` de los id
nombrados. El pulso, la espera, la banda, las salidas, `co2_night` y los controladores que no vienen quedan
como están. `targets` es la lista completa de ese ambiente: omitir `day` borra el objetivo de día y deja la
noche si viene. Un id desconocido responde 404 `no existe ese controlador` y no cambia nada. Un id vacío o
repetido, o un `patch` que no es booleano, responden 400. La lista vacía no hace nada. Una salida con rol `aire`
responde 400: el aire lo maneja la página Aire. Un ambiente guardado antes con esa salida se carga igual, sin efecto.

`GET /state` trae en cada controlador `takes` (aditivo): por cada rol de sus salidas, las claves que ese ambiente
toma de verdad. Sin `keys` son todas las del rol; con `keys`, sólo esas. El rol `aire` nunca entra. Un rol sin
salidas va con la lista vacía. Estado y Control dicen si el ambiente regula a partir de esto.

`cycle_s` en un controlador es el [ciclo fijo](SISTEMA.md): 0 o ausente, apagado; si no, de 600 a 3600. Fuera de ese
rango, en CO₂ o con salidas que suben y salidas que bajan a la vez, `POST /controllers` responde 400. Mientras el modo
rige, `GET /state` agrega en ese controlador `duty` (qué % del ciclo anda; 100 o 0 si está a más de una banda del
objetivo) y `cycle_left_s` (lo que falta del ciclo del primer equipo; 0 si está lejos). Sin el modo, o sin dato, no van.

## Fases con fecha

Fechas civiles locales `AAAA-MM-DD`, no UTC. Día 1 en el inicio, semana = `(día-1)/7+1`.
Sin fecha o sin hora válida, contadores null. Se conserva la fecha de cada fase al editar su horario.
Una programación pendiente por sala; al volver con hora válida aplica incluso si el master estuvo
apagado en la fecha. Su inicio es la fecha programada. Activar manualmente cancela la programación.

- `GET /phases`: conserva `active` y `phases`; cada fase agrega `started_on` (fecha o null).
  Agrega `scheduled`: `{"name":"flora","on":"2026-10-15"}` o null.
- `POST /phases`: reemplaza `phases` y, si se incluye, `cycle`. Cada `started_on` omitido conserva
  la fecha de esa fase. La fase activa y la transición se modifican por sus rutas propias.
  400 por tabla o fecha inválida.
  Con `{"patch":true}` no reemplaza la tabla: aplica sólo las fases nombradas y, en cada una, sólo las
  claves presentes (`lights_on`, `light_minutes`, `duration_days`, `next`, `light_pct`, `started_on`, `day`, `night`).
  `day` o `night`, si vienen, reemplazan esa franja; un `final` omitido se conserva. `duration_days: null`
  y `light_pct: null` borran ese dato. Una fase que no está en el pedido no cambia. La lista vacía no hace
  nada. Una fase desconocida responde 404 `no existe esa fase` y no cambia nada; una repetida, o un `patch`
  que no es booleano, responden 400. No se leen `cycle`, `active` ni `scheduled`. Sin `patch`, o con
  `patch:false`, el POST sigue reemplazando la tabla entera.
- `POST /phases/activate`: `{"name":"flora","started_on":"2026-09-29"}`.
  Sin `started_on`, usa hoy si hay hora; de lo contrario queda null. 404 si no existe;
  400 por fecha imposible o inicio futuro (cuando hay hora para compararlo).
- `POST /phases/schedule`: `{"name":"flora","on":"2026-10-15"}`. Requiere hora válida
  y fecha posterior a hoy; 409 sin hora, 400 fecha inválida/no futura, 404 fase desconocida.
  Cancelar: `{"scheduled":null}`.
- `POST /phases/rename`: `{"from":"flora","to":"Floración"}`. Cambia el nombre en la tabla, `next`, `scheduled`,
  las pasadas del ciclo en curso, los objetivos de los ambientes, las reglas y el riego por fase, y los guarda.
  La activa sigue activa. El historial, las notas y los ciclos archivados conservan el nombre de entonces.
  `to` sin espacios en los bordes; 400 si queda vacío o pasa de `fase_nombre_max` (`GET /limits`), 409 si ya existe,
  404 si `from` no existe. Un rechazo no cambia nada.
- `POST /phases/order`: `{"names":["Esquejes","vege","flora","secado"]}`. Ordena la tabla (la web y la transición
  puntual la usan así); la activa no cambia. 409 si la lista no trae cada fase una vez; 400 si no es una lista de
  nombres. La fase siguiente del plan sigue siendo `next`.
- `GET /state`: conserva `phase` string; agrega
  `"phase_progress":{"started_on":"2026-09-29","day":12,"week":2}` (extracto).

Las fechas y la programación van a la sección persistida `phases`.

## Cambios automáticos opcionales

- `GET /phases` incluye `automatic` y `gradient`, booleanos persistidos y apagados de fábrica.
  Una configuración anterior sin estas claves arranca con ambos en `false`.
  `POST /phases` admite `{"automatic":true}` o `{"gradient":true}` sin reenviar la tabla;
  también admite ambos al guardar fases o un patch. Los valores omitidos conservan el ajuste actual;
  un valor que no sea booleano responde 400 sin modificar nada.
- Con `automatic: true`, `duration_days` y `next` definen la cadena: la fase siguiente comienza
  al vencer la duración, a su hora de referencia diaria. `next: null` termina la cadena y conserva
  la fase, con aviso al vencer. Una transición puntual en `scheduled` reemplaza el próximo salto.
  El destino debe existir y la cadena no puede formar un ciclo.
  Con `automatic: false`, no se ejecuta ni la cadena ni `scheduled`: se conservan para reanudar
  y la fase se elige mediante `/phases/activate`.
- `gradient: true` sólo actúa con `automatic: true`, inicio conocido, duración y siguiente fase.
  Usa la rampa lineal de clima existente para llevar temperatura y HR/VPD de día y noche a los
  objetivos iniciales de la fase siguiente. Cualquier final manual de la fase tiene prioridad;
  los finales automáticos no se escriben en la tabla. `today`, los controladores y Aire reciben
  los mismos objetivos efectivos. También interpola `light_pct` al entero más próximo entre el
  nivel inicial de ambas fases, con el mismo día de rampa y último escalón `duration_days - 1`.
  Si alguno no fija nivel (`null` / -1 interno), conserva el de la activa. La rampa climática manual
  no impide este degradé del dimmer; los mandos manuales y las reglas de nivel conservan prioridad.
  `today.light_pct` expone el nivel derivado (o `null` sin consigna), sin modificar los extremos guardados.
  El horario de luz y el target de CO₂ cambian al pasar de fase, sin interpolación.
  Apagar el automatismo conserva el ajuste `gradient`.

### Nivel temporal de luz

`POST /light/level {"phase":"flora","pct":38}` reemplaza la consigna de la fase mientras el
horario mantiene la luz encendida. Requiere un dimmer en modo por horario. `pct` acepta un
entero de 1 a 100 o `null` para volver al nivel de la fase. Si la fase del pedido ya no
está activa, devuelve 409. El valor termina cuando las luces se apagan por horario (al día siguiente manda la fase), al
cambiar de fase o al mandar `null`. Puesto con las luces apagadas, vale para el próximo encendido. Reiniciar el máster con luz lo
conserva; si el apagado pasó con el máster caído, al volver ya terminó. Sin hora confiable espera la hora para decidirlo. El corte por
mantenimiento no lo termina. Con luz las 24 h no hay apagado: sigue hasta cambiar de fase o mandar `null`. En modo sensor queda en
pausa. `GET /state` lo publica en `light.phase_override_pct` (`null` sin nivel temporal), y `light.level_source` vale `"temporal"` cuando esa consigna gobierna.
Cada cambio guardado deja un evento `nivel-temporal` en el registro: causa = el `actor` del pedido (`web` si no trae) o
`horario` cuando lo terminó el apagado; valor = `{"phase","pct","before"}`, con `null` donde no hay nivel temporal.

## Degradé de clima y modo de Fases

`POST /cycle` con `{"end":true}` archiva el ciclo actual, vacía sus pasadas y la fecha de inicio
activa, desactiva el cambio automático y cancela la transición programada. Conserva la fase y sus
ajustes. Requiere hora válida (409); si falla el archivo devuelve 503 sin cambiar el ciclo.
`end` y `new` son excluyentes (400). La web ofrece una nota final opcional mediante `POST /note`
antes de cerrar con `end`, `new` o `phases/activate` con `new_cycle`; omitirla no impide cerrar.

- `GET /phases` incluye `advanced` (booleano persistido, false por defecto). `POST /phases`
  con sólo `{"advanced":true}` guarda el modo sin reemplazar la tabla. También se admite
  `advanced` al guardar la tabla. Al entrar en Avanzado se agrega «Flora tardía» si falta.
  El preset queda después de `flora` o al final cuando esa fase no existe.
- `duration_days` es opcional por fase (entero positivo). `day.final` y `night.final` son
  objetos opcionales y parciales, con `temp` y la humedad del inicio (`rh` o `vpd`).
  Ejemplo de franja: `{"temp":25,"vpd":1.1,"final":{"temp":23,"vpd":1.4}}`.
  En `POST /phases`, omitir `duration_days`, `final` o una clave dentro de `final` conserva su valor
  previo para esa fase. `duration_days: null` quita la duración, `final: null` borra el final de toda la
  franja y una clave `null` borra ese valor. Al cambiar de HR a VPD o viceversa, la humedad final
  anterior se descarta salvo que se envíe un final en el modo nuevo. Un campo sin final distinto
  del inicio, o una fase sin duración, usa el inicio. La importación de un respaldo restaura su tabla completa.
- `today: {"name":"vege","day":{"temp":24,"vpd":1.25},"night":{"temp":21,"rh":60}}`
  contiene los objetivos vigentes de la activa, con los derivados habituales cuando aplican.
  Lo calcula el master y el POST lo ignora. El inicio es el día 0 desde `started_on`.
  Con 0 o 24 h de luz por horario, el día cambia a medianoche. Con otras duraciones cambia al encendido
  programado. En modo sensor se toma la fecha del último encendido que detectó el master. El mismo
  escalón rige la noche siguiente. Sin hora se conserva la última referencia conocida en memoria.
  Sin fecha de inicio o referencia conocida, se usa el día 0. El último escalón es `duration_days - 1`.
  Con un día se aplica el final directamente. La fase sigue activa hasta un cambio manual o programado.
- Los valores intermedios se redondean a 0,5 °C, 0,05 kPa y 1 % HR. Editar un final o la duración
  en la activa puede guardar un `ramp_anchor` interno por campo en la sección `phases` y en el backup.
  El ancla conserva el objetivo del día de la edición. Quitar la duración o el final de un campo
  elimina el ancla correspondiente y vuelve al inicio de ese campo. Si ya no quedan días,
  el nuevo final aplica en el próximo escalón. La API de fases administra las anclas.

## Humedad de la fase: VPD o HR por franja

T y HR determinan el VPD: fijar las tres
sobredetermina. Cada franja (`day`/`night`) de una fase fija la temperatura y **una** de dos: VPD (kPa)
o HR (%). La otra es derivada y no se edita.

- Cada franja del `GET /phases` y de `POST /phases`: `{"temp":25,"vpd":1.1}` **o** `{"temp":25,"rh":65}`.
  Las dos juntas o ninguna → 400 con texto (`fase x, de día: fijá la humedad por VPD o por HR, no las dos` /
  `fase x, de día: falta la humedad: VPD o HR`). `vpd` debe ser un número en (0, 5] kPa; `rh`, un número, como antes.
- El `GET` agrega, sólo para mostrar, la otra humedad: `derived_rh` (%, a 0,1) si la franja fija VPD, o
  `derived_vpd` (kPa, a 0,01) si fija HR, calculada a la temperatura objetivo de esa franja. De día usa el offset de
  hoja de la sala; de noche, 0. Así Estado y Fases muestran la misma humedad derivada. Si la HR calculada queda
  fuera de 0-100 %, no se publica `derived_rh`. El `POST` los ignora,
  así que se puede devolver el JSON del `GET` tal cual. El modo de la franja es cuál de `vpd`/`rh` trae.
- Controladores sin objetivo propio para la fase activa: el de temperatura toma la `temp` de la franja; el de HR
  toma el `rh` **sólo si la franja está por HR**; el de VPD toma el `vpd` **sólo si la franja está por VPD**. Si no,
  quedan inactivos, sueltan sus salidas y `why` vale `phase_by_vpd` («la fase controla por VPD») o `phase_by_rh`
  («la fase controla por HR») en `GET /state` y en la causa. Los objetivos explícitos del controlador siguen ganando.
  El modo se decide franja por franja: una fase puede ir por VPD de día y por HR de noche.
- El VPD de fase se compara con el mismo VPD con el que deciden los controladores: de día, con `leaf_offset`
  distinto de 0, el de hoja.
- Fábrica: vege y flora por VPD, con el valor de los T/HR de antes redondeado a 0,1 kPa (vege 1,1 de día y 0,9 de
  noche; flora 1,6 y 1,2); secado por HR (60 %). Una config guardada, un respaldo o un `POST` con `rh` se quedan en
  HR hasta que el usuario la cambie. Los objetivos de fábrica sólo se usan si no hay una tabla de fases guardada.

## Alta con sonda

`POST /devices/probe` lleva lo mismo que `POST /devices/add` (`driver`, `host`, `port`, `id`, `label`) y prueba esa
dirección con ese protocolo: ESPHome por su stream de eventos, Shelly y Tasmota con un sondeo cuya respuesta tiene que ser
de ese protocolo. La sonda no figura en `GET /devices`, no se guarda y no toca los nombres dados de baja; vence a los
12 s. Si contesta, pasa a equipo nuevo. Repetirla en la misma dirección mientras sigue en curso no abre otra.
Con `auto_name: true` (no se escribió un nombre), el `id` y el `label` son provisorios: un ESPHome que dice su tipo en
`GET /cp/node` (`project`, por ejemplo `canopilot.potencia`) entra como `potencia1` / «Potencia 1», con el primer número
libre. Sin `project` (firmware anterior), un Clima se reconoce por sus señales y el resto conserva el nombre del alta. El
`id` final es el de `probes`. `GET /devices` trae `probes`: `[{id, driver, host, port, state, age_s}]` con `state` `probing`, `ok`, `no_response` u
`other` (contestó, pero no con ese protocolo); los resultados quedan 2 min. `POST /devices/add` sigue siendo el alta sin
contacto. `GET /devices` trae además `mdns.state`: `unknown` (el host no informó), `off`, `searching` o `done`, con
`mdns.age_s` desde la última pasada.

Con `replace: "<id>"` la sonda es «Corregir dirección» de ese equipo: el equipo sigue en su dirección mientras se prueba la
nueva y, si contesta, el master lo muda de una vez (host, puerto y `endpoint_revision`), con su ID, su nombre y sus
enlaces; la sonda nunca pasa a equipo. El tipo tiene que ser el del equipo, salvo un equipo nuevo sin enlaces. Una segunda
dirección para el mismo equipo mientras la primera sigue en prueba da 409. En `probes`, el resultado lleva `replace` y, con
`ok`, el `id` del equipo mudado. `different`: contestó un nodo que dice otro `project` que el del equipo, así que no es esa
unidad y no se muda. `error`: el equipo ya no está o no se pudo guardar; nada cambió. La ficha de un equipo confirmado cambia su IP
o puerto por esta sonda, no por `POST /devices/confirm`.

## Revisión pendiente

Restaurar un respaldo, mudar un equipo con `replace` o dar de alta un equipo nuevo donde había uno quitado (mismo ID o
dirección, lo que ofrecen `restore_outputs` y `replace_references`) deja una revisión pendiente en el master: `GET /views`
trae `revision: {kind, device?, epoch?}` con `kind` `restore`, `move` o `replace`. Se guarda con las vistas, fuera del
respaldo, y la ven todos los navegadores hasta que `POST /views` con `{"revision": null}` la cierra; la web no la escribe.

## Nombres visibles de equipos y entidades

`POST /devices/confirm` acepta `label` opcional en el equipo y en cada elemento de `links`: texto de hasta
128 bytes UTF-8. Omitirlo conserva el rótulo anterior; `""` lo borra. `GET /devices`, la configuración guardada y
los respaldos lo incluyen cuando no está vacío. Configuraciones y respaldos anteriores siguen usando sus IDs y
claves originales como fallback. El guardado habitual de la web no envía `new_id` ni reconstruye claves existentes.
Cambiar un rótulo no cambia `id`, `entity`, `key`, el `name` anunciado por mDNS, referencias ni claves históricas.

`POST /devices/confirm` acepta `protection` (booleano) en cada elemento de `links`: la tilde «Protección del compresor».
Sólo cuenta en una salida con rol `deshumidificador` o `aire`; con otro rol vuelve a `true`. Vale `true` de fábrica
y en configuraciones y respaldos anteriores; omitirlo en un confirm conserva el valor anterior. `GET /devices`, la configuración guardada y los respaldos lo incluyen sólo cuando es `false`. Otro tipo de valor
es 400. Con `true`, un compresor no prende hasta 180 s después de su último apagado: con «piso apagado» publicado por el
nodo espera a verlo; sin guarda en el nodo lo retiene el master (un `POST /manual` con `on: true` responde 409 con el
motivo mientras tanto). Con `false` el master no retiene nada, un ajuste de «piso apagado» por debajo de 180 s se acepta y a
un nodo con «piso apagado» se le pide 0.
El master escribe «piso apagado» sólo al cambiar el rol o la tilde, y sólo si el nodo tiene otro valor; conciliar,
reconectar y recibir reportes no lo escriben. `GET /devices` trae `protection_updates`: una fila por salida con
`entity`, `output`, `value` (lo requerido), `read` (lo leído, o `null`) y `state`. `pending` espera el eco; a los 30 s
sin eco el master lo lee con un GET al nodo, sin escribir, y queda `failed` hasta leer el valor pedido. `differs`:
la salida está bloqueada sin pedido en curso y se aplica con `POST /devices/setting`, que no reescribe un piso igual.
Los nombres de puntos de sensores siguen en `POST /point-name`; no se migran a `label`.

## Roles que admite cada entidad

`GET /devices` agrega `admitted_roles` en cada equipo. No se guarda y no entra en el respaldo: es la política de
`POST /devices/confirm` calculada al responder, salvo `co2` en `switch/Valvula CO2`: confirmar ese rol sigue
aceptándolo y la lista no lo publica. Cada clave es una entidad vista o ya enlazada. El valor es un objeto
con listas de roles en el orden del catálogo. La web ofrece «Sólo manual y reglas» aparte.

```json
"admitted_roles": {
  "sensor/Luz clima_bh1750_23": {"": ["luz_sensor"], "/lux": ["luz_sensor"]},
  "sensor/Luz lateral": {"": [], "/lux": ["luz_sensor"]},
  "binary_sensor/Contador": {"": ["puerta", "falla", "flujo"]},
  "switch/Salida 1": {"potencia": ["luz", "deshumidificador", "humidificador", "calefactor", "extractor", "ventilador", "otro"]},
  "switch/Valvula CO2": {"potencia": ["co2_valvula"]},
  "switch/Lámparas": {"potencia": []}
}
```

- En una salida la clave de familia es `potencia` o `riego`. Si el firmware (`canopilot.potencia` / `canopilot.riego`) o, sin firmware, el `kind` ya confirmado fija la familia, se publica sólo esa clave. Si no hay familia, se publican las dos: quien confirma elige. En una señal la clave es `""`: el rol no depende de la familia.
- Las salidas usan el catálogo de `known_output_role`, filtrado con las mismas reglas de entidad, familia y pulso que al confirmar. La excepción es `switch/Valvula CO2`: no publica `co2`. `switch/Lámparas` de un Potencia queda en lista vacía. `switch/Luces` y `light/` admiten `luz` y `otro`.
- Las señales usan `sensor_role_allowed`. Un binario admite `puerta`, `falla` y `flujo` aunque el nombre no diga flujo. La lista `""` se calcula con la clave guardada o la de descubrimiento de Clima. La lista opcional `"/lux"` indica qué roles dependen de que la clave enviada termine en `/lux`. Para una clave en edición, quitá esos roles de la lista base y agregalos si la clave cumple la condición. Con unidad observada `lx` o `lux`, `luz_sensor` entra con cualquier clave. Sin unidad, depende de `/lux`. La unidad Zigbee del expose pisa la observada.
- `aire` maneja el aire por IR con modo y consigna: sólo entra en `switch/Aire` (el nodo Aire), en un `climate/` de un equipo ESPHome o en el `IRHVAC` de un Tasmota IR. En un relé, un enchufe, un Shelly o un switch genérico confirmar responde 400. Uno guardado de antes sigue en `links`, pero no entra en los roles de la sala: el control no lo usa y la tarjeta del equipo avisa.
- `role_reasons` (junto a `admitted_roles`, sólo si hay algo que decir): `{"<entidad>": {"<rol>": "<motivo>"}}`, por qué no se puede elegir ese rol ahí. `co2_valvula` → `co2_sensor` (no hay un sensor `<punto>/co2` confirmado). Lo que el enlace ya tiene no se traba. La web lo muestra sin recalcularlo.
- Un rol ya guardado que no está en la lista sigue en `links` y la web lo muestra. Volver a guardar un rol de salida desconocido (no está en el catálogo y confirmar no lo rechaza) sigue aceptándose.
- `switch/Valvula CO2` lista `co2_valvula` aunque falte el ajuste «CO2 tope por hora». Confirmar `co2` o `co2_valvula` sin el ajuste sigue en 400. Con el ajuste, confirmar `co2` por la API sigue en 200. La web deshabilita la opción `co2_valvula` de la válvula cuando falta ese ajuste o `role_reasons` dice `co2_sensor`. Un `co2` guardado se reabre como `co2_valvula`. Para `switch/Salida N` de un Potencia, el rol de CO₂ publicado es `co2_valvula` cuando «Salida N max prendido» está entre 1 y 60 s. Confirmarlo ahí exige apagado sin dueño. Asignar `co2` o `co2_valvula` por primera vez exige un sensor `<punto>/co2`.
- **Válvula con puerto.** Si el Potencia publica el `select` «Puerto de la válvula CO2» y entre sus opciones está `CHN`, `co2_valvula` también se admite en `switch/Salida N` sin «Salida N max prendido»: las protecciones son las de `switch/Valvula CO2`. El master pide ese puerto al nodo cada 60 s hasta verlo. Mientras el nodo no lo confirma (o falta el dato del puerto), la salida no abre: `POST /manual` con `on: true` responde 409 «falta que el nodo confirme el borne de la válvula», y cerrar sale por `switch/Valvula CO2`, que cierra la válvula en el borne donde está. Con el puerto confirmado, ON, OFF y estado van por `switch/Valvula CO2`.
- `GET /devices` trae `co2_valve_hour_s` en el Potencia que publica «CO2 valvula ultima hora»: segundos que la válvula estuvo abierta en la última hora. Vale `null` si la lectura no es válida o tiene más de 3 min.
  Con el ajuste del nodo «CO2 tope por hora» publicado y la lectura vigente, trae también `co2_valve_left_s`: lo que queda de la dosis de la hora
  (tope menos usado, mínimo 0). Al llegar al tope (el nodo cierra la válvula solo) sale UN aviso por episodio, clave `co2-tope-hora:<equipo>`,
  «Tope de CO₂ por hora alcanzado (N s)»; termina cuando lo usado baja de la mitad del tope. Sólo avisa: no cambia ninguna orden.
- `GET /devices` trae `impediment` en cada elemento de `links`: por qué el master no prendería esa función; sin impedimento no viaja. Sólo en un equipo confirmado y en un enlace con rol. Valores: `absent` (con el inventario completo, el nodo no publica esa salida), `valve_port` (el nodo no confirmó el borne de la válvula), `protection` (falta que el nodo confirme la protección del compresor) `co2_sensor` (no hay un sensor `<punto>/co2` en la sala) y `aire_place` (una función Aire guardada fuera de un equipo Aire por IR, de antes de la regla: el control no la usa, no lleva bloqueo de compresor y tiene prioridad sobre los demás; la tarjeta lo dice una sola vez, en su aviso, no en la lista de impedimentos). La web lo muestra como impedimento sin recalcularlo; lo demás es aviso. No se guarda.
- `warning` (aditivo, en `links`): un aviso del master sobre ese enlace. Hoy `no_power_relay`: una luz regulable (DIM) de una sala sin relé de alimentación de luces (sin alimentación: `light.power.key` en null). Sin aviso no viaja. La web lo muestra tal cual, sin deducirlo.
- El control no usa este campo. Sigue usando `efectos` de `GET /limits`.

## Guardián del CO₂

`GET /state` agrega `co2_guard`:

```json
{"co2_guard": {"blocks": [{"kind": "sube_cerrada", "text": "CO2 bloqueado: sube con la válvula cerrada. …"}],
               "weak": false, "max_ppm": 2000, "rise_ppm_min": 30, "ppm": 850, "reading_block": ""}}
```

- `blocks`: los bloqueos vigentes (`alto`, `sube_cerrada`, `congelado`, `erratico`, `puerta`, `puerta_sin_lectura`), con el texto que muestra la web.
  Vacío si el gas está libre. Se sueltan solos; no hay ruta para soltarlos a mano.
- `weak`: el CO₂ no sube con los pulsos hace 1 h: ni 20 ppm, o ni 100 si está a más de 150 ppm bajo su objetivo; o, sin
  esperar la hora, está bajo 400 ppm con luz, la puerta cerrada, un pulso en los últimos 20 min y sin subir entre dos ventanas de 5 min
  (o de dos esperas de mezcla, si son más largas): menos que el ritmo de 100 ppm por hora. Ya avisado, sigue hasta los 420 ppm
  mientras haya luz, la puerta cerrada y pulsos. Sólo avisa: no bloquea.
- `max_ppm` y `rise_ppm_min`: los ajustes vigentes.
- `ppm`: la lectura de CO2 con la que se decide el gas (`null` sin lectura). Sale de la fuente del primer ambiente de
  CO₂, esté habilitado o no, o, sin ambiente de CO₂, del sensor `<equipo>/<slot>/co2` que más marca.
- `reading_block`: por qué esa lectura no deja abrir el gas, ni en automático ni en manual: `sin sensor de CO2`,
  `sin lectura de CO2` o `CO2 en el tope de 2000 ppm`. Vacío si la deja. La web deshabilita el ON manual con este texto.

Los ajustes van en `POST /settings`: `co2_max_ppm` (entero, 500-5000, de fábrica 2000), `co2_rise_ppm_min` (entero,
5-500, de fábrica 30) y `co2_door_min` (entero, 0-60, de fábrica 0 = apagado: minutos con la puerta de una sala abierta que cortan el gas; sin rol `puerta` nunca corta. Es un corte buscado: se ve en `blocks` y en la portada, pero no levanta aviso. Con el corte prendido, una puerta que no informa (su equipo sin señal, el sensor en unknown o sin ninguna lectura desde el arranque) también corta, como `puerta_sin_lectura`, y se suelta cuando vuelve a informar; tampoco levanta aviso propio, porque ya avisan «Sin señal» o «Sin lectura»). Fuera de rango o no entero: 400 sin tocar nada. El tope se puede bajar, nunca subir: un valor de
2001 a 5000 queda en 2000, que es el tope duro de inyección.

`light_night_min` (entero, 0-240, de fábrica 10; 0 = sin aviso) es el tiempo seguido de luz en la noche programada antes de
avisar de luz en la noche (clave `luz-noche`). Sale en `GET /settings` y se guarda con `POST /settings`.

`room_down_min` (entero, 0-10, de fábrica 0 = sin este aviso; con 2 sale a los 2 min) es la ventana del aviso «Se cayó la sala» (clave
`sala-caida`): si callan juntos todos los equipos que hablaban (3 o más, con su última voz dentro de la ventana) sale UN
aviso con cuántos y desde qué hora, y los avisos sueltos de esos equipos («sin señal», «sin lectura») no van a Telegram: siguen en la lista y en el
historial. Al volver sale UN «Volvió la sala tras N min»; el equipo que no vuelve en 5 min recupera su aviso propio. Si lo
que estuvo parado fue el tick del master, por esa ventana o más, sale «El master estuvo sin atender N min» (clave `master-parado`)
sin «volvió», y los equipos tienen 5 min para volver a hablar antes de avisar. Fuera de rango: 400 sin tocar nada.

`lamp_drop_pct` (entero, 0 o 5-90, de fábrica 0 = sin aviso) es el aviso «Lámpara caída» (clave `lampara-caida`): con las luces
prendidas, fuera de la rampa y con la orden a las luces sin cambios, avisa si la luz medida baja ese porcentaje o más contra la mediana
de su propio valor normal en TODOS los sensores de luz por más de 10 min. Hacen falta al menos dos sensores de luz con lectura vigente; un sensor
mudo o un solo sensor que baja no avisa. Si cambia la orden a las luces se reinicia la referencia. Sólo avisa. Fuera de rango: 400 sin tocar nada.

`duty_high_pct` (entero, 0 o 50-100, de fábrica 90; 0 = sin aviso): una vez por día, pasada la medianoche local, avisa
de cada salida de deshumidificador, humidificador, extractor o calefactor que estuvo prendida ayer ese porcentaje
del día o más (clave `a-tope:<salida>`; se borra a la medianoche siguiente). El día cuenta entero: lo que el master no
vio (reinicio, sin hora) cuenta como apagado, así que un reinicio puede costar el aviso de ese día, nunca agregar uno de
más. Un equipo con los avisos en pausa no avisa. Fuera de rango: 400 sin tocar nada.

Sin un sensor de CO₂ en la sala (una entidad de sensor con clave `<equipo>/<slot>/co2`), `POST /devices/confirm` no asigna el
rol `co2_valvula` (ni `co2`) y `POST /controllers` no arma un ambiente de CO₂ con una salida que lo suba: 400 con el
motivo. Lo que ya estaba armado se puede volver a guardar. En un equipo confirmado, darle ese rol a una `switch/Salida N`
en NC da 409: la válvula va en NA.

Sensores de CO₂ del Clima: `<equipo>/<slot>/co2` sale de SCD4x (`scd4x_62`, I²C 0x62), SCD30 (`scd30_61`, I²C 0x61), MH-Z19 (`mhz19_uart`) o S8 (`s8_uart`, UART). Temperatura y presión del BMP280 (`bmp280_76` y `bmp280_77`, I²C 0x76/0x77) son slots del mismo equipo `<equipo>/`.

Cada bloqueo y cada desbloqueo deja un evento en el registro (`co2-bloqueo` / `co2-desbloqueo`, valor = el tipo) y un
aviso por Telegram; mientras dura, el aviso se repite con el intervalo de Avisos (de fábrica 0: sale una sola vez).

## Consigna del aire

La página Aire maneja un solo aire por IR, con su propio termostato. Puede ser el nodo Aire (`switch/Aire` y
`number/Consigna`), un `climate/` de ESPHome (`climate_ir`) o el `IRHVAC` de un Tasmota IR. Si hay varios, manda el nodo,
después el `climate/`, después el `IRHVAC`, y un aviso nombra los que quedan sin control. Un `climate/` o un `IRHVAC` prende
siempre en frío y recibe modo y consigna en la misma orden. En la página Aire,
`phase` (Dinámico) ajusta la consigna al objetivo de la fase mirando el canopy, `fixed` (Fijo) usa la fija de día y
noche y `manual` deja la consigna al usuario en la rutina. Los tres modos reenvían ON cada 30 min y evalúan la
emergencia y la alarma.
El Aire nuevo espera la confirmación del equipo antes de aplicar el control y lo pausa mientras busca protocolos.

`GET /state` agrega `aire`:

```json
{"aire": {"enabled": true, "mode": "phase", "idle": "", "output": "cp-aire/aire", "device": "cp-aire", "setpoint": 25, "target": 27,
          "temp": 26.8, "mean": 26.9, "franja": "dia", "why": "control", "text": "Canopy 27,8 °C de media en 15 min …",
          "emergency": false, "alarm": false, "door_open": false, "best_day": 25, "best_night": null, "fixed": null,
          "min_c": 20, "max_c": 27, "outlet_c": 18.5, "next_step_s": 840, "points": ["clima1/sht3x_44", "clima2/sht3x_44"]}}
```

- `idle`: por qué el master no la maneja, vacío si la maneja. `apagado`: antes del primer tick. `sin_aire`: ninguna salida
  con rol `aire` es el nodo Aire, un `climate/` o un `IRHVAC`. `apagar_sin_dueno`: la sala apagaría el ON de la salida, que no tiene dueño. Para el aire que maneja el master
  la casilla «Apagar si queda prendida sin dueño» no aplica, esté tildada o no. `sin_configurar`: falta guardar el equipo.
  `buscando`: el nodo está buscando. `apagado_forzado`: la salida tiene un OFF manual. `sin_respuesta`: Dinámico mantiene
  la consigna porque el canopy no baja. `sin_canopy`: Dinámico volvió a la mejor conocida o conservó la actual tras perder
  el dato. `sin_contacto`: el master no llega a su nodo (señal floja o nodo colgado). El aire mantiene la última consigna;
  si no vuelve solo, reinicialo.
- `setpoint`: la consigna que reporta el nodo o el `climate/`; en un `IRHVAC`, la última que se le mandó. `target`: la temperatura de la fase en la franja (`franja`: `dia` con
  las luces prendidas, `noche` con las luces apagadas). `temp`: la media del canopy ahora. `mean`: la media de la
  ventana de control sin la puerta abierta, `null` sin datos suficientes.
- `outlet_c`: temperatura de rejilla del `sensor/Salida del aire` del nodo Aire. La clave se omite si el sensor no
  reporta un valor válido y vigente.
- `why`: qué dejó la consigna como está: `control`, `franja` (al cambiar de franja: la mejor conocida, o la actual corrida lo que cambió el objetivo), `fija`,
  `limite`, `emergencia`, `fin_emergencia`, `sin_respuesta` o `sin_canopy`; con `vpd_care`, también `vpd_bajo` (no la
  subió) y `vpd_alto` (no la bajó). Vacío si el master todavía no la tocó.
  `text`: la última decisión o el aviso activo.
- `best_day` y `best_night`: la última consigna que dejó el canopy en banda en cada franja. No se guardan: tras un
  reinicio se vuelven a aprender, y la consigna sigue siendo la que el nodo tiene guardada.
- `fixed`: la consigna fija de la franja activa, o `null`. `next_step_s`: segundos hasta la próxima revisión del
  control, 0 si no corre.
- `points`: los puntos que forman la media.
- `equipment` identifica el equipo (`device`), por dónde le llega la orden (`via`: `nodo`, `climate` o `irhvac`), si tiene
  `assistant` y si está `configured`. En el nodo, tras guardar incluye `protocol`, `type` y, con hora válida, `tested_at`
  (segundos UTC). Un `climate/` no tiene asistente, viene `configured`, con `assumed:true` (el split no contesta: el
  estado es el último que se le mandó) y con `min_c`, `max_c` y `step_c` de su consigna. En Manual, la página Aire le
  manda modo (`cool` o `heat`) y consigna por `POST /manual`; al salir de Manual lo suelta con `POST /auto`. Un `IRHVAC`
  es igual, con la marca: viene `configured` sólo con la marca guardada (`vendor`); sin ella no se le manda nada. Sin
  límites del equipo, la consigna va de 18 a 28 °C de a 1.

`POST /aire/equipment` guarda la confirmación humana. Mandá `device`, `protocol`, `type` y `tested:true` después
de ver que el equipo respondió a Probar. Si el nodo está buscando o todavía no informó ese protocolo y tipo, devuelve
409. Usá `/devices/setting` para las opciones y botones del nodo.

Para un `IRHVAC`, `POST /aire/equipment` guarda la marca: `{"device":"tasmota1","protocol":"MIDEA"}`, sin `type` ni
`tested`. `protocol` es una de `GET /aire/vendors` (`{"vendors":["AIRTON", …]}`, la lista de IRremoteESP8266); otra
devuelve 400. La orden sale como `IRHVAC {"Vendor":…,"Power":"On","Mode":"Cool","FanSpeed":"Auto","Temp":…}`.

Los ajustes van en `POST /settings`, en el objeto `aire`. Cada campo presente pisa el actual y uno ausente lo conserva:

| Campo | Rango | De fábrica | Qué hace |
|---|---|---|---|
| `mode` | `phase`, `fixed`, `manual` | `manual` | Dinámico, Fijo o Manual. |
| `enabled` | bool | `false` | Compatibilidad con la configuración anterior. `false` selecciona Manual. |
| `band_c` | 0.1-2 | 0.4 | Banda ± alrededor del objetivo. |
| `step_min` | 5-240, entero | 30 | Cada cuánto puede mover la consigna. |
| `window_min` | 2-60, entero, no más que `step_min` | 15 | Media de los últimos N min sin la puerta (rol `puerta`) abierta. Pide dato en el 60 % de esos minutos. |
| `franja_settle_min` | 0-240, entero | 30 | Espera tras cada cambio de franja (también al observar la primera). Sólo aprende y reprueba con toda la ventana de media posterior a la espera; el control, la emergencia y el retorno a la mejor consigna siguen activos. 0 conserva el aprendizaje anterior. |
| `step_max_c` | 1-5 | 2 | Paso máximo: mueve el error redondeado, como mínimo 1 °C. |
| `min_c` | 17 a `max_c` − 1 | 20 | Piso de rutina en Dinámico. Se respeta el paso del equipo redondeando el piso hacia arriba. |
| `max_c` | 18-30 | 27 | Tope de rutina en Dinámico. Si un respaldo anterior tenía un tope menor de 21 y carece de `min_c`, se carga un piso 1 °C debajo del tope. |
| `no_response_min` | 1-240, entero | 90 | Ventana que usa Dinámico para verificar si baja el canopy. |
| `fixed_day_c`, `fixed_night_c` | Rango y paso de `number/Consigna` en Fijo | `null` | Fijo requiere ambas. Sin datos del nodo usa 18-28 °C de a 1. La configuración anterior admite 17-30 y `null` para dejar esa franja al control. |
| `vpd_care` | bool | `false` | Cuidar el VPD, en Dinámico. Ver abajo. |
| `healthy_c` | 0.5-3, más que `band_c` con `vpd_care` | 1 | Banda sana ± alrededor del objetivo donde manda el VPD. |
| `emergency_c` | 25-40 | 30 | Emergencia: la media sostenida en esto o más… |
| `emergency_min` | 1-60, entero | 10 | …durante estos minutos, con dato en el 80 % de ellos. |
| `alarm_c` | más que `emergency_c`, hasta 45 | 32 | Alarma. |
| `points` | hasta 16 puntos | `[]` | Puntos del canopy; vacío = los de temperatura de los nodos Clima (`cp-clima*`). |

Fuera de rango, con la ventana más larga que el paso, con la alarma no más alta que la emergencia o, con `vpd_care`,
con la banda sana no más ancha que `band_c`: 400 sin tocar nada.

**Canopy.** Los tres modos descartan lecturas fuera de 5-45 °C y saltos mayores de 3 °C respecto de la última
lectura aceptada del punto en hasta un minuto. Con tres puntos válidos o más, se quita el mayor desvío si supera
3 °C respecto de la mediana de los otros y se vuelve a evaluar. Se avisa qué puntos quedaron afuera con
`aire:canopy_atipico`. Si Dinámico pasa 30 min sin dato, vuelve a la mejor consigna conocida de la franja o
conserva la actual y activa `aire:sin_canopy`.

**Cuidar el VPD.** Con `vpd_care` y la media del canopy a no más de `healthy_c` del objetivo, Dinámico no sube la
consigna si el VPD medio está debajo de su banda y hubo un deshumidificador prendido el 90 % de la ventana o más, ni la
baja si el VPD medio está arriba de su banda y estuvieron apagados ese mismo tiempo. Vale también para el salto al
cambiar de franja. Si el deshumidificador cicló en la última hora, la media de temperatura y VPD abarca ciclos enteros,
de prendido a prendido, hasta cubrir `window_min` (60 min como mucho), sin pasar la última consigna ni el cambio de
franja. El VPD, su objetivo y su banda son los del controlador de VPD que está gobernando; los deshumidificadores, las
salidas con rol `deshumidificador`. El rato en que no se sabe su estado cuenta en contra. Si falta alguno de esos datos
o la hora real, controla como sin la opción.

**Falta de respuesta.** Si Dinámico llega al piso o la consigna reportada bajó al menos 3 °C durante
`no_response_min` y la media del canopy sigue arriba del objetivo más margen sin bajar al menos 0,3 °C, mantiene
la consigna y activa `aire:sin_respuesta`. Retoma cuando la media baja al menos 0,3 °C desde que se activó el aviso
o cambia la franja. Con la consigna ya en el piso, el aviso da la consigna, la media y el objetivo. Tras una baja de
3 °C o más dice la causa: si hay lectura de rejilla, 6 °C o más por debajo del canopy indica enfriamiento insuficiente y
menos de 3 °C indica falta de enfriamiento. Entre ambos márgenes o sin lectura, el aviso plantea las dos causas.

**Emergencia.** Con la media de `emergency_min` en `emergency_c` o más, el master pide `select/Modo` = `Frío` si el
nodo ofrece ese ajuste, manda la consigna mínima y reenvía ON. Sale el aviso `aire:emergencia`. Durante la emergencia
reafirma el modo y la consigna si cambian. Si el nodo reporta OFF, reenvía ON cada minuto. Al bajar de `emergency_c` − 0.5,
se cierra el aviso, el modo queda en Frío y vuelve la consigna fija, la previa en Manual o la previa menos 1 °C en
Dinámico, dentro de sus límites de rutina. Con la media en `alarm_c` o más sale `aire:alarma`, que se cierra medio grado abajo.

**Forzar apagado.** `POST /manual` con la salida del nodo Aire, `on:false` y sin plazo guarda `aire.forced_off:true`
y reaplica el OFF al reiniciar. Si el nodo está buscando, encola `button/Cancelar` antes del OFF. Mientras dure,
pausa el control y la emergencia. `POST /auto` con esa salida borra el flag y suelta el OFF. `GET /settings` muestra
`aire.forced_off` (`false` de fábrica). Para cambiarlo se usan `/manual` y `/auto`. `/devices/setting` responde 409 a
Buscar y a las pruebas que encienden mientras el flag está activo.

Cada orden deja un evento `aire-consigna` en el registro: valor = la consigna mandada, causa = `<why>: <text>`. También
cuando `vpd_care` empieza a retenerla. Un manual
o una regla que tiene el aire apagado no recibe el ON.

## Historial de acciones

Ring de las últimas 256 acciones enviadas desde este arranque, disponible incluso sin SD.
El CSV diario conserva la historia persistente. Son órdenes enviadas, no confirmaciones físicas;
estados informados y órdenes rechazadas no incrementan los conteos. Un reenvío `on` sin `off`
intermedio tampoco cuenta otro encendido. Los conteos cubren la ventana retenida filtrada,
independientemente de `limit`, no el total histórico del equipo.

Cada `POST /manual`, `/manual/extend` y `/auto` aceptado deja además un evento `manual` en el registro, salga o no una
orden (la salida puede ya estar así): causa = el `actor` del pedido (`web` si no trae), valor =
`{"output","op","minutes"}` con `op` `on`, `off`, `extend` o `auto`, `minutes` `null` sin plazo, y `level`, `mode`
y `temp` si vinieron.

`GET /history?limit=100&key=p%2Fout&since=1790700000`:

```json
{"actions":[{"id":"p/out","value":"on","cause":"manual","epoch":1790700010,
"local":"2026-09-29 12:20:10","start":true}],"starts":{"p/out":1},"capacity":256}
```

Orden más nuevo primero. `key` y `since` opcionales (epoch inclusivo); `limit` entero 1..256,
default 100. Sin hora, `epoch` y `local` null; esas acciones no entran en un filtro `since`.
Sin acciones: `{"actions":[],"starts":{},"capacity":256}`.
400 por limit fuera de rango o números inválidos; sin key coincidente devuelve lista vacía.

## Alertas

`GET /alerts`:

```json
{"active":[{"key":"sin-senal:clima1","text":"clima1 sin señal",
"epoch":1790700000,"age_s":60}],
"history":[{"key":"sin-senal:clima1","text":"clima1 sin señal",
"epoch":1790700000,"active":true}],"capacity":128}
```

Historial más nuevo primero, 128 eventos en RAM desde este arranque; incluye activación,
repetición efectiva y resolución (`active:false`). `epoch:null` si no había hora al registrar.
Sin alertas: arrays vacíos. Con `?history=0` no trae `history` (Ajustes lo pide así: sólo muestra vigilancia y
controles); cualquier otro valor lo trae. Sin errores propios.

Cada aviso activo que salió por Telegram trae `delivery`: `{"ok":true,"epoch":1790700005}` si Telegram lo recibió (con la
hora) o `{"ok":false}` si el envío falló (se reintenta solo). Mientras espera la respuesta, o si no salió por Telegram, no
hay `delivery`.

Aditivos: `watch` y `notify`. `watch` dice qué vigila cada aviso ahora, `[{"id":"temp_high","state":"on"}]`:
están todos los avisos que evalúa el master. `id` es `temp_high`, `temp_low`, `rh_high`, `light_night`, `door` o `fault`
(estos dos, sólo con un sensor de su rol), `duty_high` (con una salida de las que vigila `duty_high_pct`), `temp_relative`, `rh_relative` o `co2_relative` (con un control encendido de
esa variable), y los que no tienen ajuste: `no_reading` (con sensores), `pairs` (con un punto de mismo aire),
`manual_long` (con salidas), `co2_no_rise` (con gas que cuidar), `device_silent` y `room_down` (con un equipo confirmado), `lamp_drop` (`no_source` con menos de dos sensores de luz vigentes) y `failures`
(fallas de riego, aire y órdenes; siempre). `state` es `on` (configurado y con lectura vigente), `no_source`
(configurado, sin nada que leer), `unavailable` (configurado, pero ahora no se puede evaluar) u `off` (apagado en Avisos).
Con `unavailable`, `reason` dice por qué: `no_clock` (sin hora), `light_mode` (las luces no van por horario) o
`no_night` (la fase no tiene noche); `light_night` y, sin hora, `duty_high`. Lo deciden las mismas fuentes que usa cada evaluador.
`notify` dice adónde salen: `{"telegram":false,"failed":false,"local_only":[]}`; `failed` es que el último envío a
Telegram falló; `local_only`, los controles de `controls` cuyas acciones quedan sólo en el registro, sin Telegram (hoy
`door_cut`).

Aditivo: `controls`, los controles que intervienen sobre salidas, `[{"id":"co2_guard","armed":true,"outputs":["gas1/valvula"],"last":null}]`.
`id` es `co2_guard` (guardia de CO₂; se lista si hay gas que cuidar) o `door_cut` (corte por puerta; además, con minutos
o con un sensor de puerta). `armed`: configurado y con lectura vigente. `outputs`: las salidas de gas sobre las que actúa.
`last`: su última acción desde que arrancó el master, `{"action":"block"|"release","cause":"alto","age_s":300}`, o
`null`. `cause` es `alto`, `sube_cerrada`, `congelado`, `erratico`, `puerta` o `puerta_sin_lectura`. Vive en RAM y no
sobrevive a un reinicio.

Claves: `sin-senal:<equipo>`, `sin-dato:<controlador>`, `sin-flujo:<salida>`,
`no-enviada:<salida>`, `manual-largo:<salida>`, `manual-perdido:<salida>`, `manual-sin-guardar`, `lamparas-no-prenden` (su nodo se reinició, contestó 200 al ON y
a los 10 min siguen apagadas; no se reenvía), `luz-apagada` (la alimentación lleva 10 min apagada en horario de luz
sin que nadie lo pidiera; no se reenvía), `luz-mantenimiento` (la alimentación se cortó en el equipo y la luz
espera a «Reanudar alimentación»). La condición resuelta quita el aviso activo;
un fallo de envío se resuelve cuando otra orden a esa salida puede enviarse.
Manual largo: más de 12 h, prendido o apagado, se limpia al soltar o vencer el manual.
Los avisos de reglas son puntuales (activación y resolución inmediata en el historial).
Telegram repite un aviso activo con el intervalo de Avisos (`alert_repeat_min`, 0-120; de fábrica 0 = una sola vez) y
no vuelve a mandar la misma clave antes de 10 min; esta API no depende de Telegram.

### Telegram: buscar el chat

Para configurar Telegram sin abrir la URL de `getUpdates`: pegás el token, le escribís al bot y el master busca el chat.

- `POST /cp/api/telegram/buscar` `{"token":"123456789:AA…"}`: guarda el token en memoria (no en la configuración) y pide a
  Telegram los diez últimos mensajes al bot. Sin `token` (o `"***"`) busca con el guardado. 400 con `"campo":"telegram_token"`
  si falta o no tiene la forma de los de @BotFather (números, dos puntos y 30 a 64 letras, números, `-` o `_`).
- `GET /cp/api/telegram` suma `busqueda`: `{"estado":"nada|buscando|listo|error","error":"token|webhook|sin_mensajes|sin_conexion|telegram",
  "detalle":"…","chats":[{"id":"-1002233","nombre":"Sala 1","tipo":"supergroup"}]}`. `token` es un token que Telegram
  rechaza (401 o 404); `webhook`, un bot con webhook (409), donde `getUpdates` no anda; `sin_mensajes`, nadie le escribió
  todavía; `sin_conexion`, sin respuesta en 20 s. Nunca trae el token.
- `POST /cp/api/telegram/webhook` `{}`: borra el webhook del bot (`deleteWebhook`) y vuelve a buscar. Sólo a pedido: si otra
  app usa ese webhook, deja de recibir mensajes.
- `POST /cp/api/telegram/elegir` `{"chat":"-1002233"}`: guarda el token y ese chat, que tiene que haber salido en la
  búsqueda (si no, 400 con `"campo":"telegram_chat"`), y manda el aviso de prueba, como `POST /cp/api/telegram/test`.

El token no va al log: el pedido se anota como `telegram /bot***/getUpdates`.

Los errores de validación pueden traer `"campo"`, la clave del dato que falló (por ejemplo, `"alert_repeat_min"` en
`POST /cp/api/settings`): la web abre su plegable y le da el foco.

## Notas

`POST /cp/api/note` con `{"text":"...","actor":"web"}` (texto de 1 a 512 bytes; `actor` opcional, por defecto `web`).
Escribe un evento `note` en el CSV del día (el registro completo) y suma la nota a la lista corta del almacén
(sección `notas`, las últimas 50). Sin almacenamiento de datos, o con filas que todavía esperan al disco, responde 503 y
no guarda nada. Si el disco falla justo con ésta, espera en memoria y responde 200.

`GET /cp/api/notes`: esa lista, más nueva primero.

```json
{"notes":[{"epoch":1790700000,"text":"pH OK","actor":"web","phase":"vege",
"phase_day":12,"cycle_day":40}],"capacity":50}
```

`phase`, `phase_day` y `cycle_day` son los del momento de escribirla (día 1 = el de inicio, como `phase_progress` y
`cycle` de `state`); `null` sin fecha de inicio. `epoch:null` si no había hora: no se inventa una.

## Ping

`GET /ping` es público en PC y ESP32 y contesta `{"ok":true}`. En el master de PC no toma el mutex del tick: dice que el
proceso está vivo y agrega `tick_age_ms`, los milisegundos desde que terminó el último tick. Un tick que tarda (el
disco, la PC compilando) no demora el ping; el supervisor (`tools/pc-master/correr.ps1`) mata el master sólo si
`tick_age_ms` pasa de `-TickMaxS` (de fábrica 120 s) o si el ping no contesta 1 min. `atraso_ms` dice cuánto va
detrás de la hora el master: con ticks lentos `tick_age_ms` vuelve a cero en cada uno y `atraso_ms` sigue subiendo;
lo normal es menos de 2 s, y el supervisor no lo usa. En ESP32 el ping pasa por
la cola de la API. Si los ticks se atrasan, el master de PC se pone al día soltando el
mutex cada 100 ms, así que el resto de la API también contesta, más lento. `sim/test_ping.sh` lo prueba con ticks de 3 s.

## Diagnóstico de equipos

`GET /devices` conserva la lista y agrega por equipo:

```json
{"devices":[{"id":"clima1","host":"192.168.1.150","ip":"192.168.1.150",
"last_seen_epoch":1790700000,"last_seen_age_s":12,"rssi_dbm":-67,"rssi_age_s":12}]}
```

Ejemplo parcial; siguen presentes driver, port, links, seen y demás campos anteriores.
`ip` es la IPv4 conocida; null si el host configurado es un nombre, que permanece en `host`.
Último contacto: descubrimiento, SSE o respuesta HTTP exitosa. Edad null si todavía no hubo contacto;
epoch null si no había hora (mDNS no lleva reloj de pared). RSSI en dBm, null cuando falta,
es inválido o tiene más de 180 s. Edad RSSI null si nunca hubo una muestra.

Reconocer `WiFi senal` de la receta común (también `WiFi señal`, `WiFi Signal`,
`WiFi RSSI` y el id legado `sensor-wifi_senal`). Al llegar en un equipo confirmado,
agregar automáticamente el link a `<id>/rssi` si no está enlazado y la clave está libre.
Conservar enlaces WiFi elegidos por el usuario. Equipos nuevos muestran diagnóstico pero no
publican señales de la sala. El link automático se persiste; valores y último contacto no.
`GET /state`, `/data?key=clima1%2Frssi` y CSV reciben la señal como los otros sensores.
Sin parámetros ni errores nuevos.

`Prendido` y `sensor/Salida del aire` (el Aire con sonda) se enlazan solos igual, a `<id>/uptime` y `<id>/salida_aire`, y
llegan al CSV y al gráfico. La Salida del aire se enlaza con la primera lectura válida; los 85 °C de arranque y lo
que cae fuera de -55..125 °C entran como sin dato.

### Reinicios de un nodo

El paquete común de los nodos (`recipes/packages/cp-node-base.yaml`) publica `Prendido` (uptime en segundos, cada
60 s), `Motivo reinicio` (text_sensor del componente `debug`) y `Temperatura chip`, los tres como diagnóstico.
`GET /devices` agrega por equipo:

```json
{"uptime_s": 7325, "chip_temp_c": 51.5, "reset_reason": "Brownout Reset", "restarts_hour": 1,
 "restarts": [{"epoch": 1790700000, "age_s": 7325, "reason": "Brownout Reset"}]}
```

- `uptime_s`: cuánto lleva prendido, estimado desde la última lectura; `null` sin lectura o con más de 180 s.
- `chip_temp_c`: la temperatura del chip, `null` igual que arriba. `reset_reason`: el último motivo que mostró.
- `restarts`: los últimos 20 reinicios que vio el master, de viejo a nuevo. `epoch` es cuándo arrancó (la hora del
  master menos el uptime), `null` sin hora. `reason` es `null` si el motivo no llegó.
- `restarts_hour`: cuántos arrancaron en la última hora.

Un reinicio se detecta cuando `Prendido` queda más de 120 s por debajo de lo esperado (la lectura anterior más el
tiempo que pasó) y no supera el tiempo que pasó más esos 120 s. Así una WiFi que se corta y vuelve no cuenta, tampoco
una lectura vieja que el master procesa tarde, y un reinicio que pasó con el stream caído sí. La
primera lectura de un nodo, al arrancar el master, no cuenta. Cada reinicio deja un evento en el registro: id = el
equipo, valor = `reinicio`, causa = el motivo, o `sin motivo` si no llega en 1 min. No se guardan: al reiniciar el
master la lista arranca vacía.

Un reinicio solo no avisa. Con más de `node_restarts_hour` reinicios en una hora (`POST /settings`, entero 0-60, de
fábrica 3; 0 = sin aviso) sale el aviso `reinicios:<equipo>` con la cuenta y el último motivo. Se cierra solo cuando
la cuenta baja.

## Respaldo de configuración

`GET /backup`: archivo JSON (en host, `Content-Disposition: attachment; filename="canopilot-config.json"`).
`POST /backup`: sube el mismo objeto; valida antes de cambiar algo. Formato v1:

```json
{"format":"canopilot-config","version":1,"config":{
"devices":{"devices":[]},
"phases":{"active":"flora","scheduled":null,"phases":[{"name":"flora","started_on":null,
"lights_on":"06:00","light_minutes":720,"day":{"temp":25,"rh":50},"night":{"temp":20,"rh":50}}]},
"controllers":{"controllers":[]},"virtuals":{"virtuals":[]},"rules":{"rules":[]},
"room":{"id":"Sala","light_mode":"schedule","on_lux":100,"off_lux":50},
"settings":{"telegram_token":"","telegram_chat":"","web_password_enabled":false,"web_password":""},
"tasks":{"tasks":[]},"shortcuts":{"shortcuts":[]}
}}
```

Las secciones usan el formato de sus GET/POST, con credenciales completas de dispositivos y ajustes.
El archivo contiene secretos: guardarlo como configuración privada. Si cambia la contraseña al restaurar,
la próxima petición usa la contraseña restaurada.

`version` es el formato de la config, no la versión de Canopilot: sube sólo cuando un cambio rompe lo guardado, y
un master con un formato nuevo migra el anterior al cargarlo. Un respaldo de un formato más nuevo que el del master
se rechaza con 400 (*es de una versión más nueva de Canopilot*). Si la config guardada es de un formato más nuevo,
por ejemplo al volver al binario anterior después de actualizar, el master arranca con la de fábrica, no la pisa y
cada guardado responde 500 hasta que se actualice el master o se restaure un respaldo de su formato.

Respaldo íntegro, sin combinación parcial. Validadores de
cp_core, sin descartar equipos inválidos silenciosamente, ids/endpoints/claves duplicados ni choques
entre virtuales y equipos. Conserva las referencias a sensores/equipos temporalmente ausentes que la
API habitual permite. No incluye telemetría, históricos, manuales, cola de riego ni el atajo activo.
Restaurar suelta manuales/cola y manda apagar las salidas anteriores antes de retomar la automatización
con la configuración nueva. El atajo activo mantiene su copia de acciones independientemente del respaldo. La sección
`shortcuts` sí se respalda; un respaldo anterior sin esa sección toma los atajos de fábrica,
y `shortcuts:[]` conserva la lista vacía.

400: versión/formato/secciones/config inválidos. 503: no se pudo guardar (sin modificar config activa).
Se persiste en un único blob `config`; posteriores ediciones actualizan ese blob. El host lo reemplaza
atómicamente. Al arrancar se prefiere el blob completo; sin él se leen las secciones antiguas.

## Atajos y regar ahora

Contrato de producto: [ATAJOS.md](ATAJOS.md). La pausa de personas se generaliza en un único
mecanismo de atajos. Se retiran `/presence` y el objeto `presence` de `/state`.

`GET /shortcuts` y `POST /shortcuts` usan la misma sección de configuración:

```json
{"shortcuts":[{"id":"fumigar","name":"Fumigar","minutes":30,
"actions":[{"target":"co2","do":"off"},{"target":"luz","do":"level","percent":10}]}]}
```

Hasta 4 atajos; ids únicos de 1..64 bytes, nombre no vacío (hasta 96 bytes UTF-8), minutos
enteros 1..1440. Cada destino aparece una sola vez por atajo. Se permiten listas vacías de
atajos y de acciones. Destinos/acciones:

- `co2` y `riego`: sólo `off`; nunca `on`.
- `luz`: `off` o `level`, con `percent` entero 1..100. `level` sólo actúa en salidas `luz` con brillo
  (driver ESPHome, entidad `light/`, link con `"dimmable"` distinto de `false`: la tilde Regulable). Se guarda aunque no haya ninguna: es inactivo, sin invalidar
  configuración, respaldo ni arranque; una salida binaria no recibe DIM.
- `extractor`, `ventilador`, `deshumidificador`, `humidificador`, `calefactor`: `off` u `on`.

Se pueden guardar destinos temporalmente ausentes. La web ofrece todos y marca los que no tienen salidas.
Sin sección `shortcuts`, se crean `presencia` («Estoy en la sala», 15 min, `co2:off`) y `fumigar`
(«Fumigar», 30 min, `co2`, `extractor`, `ventilador`, `luz`: `off`). `shortcuts:[]` quita los botones;
no repone defaults al reiniciar.

`POST /shortcut {"id":"fumigar"}` arranca con la duración configurada y requiere hora real válida.
Éxito: `{"ok":true,"until_epoch":1790701800}`. Reemplaza al activo, incluso al mismo id: el plazo
arranca de cero. No suma tiempo ni acciones del anterior. `POST /shortcut/stop {}` termina ya,
es idempotente y funciona sin hora. No existe «Extender» para atajos.

`GET /state` publica el atajo activo y la copia de acciones con que arrancó:

```json
{"shortcut":{"active":true,"id":"fumigar","name":"Fumigar",
"until_epoch":1790701800,"remaining_s":840,
"actions":[{"target":"co2","do":"off"},{"target":"luz","do":"level","percent":10}]}}
```

Inactivo: `active:false`, `remaining_s:0`. Sin hora real y activo: `remaining_s:null`, aunque el
master conserve un plazo monotónico local para vencerlo. `until_epoch` es null si no hay fin activo.
Editar o restaurar configuración no modifica la copia activa, aunque se borre su definición.

`co2` agrupa rol `co2_valvula`, rol `co2`, claves terminadas en `/co2` y salidas de controladores
que aumentan CO₂; no incluye por ese motivo al extractor que lo baja. `riego` agrupa bomba,
zonas y válvulas de enclavamiento. Su `off` corta pedido y cola, con bomba antes que válvulas,
y no los reproduce al terminar.
La prohibición de ON rige por pertenencia de la salida a esos grupos, incluso si otro destino del
atajo o la base del ventilador la alcanza. También protege la bomba conservada por un riego en curso.

`off` y `on` sueltan reclamos previos, fuerzan su estado en cada tick por encima de manual,
reglas y controladores, y eliminan del outbox órdenes contrarias. Al finalizar retoma la
automatización; no reproduce un `on` manual anterior. Un manual que contradice la fuerza
activa responde 409; el que coincide sigue permitido.

`level` no prende una luz apagada: mientras está prendida manda X % y retiene los otros DIM
como nivel normal. Al terminar, si la luz está prendida, restaura el último nivel recibido o
pedido antes o durante el atajo; sin nivel conocido usa 100 %. Las luces sin brillo se omiten
para `level`. El encendido y apagado siguen bajo su automatización habitual. Si termina apagada,
conserva la restauración pendiente y envía el nivel normal cuando vuelva a estar prendida.

Fin, copia de acciones y niveles normales de brillo se guardan en `shortcut`, fuera del respaldo.
Los niveles normales sobreviven al reinicio; el eco del DIM impuesto no los reemplaza. Tras reiniciar sin hora,
sigue activo hasta poder comparar su fin; si la pierde sin reiniciar, puede vencer por uptime.
En host requiere `cp_master_host --state DIR` (el runner `tools/pc-master/correr.ps1` usa
`--state estado`). Si el registro no se puede leer, `config_errors` lo informa y CO₂ queda
pausado hasta `POST /shortcut/stop`; iniciar otro responde 409. El registro de presencia del
formato anterior se convierte a un atajo con sus pausas vigentes; no queda una segunda pausa.

400: definición, id o acción inválidos. 404: id desconocido. 409: falta hora real para arrancar
o registro activo ilegible. 503: no se pudo guardar el cambio activo; se aplica en RAM, pero
no se promete persistencia (incluye Stop). SISTEMA §8 sigue recomendando la alarma independiente
para personas; las pruebas host no confirman el efecto físico.

El rol `ventilador` tiene una base `on`, reafirmada en cada tick con causa «ventilación»;
manual, regla con duración y atajo le ganan. Para CO₂, sin ninguna salida con el `exhaust_role`
configurado y conocido, se permite guardar el controlador y la barrera del extractor se da por cumplida.
Con extractor asignado mantiene la exigencia de observarlo apagado y fresco; las demás barreras siguen.
Un rol desconocido se conserva al guardar, respaldar y reiniciar, pero bloquea CO₂: `why:co2_exhaust_role`
y alerta `extractor-rol:<id>`. Se consideran conocidos los roles de salida de fábrica y los personalizados
con alguna salida asignada. Corregirlo retira la alerta. Una regla OFF de ventilador sin duración no
manda órdenes: registra que requiere duración; la web exige un valor positivo.

`POST /irrigate` conserva `{"zone":1,"minutes":2}`; `{} ` repite el último pedido manual aceptado
de este arranque. Duración finita >0 y hasta 10080 min (7 días, límite numérico del core).
`GET /state` agrega `irrigation.last`: `{"zone":1,"minutes":2}` o null.
400 por zona/duración inválida; 409 si no hay último pedido o el riego está pausado; 409 `"la zona ya riega"` si esa
zona riega y no hay parada pendiente. Un pedido que queda en cola responde 202 `{"ok":true,"queued":true}`: detrás de
otra zona o de una parada pendiente. Cada zona ocupa un solo lugar en la cola: el pedido nuevo reemplaza al encolado.
`POST /irrigate/stop` con `{}` corta y vacía la cola. Al terminar una pausa el usuario puede
repetir el último pedido; la pausa nunca lo reinicia sola. No se guarda este atajo entre arranques.

`POST /irrigate/pause` con `{}` responde 202 con `stage:"pause_requested"`, o 409 si la
secuencia no puede pausarse. Apaga y confirma bomba y válvula en el orden existente antes de
publicar `paused`; conserva restante y cola. `POST /irrigate/resume` con `{}` responde 202
con `stage:"resume_requested"` sólo desde `paused`, o 409. `/state` publica esas etapas;
`remaining_s` queda detenido durante la pausa y `total_remaining_s` incluye actual y cola.
El cebado `prime_s` se suma una vez al aceptar un trabajo; reanudar no vuelve a sumarlo.

`POST /cp/api/irrigation/hand` con `{"liters":2.5,"ago_min":90,"actor":"web"}` (todo opcional) anota un riego hecho a
mano («Anotar riego»): un evento `riego` con valor `a mano` o `a mano 2.5 L` en el CSV (y en `/history`), con la hora de hace
`ago_min` minutos (entero de 0 a 2880, 48 h; por defecto ahora). `liters` mayor que 0 y hasta 10000. Sólo registra: no abre
válvulas, no toca bombas, programas ni cola. Fuera de rango: 400. Sin hora del master: 409. Sin almacenamiento de datos, o
con filas que todavía esperan al disco: 503, y no se anota. Si el disco falla justo con ésta, espera en memoria: 200.
El riego automático no escribe este evento al correr, así que no se duplica.

Durante una secuencia activa o pausada, `/manual`, `/manual/extend` y `/auto` rechazan con
409 las órdenes a su bomba y a todas sus válvulas; otros controles siguen disponibles.
Parar vacía la cola y detiene la secuencia, liberando sus reclamos. Un reclamo ON anterior
de otro origen puede volver a ser efectivo al liberarlos: Parar no cancela esos reclamos.
Trabajo, cola y pausa manual son volátiles y no se restauran al reiniciar el master.

Si Pausar, Reanudar o Agregar a cola reciben un 503 con resultado incierto, la web consulta
el estado y conserva el aviso de incertidumbre. No repite el POST automáticamente.

## Ajustes avanzados del nodo (number) y cebado por zona

Las protecciones del nodo de riego y del deshumidificador (tope de zona, mínimo abierta, tope y descanso de bomba,
tiempos del compresor) son `number` de ESPHome con categoría de configuración: viven en el nodo, valen aunque
el master o la WiFi se caigan, y sobreviven al reinicio (`restore_value`).

`GET /devices` agrega por equipo `settings`, uno por `number` que el equipo anuncia (tope 48 por equipo):

```json
{"settings":[{"entity":"number/Bomba max","name":"Bomba max","value":600,"unit":"s",
"min":1,"max":3600,"step":1,"config":true}]}
```

`value` es el último estado recibido por SSE (null si todavía no llegó). `unit`, `min`, `max` y `step` salen del
volcado inicial del equipo y se conservan cuando un estado posterior no los trae; null si el equipo no los dio.
`config` es true si la categoría es configuración. `kind` identifica `number`, `select`, `switch` o `button`.
Un `select` incluye su `value` de texto y las `options` del nodo.
`rule_output` sólo viaja en un ajuste que una regla puede cambiar, en un equipo confirmado: es la salida a la que apunta
la acción `{"kind":"setting","output":"aire1/aire","entity":"select/Ventilador","value":"Media"}` de `/rules`. La lista
permitida es fija (hoy, el ventilador del aire). `POST /rules` da 400 con otro ajuste, con una opción que el nodo no
publica o si el nodo todavía no lo publicó. Al disparar manda un pedido, sólo si el valor es otro, y lo repite cada 60 s
hasta que el nodo lo confirma: 6 por hora por ajuste como máximo, y a la hora lo abandona. Espera mientras corre el
asistente del aire; con la salida en manual lo descarta. Si el nodo deja de publicar la opción, la regla queda en `review`.

`POST /devices/setting`: `{"device":"riego1","entity":"number/Bomba max","value":900}`. Un `number` usa un
número JSON, un `select` una opción de texto publicada por el nodo, y un `switch` de configuración 0 o 1.
Para un `button` de configuración mandá 1. Éxito: `{"ok":true}`. El valor nuevo aparece cuando el equipo lo publica.

Cada orden que sale deja un evento `ajuste` en el registro: causa = el `actor` del pedido (`web` si no trae), valor =
`{"device","entity","from","to"}` con el valor que el nodo tenía (`null` si no se conocía) y el nuevo. Un piso que el
nodo ya tiene no se reescribe ni deja evento.

| Código | Motivo |
|---|---|
| 400 | Tipo de `value` incorrecto, valor fuera de rango, opción desconocida, entidad sin ajuste o equipo no ESPHome |
| 404 | equipo o entidad desconocidos |
| 409 | equipo no confirmado; `1` en `switch/Salida N NC` de un CH que está en Lámparas, o en `switch/Salida N en Lámparas` de un CH en NC (una lámpara va en NA); `1` en `switch/Salida N NC` del CH de la válvula de CO₂, o llevar `select/Puerto de la válvula CO2` a un CH en NC (la válvula va en NA) |

Los límites cruzados entre ajustes (por ejemplo zona máximo contra mínimo abierta, o deshumidificador apagado bajo 180 s) no
los puede expresar un `number` solo: los aplica la lambda del nodo al usarlos y, por eso, un valor cruzado no
rompe el equipo. Ver `Nodos/Riego/riego.yaml` y `Nodos/Potencia/potencia.yaml`.

Cebado por zona: `prime_s` en `GET`/`POST /room` es una lista de hasta 4 números (segundos, 0..3600,
redondeados; la zona i usa el i-ésimo). Falta o `[]` equivale a ceros. El riego pedido (manual, regla o
controlador) que entra en cola suma `prime_s` de su zona a la duración. Un pedido repetido de una zona ya
regando o en cola no vuelve a sumar. Números fuera de rango, texto o más de 4 elementos: 400.

`GET /irrigation/programs` trae `programmed` en cada zona: `true` si la zona se guardó desde Programas, aunque sea apagada con el bloque de fábrica; `false` si no (la web la muestra en blanco y no la ofrece como origen de «Copiar programa»). Tiene una sola regla, en el master: en `POST` es opcional y sólo marca. `true` la deja programada; sin él, o en `false`, conserva lo guardado: no se deduce de los valores y una zona programada no se desprograma. Vale igual en `phase_programs`. Se persiste sólo en `true`; un guardado anterior sin el campo se lee con la regla vieja (apagada, en segundos y con sólo el bloque de fábrica = no programada). Otro tipo de valor: 400.

`GET /irrigation/zones`: la preparación por zona, la misma en Hoy, Programas e Instalación, que la releen con el sondeo.
`{"pressure_switch":false,"pump":"riego1/bomba","zones":[{"zone":1,"valve":"riego1/zona1","device":"riego1","max_s":90,"flow_ml_min":0,"missing":[],"ready":true}]}`.
`pump` es la salida de la bomba (`null` sin bomba o con presostato). Se lista cada zona con válvula o con programa en el
programa efectivo (el de la fase activa, con programas por fase). `valve` y `device`: su salida y su equipo, o `null`.
`max_s`: Zona max abierta que informó el equipo, `null` sin dato. `flow_ml_min`: el del programa general (0 = sin
medir). `missing`: `valve` (sin válvula, o con un enlace que ya no existe), `device_silent` (el equipo de la válvula no
contesta: sin noticias en `signal_max_age_s`), `max_unknown` o `max_zero`. `ready` es `missing` vacío.

## Manuales, riego, almacenamiento e historia

### Manuales y reinicio del master

Un `POST /manual` sin `minutes` sobrevive al reinicio del master: se guarda al contestar en `estado/manuales.json` y vuelve
al arrancar por las mismas validaciones, con el descanso del compresor incluido. Con plazo no se guarda. Lo guardado
son sólo los vigentes: `/auto`, un manual con plazo, un atajo que toma la salida, quitar el equipo o restaurar un respaldo
lo sacan del disco. El apagado forzado del aire sigue en los ajustes (`aire.forced_off`).

- Nunca vuelve un ON de CO₂, bomba o válvula de riego.
- Un ON de luz por horario espera la hora confiable; si la luz está en mantenimiento, no la reanuda.
- Vale para la función que tenía la salida: si cambió de equipo o de función, también con el master apagado, no vuelve.
- El que no puede volver no se reintenta y deja el aviso `manual-perdido:<salida>` con el motivo. Se cierra con el próximo
  `/manual` o `/auto` de esa salida.
- Si el archivo está dañado, el master arranca igual, carga lo que se lee y lo dice en `config_errors` (`manuales`).
- Si el disco no lo deja leer, también lo dice, no lo pisa y prueba cada minuto: los manuales vuelven cuando se puede. Un
  `/manual` o `/auto` antes de eso manda sobre lo guardado; si sigue sin poder leerse, se reescribe con lo vigente.
- Si no se puede guardar, `manual-sin-guardar` queda activo y se reintenta cada minuto.

### Ejecutar una tarea guardada

`GET /cp/api/tasks` devuelve `{"tasks":[{"id":"r","name":"Regar","path":"irrigate","body":{"zone":1,"seconds":30}}]}`.
`POST /cp/api/tasks` guarda la lista sin enviar órdenes.

`POST /cp/api/tasks/run` recibe el objeto de la tarjeta como `task`:

```json
{"task":{"id":"r","name":"Regar","path":"irrigate","body":{"zone":1,"seconds":30}}}
```

El master busca el ID y compara nombre, ruta y cuerpo antes de admitir la orden en la misma llamada.
Si la tarea cambió o fue borrada, devuelve 409 con `"campo":"task"` y no admite ninguna orden.
La ejecución usa el cuerpo guardado. Para una tarea `manual`, `minutes` en la raíz permite sustituir
la duración para ese pedido. La duración efectiva tiene que ser un entero entre 1 y 10080 min y
sigue sujeta a las validaciones de `/manual`. Un override en una tarea de riego devuelve 400.
El pedido no modifica la tarea guardada. Para riego, 200 confirma la admisión del pedido.
El avance se informa en `GET /cp/api/state`, campo `irrigation`.

### Extender un manual sin reenviar la orden

`POST /cp/api/manual/extend`: `{"key":"potencia1/extractor","minutes":15}`.
`key` es un string no vacío; `minutes` es obligatorio, numérico y finito, en **0..10080**
minutos, como el rango de `POST /manual`. Admite fracciones; se redondea al milisegundo
más cercano. Un valor positivo que redondea a cero se rechaza; cero deja el plazo igual.
Suma al vencimiento anterior, no a la hora de la extensión. Sólo admite un manual
temporizado cuyo plazo todavía no terminó, incluso si el tick aún no procesó su vencimiento.

Éxito 200 (ejemplo: quedan 44 minutos):

```json
{"ok":true,"key":"potencia1/extractor","manual_remaining_s":2640,"manual_until_s":1790702640}
```

Los tiempos tienen el mismo cálculo que `/state`: segundos restantes redondeados hacia arriba
con reloj monotónico; `manual_until_s` es el epoch actual más esos segundos, o `null` sin hora.
La respuesta y `/state` reflejan el nuevo plazo inmediatamente. No cambia `on`, modo, temperatura,
nivel, causa, dueño ni inicio del manual; no genera un reenvío al equipo ni otra acción en el
historial. Los campos extra del pedido se ignoran. Un manual con plazo no sobrevive al reinicio del master.

La fuerza de un atajo no puede revivir un manual ON que borró. Un manual OFF aceptado durante
la pausa puede extenderse y conserva su orden y tiempos en `/state` (el dueño efectivo sigue
siendo `atajo`). Los interlocks de CO₂ siguen aplicándose en cada tick; extender no habilita
abrir gas sin luz/extracción seguras. La alerta `manual-largo` conserva la edad
desde el pedido original; extender no reinicia su umbral de más de 12 h.

Errores exactos (sin modificar el manual):

| Código | Cuerpo | Condición |
|---|---|---|
| 400 | `{"ok":false,"error":"el cuerpo no es un objeto JSON"}` | JSON inválido o no objeto |
| 400 | `{"ok":false,"error":"falta key"}` | key ausente, vacío o no string |
| 400 | `{"ok":false,"error":"minutos no válidos"}` | minutes ausente, no numérico, booleano, no finito o fuera de 0..10080 |
| 400 | `{"ok":false,"error":"duración menor que 1 ms"}` | minutes positivo que redondea a 0 ms |
| 400 | `{"ok":false,"error":"plazo manual fuera de rango"}` | La duración acumulada desde el inicio excedería `UINT32_MAX` ms (4294967295 ms), límite del plazo del core |
| 409 | `{"ok":false,"error":"no hay manual temporizado activo"}` | Sin manual de salida, indefinido, soltado o vencido; el riego manual tiene su propio parar y no se extiende aquí |
| 409 | `{"ok":false,"error":"salida pausada por atajo"}` | Salida pausada sin un manual OFF vigente |
| 401 | `{"ok":false,"error":"falta la contraseña"}` | Autenticación requerida, como las demás rutas |

Se valida key y minutes antes de consultar el manual. En una salida pausada, el error por
atajo precede al de manual ausente/indefinido, salvo que haya un manual OFF.

`outputs[].command` de `GET /cp/api/state` es la última orden aceptada para encolar; `outputs[].effective_command`,
los valores que el driver espera de esa orden, y `reported`, lo observado en el equipo. Si decidió la orden un atajo
vigente, `command` suma `origin: "shortcut"` y `origin_id` con el ID del atajo. Las demás órdenes omiten las dos
claves. El origen sale del sello de la orden, no del texto de `cause`, que sigue siendo el del CSV.

`command.block` (aditivo): si la orden quedó bloqueada, el código del bloqueo: `pending_off` (corte pendiente),
`co2_guard`, `co2_reading`, `co2_interlock`, `pump_first` (la bomba sale primero) o `pump_no_valve` (bomba sin válvula
abierta). Sin bloqueo no viaja. La web lo lee de acá, no del texto de `cause`.

Un solo cambio no es aditivo: cuando vence, se detiene o se reemplaza el atajo de esa última orden, la orden deja
de regir aunque haya llegado al equipo, y `command` y `effective_command` pasan a `null` (el valor que ya tenían
sin ninguna orden) hasta que se acepte otra. `reported` y el CSV no cambian. Un cliente que muestre la orden tiene
que tolerar `null`; la web ya lo hace y esconde «Orden del master».

El resto de `GET /cp/api/state` agrega campos sin retirar los existentes:

- `outputs[].manual_cmd`: orden manual aceptada, separada del estado enviado u observado.
  Ejemplo de aire: `{"on":true,"mode":"cool","temp":23.5}`; relé: `{"on":false}`;
  con nivel informado: `{"on":true,"level":35}`. `on` siempre es booleano; `mode` aparece
  si se recibió como string (incluido vacío), `temp` y `level` si se recibieron como números
  finitos. No incluye `output`, `key` ni `minutes`. Vale `null` sin manual; también está
  disponible en manuales indefinidos y se limpia al soltar o al vencer en el tick.
  Conserva los campos del pedido aceptado, incluidos los opcionales de un OFF. Los campos
  ignorados no se inventan. `level` no nulo exige un número finito de 0..100; bool, texto y
  fuera de rango responden 400. En una luz con brillo, un manual ON con `level` manda DIM;
  durante un atajo `level`, ese pedido actualiza el nivel normal que se restaurará al terminar.
  En salidas no regulables conserva el control SWITCH, sin intentar DIM. Cada pedido de brillo se
  consume una vez enviado; una lectura posterior no rearma el pedido. El eco del último porcentaje
  impuesto se sigue ignorando después de Stop para no sustituir el nivel normal por un reporte viejo.
  Un interlock puede mantener la salida apagada aunque `manual_cmd.on` sea true: no es
  confirmación física.
- `outputs[].manual_remaining_s`: segundos restantes del manual temporizado, redondeados
  hacia arriba; `null` sin manual o con manual indefinido. Se calcula con el reloj monotónico,
  incluso sin hora válida y al cruzar el wrap de millis. El vencimiento lo aplica el siguiente tick.
- `outputs[].manual_until_s`: epoch del vencimiento estimado desde la hora de la consulta;
  `null` sin hora válida, sin manual o si es indefinido. Sigue los ajustes del reloj de pared.
- `outputs[].manual_by`: de dónde vino el manual: `"web"` (`POST /manual`, la única fuente de manuales hoy: Telegram,
  atajos y reglas no los crean). `null` sin manual. Con una sola fuente la web no lo muestra.
  No identifica al usuario autenticado ni se deduce de la causa. `owner` y `cause` se conservan.
- `outputs[].on` de una salida que el master no maneja (vinculada con `apagar_sin_dueno: false` y sin dueño, como el
  aire que se maneja por su consigna): no hay orden, así que vale lo que reporta el equipo (`false` sin reporte).
  La salida que prende las lámparas es la excepción: `true` salvo con el corte de mantenimiento.
- `outputs[].valve_port`: sólo en la salida con la válvula de CO₂ que va por el selector «Puerto de la válvula CO2»
  del Potencia. `channel` es el borne que el master le pide al nodo (con la forma `"CH<n>"`) y `confirmed`, si el nodo ya lo informa.
  Sin confirmar, la válvula no abre y un ON manual se rechaza.
- `irrigation.stage`: etapa real de la secuencia: `idle`, `valve_open`, `pumping`,
  `pump_stopped` o `valve_closed`. También se usa `pumping` para riego por gravedad.
- `irrigation.remaining_s`: segundos de la etapa temporizada, redondeados hacia arriba y
  limitados a cero; `0` en reposo. `null` al esperar apertura/cierre informado por el nodo
  (no hay plazo acotado). Sin bomba mandada, `valve_open` ya consume el tiempo de riego.
- `irrigation.total_remaining_s`: presupuesto restante de **tiempo de riego** de la zona
  actual más la cola FIFO, incluido el cebado. Excluye esperas de confirmación y apertura/cierre;
  no es una promesa de hora de finalización. Al parar se descarta la cola y el presupuesto es cero,
  aunque todavía se espere confirmación de cierre. No cambia por reconfigurar el trabajo en curso.
- `irrigation.queue`: array FIFO de `{"zone":2,"minutes":2.05}`; minutos efectivos, con
  cebado incluido y posibles fracciones. `queued` sigue siendo el contador. El trabajo actual
  no figura en la cola. Antes del primer tick, todos los pedidos están en ella.
- La preparación por zona no viaja en `/state` (Estado lo sondea seguido y no la usa): ver `GET /irrigation/zones`.
- `irrigation.program_source` (aditivo): de qué programa salen los turnos de hoy. `general` sin programas por fase,
  `phase` el propio de la fase activa, `general_fallback` el general porque la fase activa no tiene uno propio.
- `irrigation.today[]` (aditivos): `id` de la corrida. Sale de la hora de arranque (`(día local × 1440 + minuto) × 16`
  más la zona del turno, o 9-15 sin turno): no se repite entre reinicios y una corrida restaurada conserva el suyo. Sin
  hora es el número de corrida de este arranque. Una manual del mismo minuto que la última corrida restaurada toma el
  siguiente libre, y el reintento de un turno, uno propio. Trae como mucho las últimas 48 corridas del día. `stopped`: `true` si la cortó un «Parar» pedido (detención), no una falla; con fin
  incierto vale `false`.
- `storage`: `{"kind":"disk","ok":true,"last_error":null}`. `kind` vale `disk` para
  FileLog con directorio configurado, `sd` para SdLog, `none` sin destino configurado.
  `ok` viene de `DataLog::ready()`; `false` sin destino, con el directorio ausente, con filas que el disco no aceptó o
  si una fila lleva más de 60 s esperando al disco. Esas filas esperan en memoria (16 MB en la PC, 32 KB en el ESP32;
  pasado el tope se pierde la más vieja), entran en orden cuando el disco vuelve a escribir y `ok` vuelve solo. Al
  minuto sale el aviso `historial-sin-guardar`; si se pierde una fila sin que quede ninguna esperando, sale enseguida y
  se cierra a la hora. ESP32 hereda `SD no disponible` cuando `sd_log.ready()`
  es falso: el wrapper actual no conserva la causa detallada de montaje/escritura.
  `last_error` es string o `null` sin error informado. El booleano legado `sd` se conserva.
  `system_card` es `true` cuando el master Linux guarda los datos en la microSD donde arranca
  el sistema (una Pi): la web avisa que conviene pasarlos a USB. En el ESP32 y en Windows, `false`.
- `platform`: `esp32`, `windows` o `linux`, según dónde corre el master.
- `pending_rules`: reglas de hora que riegan y quedaron esperando confirmación de hoy, como
  `[{"id":"0800","name":"riego 8"}]`. Vacío sin hora válida. Ver la sección de riego tardío abajo.

`GET /cp/api/history` conserva órdenes y conteos, pero declara su incertidumbre:

- Historial corto: cada `actions[]` agrega `source:"command"` y `observed:null`.
  `value` y `start` siguen describiendo lo enviado, incluso si luego se informa otro estado.
- Historial por rango (`hours`/`keys`): cada evento pasa a la tupla
  `[epoch,id,value,cause,source,observed]`; `source` es `command` para acciones y `event` para
  eventos. Los primeros cuatro elementos mantienen su significado; `observed` es `null`.
  Se aplica tanto al CSV persistido como al ring reciente, sin duplicarlos.
- No existen tramos observados en estos registros: un consumidor debe marcar como desconocido
  el estado real entre órdenes, sin extender `on`/`off` de `value` como confirmación del nodo.
  La observación actual de `/state` tampoco prueba el estado histórico. Los registros CSV
  `state` no se transforman en intervalos: sólo registran cambios y no prueban continuidad.

### Límite de observación desconocida

Con `history?observed=1`, una transición de conocido a desconocido publica `[epoch,id,"unknown",cause,"observed",null]`. El epoch es el instante de detección de la pérdida de observación vigente; no afirma un cambio físico. ON/OFF conservan sus booleanos. No añade órdenes ni cambia frescura. La UI corta el tramo conocido y deja el hueco hasta la siguiente observación; una orden no lo rellena.
