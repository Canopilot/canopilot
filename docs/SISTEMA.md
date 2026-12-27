**Español** · [English](SISTEMA.en.md)

# Canopilot — el sistema

Qué hace Canopilot y cómo se comporta, visto desde quien lo usa. Cómo está construido:
[ARQUITECTURA.md](ARQUITECTURA.md). Todo lo que figura como *de fábrica* se cambia desde la web del master.

---

## 1. En una frase

Nodos ESPHome baratos más **un master por sala** (un ESP32 o una PC siempre prendida) que junta todo, decide con reglas que se
arman desde el celular, guarda los datos y avisa por Telegram. Maneja también cualquier ESPHome,
Shelly o Tasmota que ya tengas. Se aprende con tutoriales; no se vende hardware.

## 2. Para quién

- El que **nunca tocó un ESP32** y el **maker** con algo de práctica. Cada nodo trae su guía, su pinout
  pin por pin, su esquema y una web de banco que se abre sin internet.
- **Cannabis primero**, extensible a otros cultivos, hongos y secado.
- **Se prueba en una sala de verdad**: lo que se publica es lo que corre en una instalación real.

## 3. Principios que deciden los empates

1. **Si ya existe, se usa.** ESPHome, sus componentes, librerías y las APIs locales de Shelly y
   Tasmota. Lo nuestro es sólo lo que no existe.
2. **La base es que funcione.** Latch, pánico y redundancias de más son **módulos de upgrade**
   opcionales. La seguridad de las personas no es upgrade (§8).
3. **Simple de entrada, configurable a fondo.** Todo lo que se pueda cambiar se cambia desde la web
   del master, **sin recompilar**.
4. **Crece sin tirar.** Sumar nodos, activar funciones, mejorar hardware, subir de plataforma.
5. **Nada military grade.** Lo que agrega complejidad a la base tiene que justificarse.

---

## 4. Las piezas

### 4.1 Master — uno por sala (opcional: uno para varias salas)

Un ESP32 con 5 V y WiFi, corriendo ESPHome más **nuestro componente**; o el mismo motor compilado para una PC
con Windows o para Linux (una Raspberry Pi) que quede prendida ([recipes/master/README.md](../recipes/master/README.md)). Puede llevar sensores o
relés, pero no es la intención y los tutoriales los ponen en nodos aparte.

Hace:
- descubre dispositivos en la red y los suma **con un toque**;
- lleva la **fase** de la sala, el **horario de luz** y los **eventos de luz**;
- corre los **controladores** de clima y CO₂;
- evalúa las **reglas** Cuando / Si / Hacer;
- **manda órdenes** a nodos y a equipos ajenos;
- guarda los **datos** en una SD y los **exporta en CSV**;
- manda **alertas por Telegram**;
- sirve una **web para el celular** donde se configura todo.

### 4.2 Nodos nuestros — ESPHome + recetas

Un nodo es un ESP32 con ESPHome y una **receta** nuestra (un YAML listo para grabar). Hay cuatro:
Clima (clima, luz y CO₂), Potencia, Riego y Cámara. Qué hace cada uno: [Nodos/](../Nodos/README.md).

Todo nodo nuestro lleva además el **componente de respaldo** (§5.8).

### 4.3 Equipos ajenos

Cualquier ESPHome de terceros, Shelly o Tasmota de la red. El master los lee y los manda por la API
local que ya traen, sin volver a grabar. **No tienen respaldo**: si el master falta, quedan como estaban.
**Excepción: el riego en un Shelly o un Tasmota se apaga solo.** Cuando el master prende una bomba o una válvula de
zona en un Shelly (Gen2 o más nuevo) o en un Tasmota, le manda con el ON cuántos segundos más puede seguir prendida:
lo que le queda al riego, al manual o a la regla, más un margen.
Al Shelly se lo manda en el mismo ON (`toggle_after`); al Tasmota, en cada ON, primero le escribe `PulseTime` con ese
tope y después lo prende. En las demás salidas de un Tasmota, le escribe `PulseTime` 0 (sin tope). Si el master se
cuelga, el propio equipo vuelve a apagado al vencer. Zigbee no tiene esa función. La Función Válvula de CO₂ no se
puede poner en un equipo ajeno: va en la Potencia, que tiene su propio pulso máximo. Cómo sumar uno:
[Enchufes WiFi: Shelly y Tasmota](../guias/enchufes-wifi.md).

**Smart home (Zigbee, Z-Wave, Matter, Tuya…).** Cualquier relé, enchufe o
sensor de esos mundos entra por un puente, no por un protocolo nuevo cada vez:
- **Zigbee2MQTT nativo:** el master de PC es cliente MQTT 3.1.1 de un broker local
  (Mosquitto en la PC), y Zigbee2MQTT conecta ese broker con el coordinador USB. El broker se carga en
  Ajustes (`mqtt_host`, puerto, usuario, clave y `base_topic`, que de fábrica es `zigbee2mqtt`). Los
  equipos aparecen como Nuevo a partir de `bridge/devices`: las binarias con escritura son salidas y las
  numéricas, sensores. El master ESP32 no tiene MQTT. Contrato: `ARQUITECTURA.md`, «Zigbee2MQTT nativo».
- **Home Assistant** (driver `HA`, después): el master leería `GET /api/states/<entity_id>` y mandaría
  `POST /api/services/<dominio>/<servicio>` con un token de larga duración. Traería de golpe todo lo que
  HA ya integra (Z-Wave, Matter, Tuya…), con el mismo cliente HTTP que Shelly/Tasmota.

Un equipo de estos se da de alta como cualquier otro (§5.1) y **se comporta igual**: tiene Función, entra a
controladores y reglas, cuenta su `_duty`. Sin respaldo, como todo equipo ajeno. Límite honesto: la
latencia y la confiabilidad son las del puente; nada de seguridad de personas (§8) ni de riego crítico
debería depender de un Zigbee.

---

## 5. Cómo se comporta

### 5.1 Alta de un dispositivo

Grabás o enchufás → aparece en el master como **nuevo** → lo confirmás y le decís **a qué
sala pertenece y qué es** (deshumidificador, extractor, aire, bomba, válvula de zona 2, luz, sensor de clima…)
→ listo. Nada de consola ni bautismo por serie. Un dispositivo que no confirmaste no recibe órdenes: el
master sólo lo lee, para mostrarte qué tiene (sensores, relés, canales) antes de que lo confirmes.

**Capacidades: la interfaz muestra sólo lo que hay.** Cada dispositivo
dice qué tiene: un ESPHome/HA/Shelly/Tasmota lista sus entidades y un nodo nuestro además declara su
receta. Del conjunto de dispositivos confirmados de una sala el master **deriva las capacidades**:
- variables disponibles = las señales que existen: sin ningún sensor de temperatura y humedad no hay
  Temperatura, Humedad ni VPD para elegir; **VPD** exige temperatura y humedad **del mismo punto**; CO₂
  exige un sensor de CO₂; y así con luz, humedad de sustrato, EC, pH, etc.;
- Funciones y acciones disponibles = las que tienen salida: sin válvulas no hay «regar», sin equipo IR no
  hay «mandar IR», sin dim no hay «poner el dim»;
- controladores, condiciones, disparadores y gráficos de la web se ofrecen sólo si su variable o su salida
  existe. Cuando se enchufa un sensor nuevo (con el nodo apagado), aparecen al encenderlo; cuando se saca, un controlador que lo usaba no
  desaparece: queda **sin fuente** y se ve así (§5.4: sin dato válido apaga sus salidas y avisa).

### 5.2 Fases

Cada sala tiene una fase: **vege, flora, secado** (se pueden agregar, renombrar y ordenar). Cambiar la fase cambia de
una el horario de luz y los objetivos de los controladores. Las fases **vienen con valores por
defecto** y el primer uso del master te lleva a revisarlos: tienen que poder tocarse apenas entrás.

**Valores de fábrica: un punto de partida, no agronomía validada. Ajustalos a tu cultivo:**

| Fase | Luz | Prende a las | Clima de día | Clima de noche |
|---|---|---|---|---|
| vege | 18/6 | 06:00 | 25 °C, 65 %HR | 21 °C, 65 %HR |
| flora | 12/12 | 06:00 | 25 °C, 50 %HR | 20 °C, 50 %HR |
| secado | apagada | — | 18 °C, 60 %HR | 18 °C, 60 %HR |

La hora de prendido es un campo de la fase. De fábrica es **la misma en todas**, así
que pasar de vege a flora sólo adelanta el apagado, sin correr el inicio del día.

Renombrar una fase cambia el nombre en todo lo que la usa (plan, objetivos, reglas, riego); el historial guarda el
de entonces. El orden de la lista es el de la pantalla; la fase siguiente la elige cada fase.

### 5.3 Luces

A elección del usuario:
- **el master las manda**: relé o enchufe, más dim 0-10 V con rampa opcional. Las mantiene según el horario de la fase todo el tiempo, no sólo en el cambio: si el master reinicia a mitad del día, vuelve a prenderlas. Un manual, una regla con duración o un atajo le ganan al horario; o
- **el master las mide** con un sensor de luz (la luz la maneja un timer externo).

En los dos casos el master genera los eventos **«luces prendidas»** y **«luces apagadas»**, que son
el ancla de las reglas.

- **Modo sensor:** prende al superar un umbral y apaga al bajar de otro (de fábrica: prende con
  ≥ 1000 lx, apaga con ≤ 100 lx). Entre los dos umbrales, el estado no cambia.
- **Al arrancar**, la primera lectura válida fija el estado **sin disparar evento**: un reinicio con
  las luces prendidas no dispara las reglas de «cuando se prenden las luces».
- **Cambiar de modo** (horario ↔ sensor) deja el estado en desconocido hasta la próxima lectura.
- **Luz en la noche:** con las luces por horario, una luz prendida (o lux de día) en la noche de la fase avisa; ver §5.10.

### 5.4 Controladores de clima y CO₂

Un controlador es una regla lista: se configura con **objetivo y banda**, con **valor de día y de
noche**, y **por fase**.

**Qué significa la banda:** es el **ancho total centrado en el objetivo**, con bordes en
**objetivo ± banda/2**. Objetivo 1,0 y banda 0,2 dan 0,9-1,1. Con objetivo 60 %HR y banda 5:
- el deshumidificador prende con ≥ 62,5 % y apaga con ≤ 57,5 %;
- un humidificador sobre el mismo objetivo prende con ≤ 57,5 % y apaga con ≥ 62,5 %.

**Piso de la banda:** no baja de 2 °C en temperatura, 5 % en HR, 0,2 kPa en VPD ni 100 ppm en CO₂. Más angosta,
el compresor atrás de un relé prende y apaga con el ruido del sensor. Una config vieja con banda menor carga con el
piso, y la web no deja guardar menos.

Dentro de la banda cada salida mantiene su estado: cruza la banda entera antes de apagar,
sin conmutar al pasar por el objetivo. Ambos bordes cuentan como «en banda».

Así dos salidas opuestas nunca quedan prendidas a la vez.

**Sin salidas, sólo vigila.** Un ambiente sin ninguna salida no prende nada, pero lleva su banda igual: el estado
dice «en banda» o «fuera de banda», cuenta el % en banda del día y los gráficos la muestran. Sirve para lo que
maneja otro equipo, como un aire con su propio termostato. Cualquier ambiente que no esté empujando y quede a más de
media banda del objetivo dice «fuera de banda» (`why`: `out_of_band`).

**Luz desconocida** (arranque sin hora ni lectura de luz): los controladores usan el objetivo de
**noche**, y el de CO₂ no inyecta (salvo que tenga tildado inyectar también de noche).

Al arrancar sin hora confiable, el horario de luz espera 60 s antes de imponer un apagado. Si la
hora confiable vuelve durante esa gracia, el horario decide enseguida; la hora estimada no cuenta
como confiable. Durante la gracia, CO₂ sigue inhibido. Los OFF manuales, de regla y de atajo siguen
saliendo; perder la hora después no rearma la gracia.

**Objetivos de fábrica:** un higrostato o un termostato sin objetivo propio toma los de la fase
(§5.2). Los controladores de **VPD y CO₂ quedan inactivos hasta que el usuario les pone objetivo**,
porque las fases de fábrica no traen uno. El CO₂ usa sólo el objetivo de día.

- **Higrostato**: deshumidificador o humidificador por %HR.
- **Termostato**: calefactor o extractor por temperatura. El aire no: lo maneja la página Aire.
- **VPD**: decide con T y HR juntas.
  **Offset de hoja:** hay uno solo para la sala, en Control › Ambiente › «Medición», y viene en 0. Es la temperatura de la
  hoja menos la del aire. Con las luces prendidas, todo lo que decide con VPD usa el VPD de hoja: los ambientes de VPD,
  las reglas (Cuando y Si), los objetivos de VPD de las fases (la franja de día) y la cuenta de hoja mojada.
  A oscuras o sin saber si hay luz, usan el del aire. Con offset 0 todo sigue usando el aire. Las lecturas de cada
  punto (`<punto>/vpd`) y su historial siguen siendo del aire. En Fases, la HR que sale de un objetivo de VPD usa
  el offset sólo en la franja de día; Estado muestra esa misma HR. La
  temperatura de la hoja se mide con un termómetro infrarrojo, que es opcional: si no lo mediste, dejalo en 0.
- **CO₂**: objetivo en ppm **sólo con luces prendidas** (de fábrica; en Avanzado se puede tildar **inyectar
  también de noche**, `co2_night`: de noche rige el objetivo de noche y, vacío, el de día); abre la válvula por pulsos y **no inyecta
  mientras corre un extractor asignado**. Si no hay ninguna salida con la Función Extractor
  configurada, esa barrera se da por cumplida: no exige instalar un extractor para guardar o usar el
  controlador. Con extractor asignado debe estar observado apagado y fresco. Cada pulso dura `pulse` y después espera `wait` para que el aire se
  mezcle antes de volver a medir (de fábrica: 5 s de pulso y 120 s de espera). Dependen del caudal
  del regulador y del tamaño de la sala: cada uno los ajusta al suyo.
  El ciclo arranca con una lectura ≤ objetivo − banda/2; después de cada espera repite si sigue por debajo del objetivo.
  **Pulso proporcional:** con `pulse_max` (opcional, hasta 30 s) el pulso crece con la
  distancia al objetivo, lineal entre `pulse` en el objetivo y `pulse_max` en el aire de afuera (400 ppm) o
  más abajo. Con objetivo 1200 y 5-30 s: 800 ppm abre 17,5 s; 1100 ppm, 8 s. El largo se fija al abrir, con la
  lectura de ese momento. Vacío = pulso fijo. En la web: Pulso mínimo, Pulso máximo y Espera de mezcla.
  **La válvula va sólo en la Potencia** (`switch/Valvula CO2` o una salida común de la Potencia): un Shelly o un
  Tasmota no la admiten. El nodo corta cada apertura con su «CO2 pulso máximo» (30 s de fábrica): si el master se
  cuelga con la válvula abierta, la cierra el nodo.
  **Sin lectura de CO₂ no hay gas.** Sin un sensor de CO₂ con lectura vigente, la salida de CO₂ no abre, ni en
  automático ni en manual; tampoco desde 2000 ppm, el tope duro. Sin sensor de CO₂ en la sala no se arma: no se
  asigna la Función Válvula de CO₂ (`co2_valvula`) ni un ambiente de CO₂ que suba. Si ya estaba armada y el sensor o su nodo se cae, el ON
  manual aparece deshabilitado con el motivo.

**Guardián del CO₂.** Corta el gas mientras dure una de estas fallas y lo suelta solo cuando pasa, sin botón. Mientras
bloquea, ninguna orden abre la válvula (ni el controlador, ni un manual, ni una regla) y la portada lo dice:
- **Tope:** la lectura pasó el máximo (de fábrica 2000 ppm, en Ajustes → Avisos, que lo puede bajar y nunca subir).
  Se suelta al bajar 100 ppm. El guardián lee el sensor siempre: aunque el ambiente de CO₂ esté apagado, sin objetivo o
  con las luces apagadas.
- **Sube con la válvula cerrada:** con el gas cerrado y pasada la espera de mezcla más 2 min, sube más de 30 ppm/min
  (ajustable) en tres minutos seguidos. Puede ser la válvula pegada, un relé soldado, una pérdida o algo de afuera: el
  software no la cierra, así que el aviso pide cerrar la llave de la garrafa. Se suelta cuando deja de subir 5 min. De noche la respiración sube el CO₂ unos ppm/min: el umbral pasa al doble (60 ppm/min de fábrica), y una válvula pegada lo sigue superando. El corte por CO₂ alto sigue activo y se suelta solo al bajar; al amanecer la subida se mide desde cero.
- **Subida rápida con la válvula cerrada:** no espera el settle. Pasada la espera de mezcla, si sube al menos 3 veces el umbral de la subida lenta (90 ppm/min con el ajuste de fábrica; de noche no se duplica) en dos ventanas de un minuto seguidas, bloquea: un pulso no explica una subida así. Se suelta como la subida lenta: después del settle, cuando deja de subir 5 min.
- **Sensor congelado:** repite exactamente el mismo número 5 min. Se suelta cuando la lectura vuelve a moverse de
  verdad (8 cambios que abran al menos 3 ppm: un sensor roto que alterna dos números no alcanza).
- **Sensor errático:** tres lecturas imposibles (menos de 20 o más de 10000 ppm) o saltos de más de 300 ppm a más de
  30 ppm/s en 5 min, como un sensor mojado. Los saltos cuentan sólo con la válvula quieta: cerca de la salida del gas
  un pulso da picos reales. Se suelta tras 10 min de lecturas normales.
- **Puerta abierta:** la puerta de una sala lleva abierta los minutos de Ajustes → Avisos (1-60; de fábrica 0 = apagado).
  No depende de la lectura de CO₂: corta el gas aunque el sensor esté bien. Se suelta al cerrar la puerta.
  Sin una puerta elegida (Función Puerta; en la Potencia, «Hay un contacto de puerta conectado») nunca corta. Es un corte buscado, no una falla: la portada lo muestra en amarillo
  con su causa y queda en el historial, pero no manda aviso: Avisos lo dice («Salen por Telegram, salvo Corte por puerta»).
- **Puerta sin lectura:** con el corte por puerta prendido, una puerta que no informa cuenta como abierta: su equipo
  sin señal, el sensor en unknown o sin ninguna lectura desde el arranque. La puerta publica sólo al cambiar, así que
  si su nodo se cae con la puerta cerrada no se sabe si después alguien la abrió. Se suelta cuando vuelve a informar.
  No manda aviso propio: ya avisan «Sin señal» del equipo o «Sin lectura» del sensor.

Que los pulsos no suban el CO₂ en una hora (garrafa vacía, llave cerrada, regulador chico, sala que pierde) **no
bloquea**: es dirección segura, así que sólo avisa y sigue dosificando. Con luz y la puerta cerrada, bajo 400 ppm y con
un pulso en los últimos 20 min, si los pulsos no lo vienen subiendo, avisa sin esperar la hora: hay menos CO₂ que afuera y no está entrando gas. El guardián no reemplaza la alarma de CO₂
independiente: un sensor que lee de menos pero se mueve no se distingue de uno sano (§8).

La precisión no es crítica: acercarse al objetivo alcanza.

**Cualquier salida con cualquier controlador.** Cada salida dice si **sube** o **baja** la variable: el VPD
se controla para los dos lados (un humidificador lo baja, un deshumidificador lo sube,
un calefactor lo sube). Los dos umbrales son la histéresis de la banda, así que nada oscila; una salida
sola en un lado alcanza. La variable es una de cuatro: **temperatura, humedad, VPD o CO₂**. La luz (lux) llega
como señal para las reglas (§5.5) y los avisos, pero ninguna salida la mueve, así que no se controla. Otras
señales (humedad de sustrato, EC, potencia…) todavía no entran como variable: sumarlas pide tocar el master.
Los disparadores
por umbral de las reglas (§5.5) tienen su propia histéresis: rearman recién cuando el valor vuelve más
allá de ella (de fábrica: 2 % del valor, editable por regla).

**Qué mira cada controlador lo elige el usuario:**
- **la variable**: temperatura, humedad, VPD o CO₂;
- **la fuente**: un sensor, otro, el promedio de varios, o una cuenta entre ellos (por ejemplo, el
  máximo).

De fábrica usa el **promedio** de los sensores de la sala.

**Promediar la medición (opcional, por controlador):** en lugar de la última lectura, el controlador usa el promedio de
las lecturas de los últimos minutos que elijas (de 2 a 30). Sirve cuando el equipo mueve una variable lenta y el ruido
del sensor la hace oscilar, como un deshumidificador contra el ciclo de un split. El precio es el atraso: el promedio
llega tarde unos minutos, cerca de la mitad de la ventana. Si el equipo va y vuelve con un período fijo, la ventana
conviene que sea ese período. **No lo uses en controles rápidos**, como la válvula de CO₂: se pasa de dosis mientras el
promedio se pone al día. Sin marcar, sigue la última lectura, como hasta ahora.

**Ciclo fijo (opcional, por controlador):** en lugar de prender en un borde de la banda y parar en el otro, el equipo
anda una parte de cada ciclo, en una sola tanda. El ciclo dura de 10 a 60 minutos; lo sugerido es 15. La parte la
corrige el master en cada ciclo, según cuánto se apartó del objetivo el promedio del anterior. Conviene cuando el equipo
mueve la variable despacio y se pasa de la banda, como un deshumidificador. El precio son más arranques: hasta uno por
ciclo (4 por hora con 15 minutos). Un ciclo de una hora empareja menos que la banda sola.

- A más de una banda total del objetivo, el equipo anda sin cortes o no anda; vuelve al ciclo a media banda.
- Cada tanda y cada pausa duran al menos 3 minutos, o el **Mínimo prendido** y el **Mínimo apagado** de la salida si son
  mayores: el valor bueno sale del manual del equipo. Lo que no llega al mínimo se suma al ciclo siguiente.
- Dos equipos del mismo rol andan lo mismo, desfasados medio ciclo.
- No se puede usar en CO₂ ni en un controlador con salidas que suben y salidas que bajan.
- Si otro ambiente empuja para el lado contrario, como un humidificador, dejá al menos una banda total entre los dos
  objetivos: con el mismo, a ratos andan los dos.

### 5.5 Reglas Cuando / Si / Hacer

Se arman desde el celular con un formulario y **no se recompila nada**. Catálogo v1:

**Cuando** (un disparador):
- a una hora del día;
- evento de luz, con offset en minutos enteros (*«1 h antes de que prendan las luces»*);
- un sensor cruza un umbral, opcionalmente sostenido N minutos (una entrada on/off, como la puerta, se elige
  como «se abre» o «se cierra»);
- un equipo cambia de estado;
- cada N minutos.

**Uso de cada equipo.** Cada salida confirmada, tenga Función o no, publica una señal
`<clave de la salida>_duty`: el % del tiempo que estuvo prendida en las **últimas 24 h exactas**. Se usa
como cualquier sensor, en el «Cuando» (con sostenido) y en el «Si», y queda en los datos. Es para
*«el deshumidificador está al 100 % hace 3 días»*. Reglas:
- **Sin valor hasta tener 24 h enteras** de estado conocido. Se vuelve a empezar si el equipo se queda sin
  señal, si informa un estado que no se entiende, si la salida se quita o se reasigna, y si reinicia el
  master: la historia vive en memoria.
- Mide el **estado informado**, no el consumo: un relé prendido cuenta aunque el equipo que alimenta
  esté parado, y un aire cuenta por su modo, no por su compresor.
- Una salida que se prende y se apaga más de ~500 veces en 24 h (por ejemplo, una válvula de CO₂ que
  pulsa cada 2 min) **nunca llega a tener valor**: la memoria por salida es fija y el master no aproxima.

**Si** (condiciones opcionales; tienen que cumplirse todas):
- luces prendidas o apagadas;
- la fase es X;
- entre tal y tal hora;
- un sensor está por encima o por debajo de un valor (una entrada on/off: abierta o cerrada);
- un equipo está prendido o apagado.

**Hacer** (una o más acciones, en orden):
- prender o apagar un equipo, opcionalmente por N minutos;
- regar la zona N por M minutos;
- cambiar el objetivo de un controlador;
- poner el dim en X %, con rampa opcional;
- mandar un comando IR (modo, temperatura);
- avisar por Telegram;
- activar o desactivar otra regla: dura hasta que la cambies vos o el master reinicie.

**Cómo se ejecutan:**
- Las acciones de un «Hacer» salen **en orden y en el mismo momento**. Una acción con duración no
  frena a la siguiente; esperar entre acciones es «secuencias», que es upgrade.
- **Prender o apagar con duración:** la regla manda sobre ese equipo hasta que la duración vence, y
  después vuelve a mandar quien estaba (el controlador, si hay).
- **Prender o apagar sin duración:** es una orden puntual. En un equipo que no maneja ningún
  controlador queda así. En uno que maneja un controlador, el controlador sigue mandando y la orden
  queda registrada como ignorada: para imponerse hay que usar duración o desactivar el controlador.

Ejemplos que el catálogo puede expresar:
- *Cuando se apagan las luces → hacer X.*
- *Cuando faltan 60 min para que prendan las luces → regar zona 1 por 5 min.*
- *Cuando el deshumidificador está prendido 95 % o más, sostenido 24 h → avisar «fijate el deshumidificador, no da abasto».*
- *Cuando se apagan las luces → prender la salida elegida por 15 min* (por ejemplo, un rojo lejano en una salida libre de la Potencia).
  Con offset −15 min queda en los últimos 15 min de luz.
- *Cuando la puerta se abre → avisar «se abrió la puerta»*, o *sostenido 5 min → apagar el extractor*.

### 5.6 Riego

- **Se arma por capacidades, desde lo mínimo.** Las tres formas valen y se pasa de una
  a otra sumando equipos, sin cambiar las reglas:

  | Tiene | «Regar zona N por M min» |
  |---|---|
  | **Sólo la bomba** (lo mínimo, sin zonas) | una sola zona, la 1: prende la bomba M min |
  | **Sólo válvulas** (bomba de demanda con presostato, o gravedad) | abre la válvula de la zona M min |
  | **Bomba y válvulas** | abre la válvula, prende la bomba, M min, apaga la bomba, cierra la válvula |

  Sin válvulas configuradas no hay interlock que aplicar: la bomba prende sola. Con al menos una, la bomba
  no prende sin una válvula abierta.
- **Un Shelly de riego se apaga solo.** En el ON inicial de una válvula, el tope suma la duración del riego, 30 s
  de margen y el tiempo de confirmación que quede, hasta el máximo configurado (120 s de fábrica). Con esa espera
  completa, un riego de 5 min sale inicialmente con 450 s; cada reafirmación recalcula el tiempo
  restante. Una vez confirmada la válvula, el ON de la bomba lleva el tiempo de riego que queda más 30 s. Si el
  master se cuelga a mitad de riego, el Shelly cierra solo. Un riego a mano o una regla sin duración no lleva tope
  (no hay un tope de zona en la configuración), y con presostato la bomba tampoco: la tiene prendida la sala a
  propósito.
- **Una válvula por zona** y **una zona por vez**. Las zonas son mutuamente excluyentes: con una sola bomba y el flujo a su salida, dos zonas
  abiertas se reparten el caudal y el sí/no de flujo deja de decir de cuál es.
- Si se pide regar una zona mientras otra riega, el pedido **queda en cola** y arranca cuando termina
  el anterior. Pedir una zona que ya está en cola o regando no la duplica.
- Con bomba y válvulas, el orden (válvula, bomba, bomba, válvula) no es un failsafe: es cómo se riega.
- **Parada de riego:** el master ordena apagar la bomba antes de cerrar la válvula y espera el OFF observado. Si no llega,
  mantiene la válvula abierta hasta que venza el plazo propio de la bomba que informa el equipo (`toggle_after` del Shelly o el `PulseTime` que el master le escribe al Tasmota con cada ON, que ya lleva sus 30 s de margen) más 5 s
  de gracia; si el equipo no aplica un plazo (ESPHome, Zigbee) o el master no lo conoce, espera el plazo de confirmación
  configurado (120 s de fábrica). Al vencer, cierra con un aviso de apagado sin confirmar. Si la orden de válvula se reenvía
  durante la espera, su `toggle_after` cubre el tiempo pendiente. Tras un reinicio, una válvula de zona abierta sin dueño
  espera igual (el master apaga primero la bomba); un riego manual con plazo no cuenta como recuperación, y un riego
  pedido durante esa espera queda en cola hasta que la válvula cierre. Fuera de la secuencia (un manual que vence o se
  apaga, el atajo «riego off», una regla) rige lo mismo: si la bomba puede seguir andando y no queda otra válvula abierta,
  la bomba sale primero y la válvula espera su OFF o su plazo, y cierra con aviso. Si esa válvula se cierra sola antes
  (su `toggle_after` propio es más corto que el de la bomba) con la bomba todavía sin confirmar, el master la reabre en
  el mismo tick en que la ve cerrada, con un `toggle_after` que cubre lo que falta de la espera de la bomba. Eso vale
  para una válvula que el master mandó abrir: la que sólo se vio abierta tras un reinicio (el master nunca la mandó) y
  se cierra sola queda cerrada, y el aviso de cierre sin confirmar sigue hasta ver la bomba OFF. Un OFF de la válvula
  del riego en curso mientras bombea es un pedido de parada, lo pida quien lo pida (a mano, una regla con plazo, un
  atajo): la bomba sale primero y la válvula espera como en cualquier parada. Si lo pidió un OFF a mano, ese reclamo se
  suelta al ver la válvula cerrada, así el turno siguiente de la zona abre. Un OFF manual, de una regla o de un atajo
  durante la espera de la secuencia no la cierra antes: queda en el registro («cierre diferido») y no avisa por sí solo;
  si la bomba confirma a tiempo no hay aviso y, si no, avisa el plazo vencido. La corrida cortada guarda la causa de ese
  OFF. El aviso de cierre sin confirmar se quita al ver la bomba y la válvula OFF (la válvula sola no lo borra). Si vence la espera de la bomba sin confirmación, la cola no
  abre la zona siguiente hasta ver cerrada la anterior y apagada su bomba; vencida la espera de confirmación sin verlo,
  descarta la cola con un aviso. Lo mismo si, terminado el riego, la válvula no confirma su cierre dentro de ese plazo
  (la corrida sigue cerrando: no se suelta sin verlo), y un pedido nuevo mientras esté trabada se descarta igual, con ese
  aviso: no queda en cola. Reanudar una pausa mientras la bomba está bloqueada por un cierre en espera queda pendiente
  hasta que se libere: no abre la zona ni gasta el tiempo restante. Si esa espera vence sin confirmar la bomba, la
  reanudación pendiente se cancela con un aviso y la zona sigue en pausa: no completa una corrida sin ON de bomba.
- **Flujo sí/no** a la salida de la bomba (con un sensor de flujo: la receta del Riego no lo trae): si la bomba prendió (o, sin bomba mandada, si la válvula
  abrió) y a los 15 s no hubo flujo, **avisa**. No mide caudal.
- **EC y pH del tanque**: todavía no hay nodo ni receta que los mida. Con un sensor que los publique se registran
  como cualquier señal, y el aviso fuera de rango se arma como regla.
- **Qué dispara un riego:** el motor deja que cualquier regla riegue, también por lo que lee un
  sensor. Las recetas y los tutoriales de fábrica riegan **por horario o anclado a las luces**.
- Fuera de v1: humedad de sustrato y nivel de tanque continuo. El tanque de solución sí entra en v1 con dos flotantes (bajo y vacío).

### 5.7 Potencia

- Prender y apagar por relé o enchufe smart.
- **Dim** de las luces (PWM sobre la entrada 0-10 V del driver).
- **IR** al aire acondicionado (modo, temperatura). La página Aire lo prende siempre en **frío**, con la consigna
  en la misma orden; para apagarlo, **OFF**. A mano o desde una regla, un
  aire se maneja eligiendo **frío, calor o apagado** con su temperatura: no hay un «prender» sin modo.
- **Aire**. Maneja un solo aire con termostato propio: el nodo Aire o, si no hay, un `climate/` de ESPHome
  (`climate_ir`) o, si no, el `IRHVAC` de un Tasmota IR. Si hay varios, manda el primero y un aviso nombra los que quedan
  sin control. En el nodo Aire, configurá el protocolo con el asistente. Un `climate/` o un `IRHVAC` no tiene asistente
  y su estado es asumido: lo último que se le mandó. Al `IRHVAC` elegile la marca en la página Aire. De fábrica
  queda en **Manual** y el master deja la consigna a tu cargo. **Fijo** aplica una consigna de día y otra de noche
  según las luces. **Dinámico** mueve la consigna para acercar la media del canopy al objetivo de la fase.
  Cada 30 min mide los últimos 15 sin contar la puerta abierta. A más de 0,4 °C del objetivo, mueve la consigna
  1 o 2 °C. Al pasar de día a noche o al revés la consigna salta en el acto, sin esperar esos 30 min: a la que
  mejor anduvo en esa franja o, sin nada aprendido, corrida lo mismo que cambia el objetivo (27 → 23: 4 °C menos).
  Lo aprendido es dónde quedó el canopy con cada consigna, así que sigue sirviendo si el objetivo cambia con el
  gradiente. Usa el rango del nodo y un tope de fábrica de 27 °C. Mientras el nodo informa ON, le reenvía ON cada
  30 min con modo, consigna y ventilador. En emergencia, con 30 °C de media sostenida 10 min, pide la consigna
  mínima y avisa. Al bajar de 29.5 °C recupera la consigna anterior menos 1 °C. La alarma está en 32 °C.
  En Equipos, asigná la Función Aire al switch del nodo. Aire va sólo en un equipo que maneja el aire por IR (el nodo Aire, un `climate/` de ESPHome o el `IRHVAC` de un Tasmota IR): un relé o un enchufe no. La casilla «Apagar si queda prendida sin dueño» no aplica a ese
  aire, que el master maneja por consigna. Un ambiente no maneja el aire: una salida Aire guardada en un ambiente
  viejo queda sin efecto.
- **Protección del compresor**. Cada salida con Función Deshumidificador o Aire trae la tilde «Protección del compresor»
  puesta de fábrica (en Equipos, al elegir la función). Con la tilde puesta, un compresor no vuelve a prender antes de
  180 s desde su último apagado. Si el nodo sabe protegerlo (ajuste «piso apagado»), el master espera a ver el valor
  publicado. Si no sabe (otro tipo de equipo, un aire por IR, un nodo anterior), el master mismo retiene el ON hasta
  que pasen 180 s desde el último OFF, observado o mandado; al arrancar sin ese dato cuenta desde el arranque, salvo
  que vea la salida prendida. La orden queda pendiente y sale sola al cumplirse; un OFF nunca se demora. El motivo
  queda una vez por retención en el log: «protección del master: compresor apagado hace menos de 3 min». Para
  sacarla, destildá la tilde: la web pregunta «¿Seguro que querés sacarle la protección al …?» y, si cancelás, no
  cambia nada. Sin protección el master no retiene nada y, si el nodo tiene «piso apagado», le pide 0. Sacarla o
  volver a ponerla queda en el log.
- **Medición de consumo** por equipo: energía acumulada, y aviso si un equipo «prendió» sin consumir.
- **220 V por nivel**: el tutorial base usa enchufes o relés smart ya hechos; los relés propios a
  220 V son upgrade, con su capítulo aparte.

### 5.8 Cuando falta el master

- Un **nodo nuestro repite lo que venía haciendo**, salvo las luces, el CO₂ y los calefactores: el prendido/apagado de las demás salidas en las
  últimas 48 h, por franja horaria (de fábrica, franjas de 15 min). Así sostiene, más o menos, el
  mismo duty de día y de noche, sea deshumidificador o riego. Desde el tercer día sin master repite el **último día
  grabado**, sin límite de días y también si el nodo se reinicia: la historia está guardada y sólo la escribe con el
  master vivo. Si el master vuelve unos minutos, esa franja a medias no cuenta ni borra la última completa.
- **Un calefactor nunca:** la salida que en el master tiene la Función Calefactor queda **apagada** en respaldo, con
  hora o sin ella y también si el nodo se reinicia. El nodo no sabe qué hay en cada salida: se lo dice el master en el
  latido, y lo guarda. Por eso vale recién **después del primer latido con el master y el nodo actualizados**, y sólo
  para la salida con esa Función: un calefactor puesto como «Otro» se repite. Si volvés a un master anterior, su
  latido no los nombra: el nodo sigue con la última lista que recibió, y no se entera si ahí cambiás una Función.
- La **hora**: con red la toma sincronizada; sin red sigue contando con su reloj.
- **Vuelve la tensión sin red** → el nodo sigue con la **hora estimada**, corrida en lo que duró el corte. El
  riego conserva su respaldo previo: sigue su perfil con esa hora y queda apagado si no tiene ninguna hora.
  El CO₂ queda cerrado y las demás salidas repiten su duty promedio hasta sincronizar. Las dos cosas siguen sin
  límite de días. La hora estimada no se guarda: cada reinicio sin red vuelve a contar desde la última hora real, así
  que reinicios seguidos repiten la misma franja. Un RTC es el upgrade
  para que conserve la hora durante el corte.
- **Potencia sin master** (sin latido durante 180 s): cada latido trae el horario de luces de 24 h, y la Potencia
  lo cuenta con su reloj interno. La franja en curso la termina como estaba: mantiene las luces que
  **ya estaban encendidas** y no prende las que el master tenía apagadas. Al llegar el fin, apaga. Desde el siguiente encendido
  prende y apaga sola: primero la escalera de Lámparas y después el dimmer, con su rampa y el último brillo. Así
  sigue día tras día hasta que vuelva el master, con un desvío de segundos por día. Ese horario vive sólo en
  **RAM**: un reinicio lo pierde, y dimmer y Lámparas quedan **OFF** hasta un latido con hora real. Ni el perfil
  histórico ni una intención guardada encienden ninguna luz. El master no manda el horario en mantenimiento ni sin
  hora real; un master viejo, sin horario, deja sólo mantener lo prendido hasta el plazo de su último latido. Con el
  **master vivo**, mandan sus órdenes; este respaldo no las reemplaza. Un OFF que llega tras 180 s o más sin latidos
  contestados (o hasta 3 min después de que volvieron, si no se la vio prendida) lo cortó la Potencia sola: no entra en
  mantenimiento, queda en el historial como `corte del nodo` y Lámparas vuelve cuando la luz la pide. Si el horario
  estuvo prendido todo ese hueco, la Potencia las conserva: ese OFF sí cuenta como un corte en el equipo.
- **La válvula de CO₂ no se repite en respaldo:** sin master, el nodo no sabe
  si las luces están prendidas ni si corre el extractor asignado, que son condiciones del CO₂ (§5.4).
  Queda cerrada hasta que vuelva el master. Si el master se cae **con la válvula abierta**, la cierra
  el nodo al «CO2 pulso máximo» (de fábrica 30 s, de 1 a 600 s; se ajusta igual que el tope). Tampoco la deja abierta más de «CO2 tope por hora» en
  ninguna ventana de 60 min (de fábrica 120 s, de 1 a 3600 s), aunque el sensor lea de menos: es el techo de dosis
  que no depende del sensor. Cada pulso se acorta al saldo disponible, sin esperar al control de cada segundo.
  Se elige con el caudal que marca el caudalímetro del regulador y se ajusta en la web del
  master, en Equipos › «Avanzado» de la Potencia. El tope y lo que se abrió en la última hora sobreviven al reinicio:
  al volver, el consumo previo sigue contando hasta 61 min. Si reinicia con la válvula abierta, suma como máximo
  un pulso de 30 s y espera 15 min antes de volver a abrir. Después usa sólo el saldo del tope por hora; si ya lo
  agotó, espera a que venza ese consumo. Una reserva guardada por el firmware anterior también sigue contando.
- Un toque a mano en el nodo durante el respaldo dura hasta la franja siguiente, salvo las luces de Potencia:
  «Lámparas» apagada a mano dentro del horario de luz queda **apagada**, también los días siguientes, hasta que vuelva
  el master o la prendas a mano. Prenderla a mano sólo deshace ese apagado: de noche no prende, y vuelve con el
  horario. «Luces dim» sigue el horario.
- **Lámparas apagada cuando vuelve el master:** si el horario estuvo prendido todo el hueco, el master la había visto
  prendida, no pidió ese OFF y el «Prendido» del nodo prueba que no se reinició, es un corte en el equipo: la luz queda
  en mantenimiento, con su aviso, hasta «Reanudar alimentación». Si en un hueco de 3 min o más hubo horas de noche, o si
  se reinició la Potencia o el master, la prende. Si no puede saberlo, no la prende ni entra en mantenimiento: a los
  10 min avisa (§5.10), y la prendés a mano. Pasa cuando el nodo no informa «Prendido» en 90 s o arrancó menos de 2 min
  antes del hueco; cuando en el hueco saltó la hora o cambió el horario; cuando un hueco de menos de 3 min cruzó el
  amanecer; y cuando la alimentación es una «Salida N» común, que el respaldo del nodo también puede apagar. Si la
  conexión se vuelve a perder antes de decidir, sigue siendo el mismo hueco.
- Los **equipos ajenos** quedan como estaban. Salvo una salida de **riego en un Shelly o un
  Tasmota**: se apaga sola al vencer el tope que el master le mandó con el último ON (§4.3, §5.6). Zigbee no.
- Cuando el master vuelve, retoma el control y el nodo deja de repetir.

### 5.9 Datos

- El master guarda en la **SD** los sensores, el estado de cada equipo y los eventos.
- **Cada acción queda registrada con su causa**: qué regla o controlador la disparó. Es barato, y
  es lo que después permite analizar *«qué hizo y por qué»*.
- Desde la web se ve un gráfico corto y se **exporta en CSV**.
- Guardar historia larga y análisis en un servidor es upgrade.

### 5.10 Alertas

- **Telegram desde el master**, que sale a internet sólo para eso.
- **Cómo se leen:** cada aviso abre con ⚠️ («⚠️ CO₂ sin señal»); si sigue activo y se repite, «⚠️ Sigue: …»; al
  resolverse, si había salido, cierra con ✅ y su propio texto («✅ CO₂ volvió tras 7 min sin señal», «✅ Puerta
  cerrada», «✅ Temperatura normal de nuevo»). Lo que escribe una regla con «avisar» sale tal cual, sin ⚠️.
- De fábrica: dispositivo sin señal por N minutos, y bomba sin flujo.
- **Temperatura alta y baja** (Ajustes → Avisos; una instalación nueva arranca en 32 y 15 °C, una que ya existía conserva lo que tenía y en 0 no avisa): si algún sensor de temperatura de la
  sala pasa del límite alto o baja del bajo, avisa con el peor valor y dónde. Se cierra con «✅ Temperatura normal de nuevo» cuando
  lleva 15 min seguidos medio grado adentro del límite: una temperatura que va y viene es un solo aviso. Sirve aunque Canopilot no maneje el aire: mide igual.
- **Humedad alta** (Ajustes → Avisos, 85 % de HR de fábrica, 0 = no avisa; si no, entre 50 y 100): si la lectura principal
  de humedad (la fuente del primer ambiente de humedad) se queda sobre el límite el tiempo del «Desvío sostenido» (15 min
  de fábrica), avisa «Humedad alta: 88 % (límite 85 %)». Se cierra con «✅ Humedad normal de nuevo» 2 puntos adentro del
  límite. No depende del objetivo del ambiente: avisa aunque el objetivo sea alto.
- **Luz en la noche** (Ajustes → Avisos, 10 min de fábrica, 0 = no avisa): sólo con las luces por horario («el master
  las manda») y una fase que tenga noche (de 0 a 24 h de luz, sin llegar a ninguno de los dos). Si durante la noche
  programada, N minutos seguidos, una salida con Función Luz está informada prendida o un sensor de luz marca más que el
  «Apaga con lux» del modo sensor (100 lx de fábrica), avisa qué vio, y distingue la salida informada de la luz medida: «Salida de luz prendida en la noche hace 10 min: <salida>»
  o «Luz detectada en la noche hace 10 min: <sensor> marca 340 lx». Se cierra con «✅ Ya no hay luz en la noche» cuando todo vuelve a oscuro o amanece. Sólo avisa: no
  cambia el control de la luz. Es el olvido típico de un manual sin duración (§5.11). La regla de fábrica «Fuga de luz»,
  con `luces_dim` apagado y más de 1000 lx, corta las lámparas y avisa; el aviso nocturno también cubre una luz manual
  de noche y fugas de 100 a 1000 lx.
  Configurado pero sin hora, con las luces por sensor o con una fase sin noche, no se puede evaluar: Avisos lo dice
  como «No se evalúa: Luz en la noche (motivo)», no como apagado.
  Si una salida no tiene dato fresco, eso no equivale a apagada: si otra fuente fresca indica luz, la cuenta sigue.
  La cuenta se pausa sólo si no hay evidencia fresca de luz y alguna salida o sensor está desconocido; la cuenta y la
  alerta activa se conservan hasta que vuelva a haber evidencia fresca.
- **Luz apagada en su horario** (10 min, fijo): con las luces por horario y fuera de mantenimiento, la alimentación de
  las lámparas informa apagada 10 min seguidos y nadie lo pidió: «Lámparas lleva más de 10 min sin prender en horario de
  luz». Incluye «Preparando luces». Los 10 min cuentan desde que empieza el horario, no desde el anticipo. Una regla o un
  manual que la apagan no avisan, tampoco un nodo sin señal. Si su nodo se reinició y aceptó la orden, el aviso es el de
  ese caso: «Lámparas no prendió después de reiniciarse su nodo…». Si cambiás la salida de alimentación, los 10 min
  empiezan de nuevo. Se cierra con «✅ Lámparas prendió». Sólo avisa: no vuelve a mandar la orden.
- **Reinicios de un nodo** (Ajustes → Avisos, más de 3 por hora de fábrica, 0 = no avisa): cada nodo dice cuánto lleva
  prendido y el motivo de su último arranque. Un reinicio queda en el historial y en la ficha del equipo, con su
  motivo, pero no avisa; muchos en una hora sí. Sirve para saber si un nodo que se corta se reinicia (alimentación,
  brownout, watchdog) o sólo pierde la WiFi.
- **Equipo prendido casi todo el día** (Ajustes → Avisos, 90 % de fábrica, 0 = no avisa; si no, entre 50 y 100): pasada
  la medianoche, cada deshumidificador, humidificador, extractor o calefactor que ayer estuvo prendido ese
  porcentaje del día o más avisa una vez: «Ayer el deshumidificador estuvo prendido 94 % del tiempo: revisá el equipo
  (puede no dar abasto, tener el tanque lleno, una falla o estar apagado)». Con rótulo va el rótulo; el tanque lleno es
  del deshumidificador y el vacío, del humidificador. Se borra a la medianoche siguiente. Lo que el master no vio
  (reinicio, sin hora) cuenta como apagado: un reinicio puede costar el aviso de ese día, nunca agregar uno de más.
- Todo lo demás se arma como regla con la acción «avisar».

- **Sin lectura:** cada clave de sensor vinculada a un dispositivo confirmado, aunque ningún
  controlador la use, genera `sin-lectura:<key>` tras **10 minutos sin recibir un valor finito**.
  El texto es «<equipo> · <sensor> sin lectura hace 10 min» (los minutos desde la última lectura; si equipo y sensor
  se llaman igual, como «CO₂» y «CO2», va uno solo): usa el nombre de la entidad ESPHome si está disponible, y la
  clave en los demás casos. Se cierra con «✅ <nombre> volvió a dar lectura». No incluye salidas, puntos virtuales ni señales derivadas.
- **Arranque y alta:** si nunca hubo una lectura válida, los 10 minutos se cuentan desde la carga
  del vínculo al arrancar o desde su confirmación. No se alerta antes, tampoco por un sensor que
  nunca leyó. Después, se cuentan desde el último valor finito; NaN e infinito no reinician el plazo.
  Un dato finito vencido a los 180 s tiene el mismo plazo de 10 minutos que un NaN.
- Un valor finito **quita la alerta al llegar**. Si el dispositivo está sin señal, se suprime
  `sin-lectura` y queda `sin-senal:<device>`. Editar una configuración sin cambiar el origen conserva
  el plazo; quitar o reasignar el vínculo elimina su vigilancia anterior.
- Usa la anti-repetición de alertas (`alert_repeat_min`, de fábrica 0 = un solo aviso mientras siga activa) y registra
  una fila **EVENT** al activarse y por cada aviso repetido, con la clave de alerta como id y causa.

### 5.11 La web del master

Pensada para el celular: abajo, **Estado**, **Control**, **Gráficos** y **Más**; en la compu, una columna a la
izquierda. Las pantallas:
- **Estado:** fase, mediciones, salidas con quién las maneja, los atajos en una fila de botones, avisos, riego y notas;
- **Control:** **Ambiente** (objetivos y equipos de clima y CO₂), **Reglas**, **Atajos** (hasta 4, con nombre,
  minutos y acciones) y **Tareas** (órdenes guardadas);
- **Gráficos:** curvas, eventos de salidas, estadísticas de día y de noche, y exportar (CSV del día, JSON del rango);
- **Riego:** Hoy, Programas e Instalación;
- **Cámara**, si hay una;
- **Fases:** el plan y el ciclo;
- **Luces** y **Aire**;
- **Equipos:** alta, salidas, sensores virtuales, protecciones y dados de baja;
- **Ajustes:** sala, avisos y Telegram, acceso, respaldo, WiFi del master (sólo en un ESP32), integraciones,
  apariencia, arranque escalonado, diagnóstico e historial.

Paso a paso de cada una: [Usar el master, pantalla por pantalla](../guias/usar-el-master.md).

En una instalación nueva, el usuario es `admin` y la contraseña es `canopilot`, ya activa. Las instalaciones
existentes conservan su configuración de acceso. Cambiala en Ajustes → Acceso.

**Cambiar la WiFi desde la web:** el master se reinicia en la red nueva. Si no logra conectarse (por
ejemplo, clave mal escrita), levanta su propia red WiFi de rescate, protegida con contraseña, para
corregirla desde el celular.

**Manual:** prender o apagar un equipo a mano desde la web le gana a reglas y controladores, con o sin duración. Sin
duración queda así hasta que el usuario toca **AUTO**, así que Estado marca cada salida en manual («Manual · sin
vencimiento» o el tiempo que le queda) y a las 12 h avisa.

**Atajos:** reemplazan la pausa fija de personas; contrato: [ATAJOS.md](ATAJOS.md). De fábrica:
**Estoy en la sala** (15 min, CO₂ apagado) y **Fumigar** (30 min, CO₂, extractor, ventilador y
luz apagados). Cada botón muestra sólo su nombre; el activo queda marcado, con cuenta regresiva.
Tocarlo de nuevo lo para ya; otro botón reemplaza al activo y volver a iniciarlo arranca de cero. No hay Extender.

En **Control › Atajos** se editan nombre, duración (1..1440 min) y acciones por destino existente.
CO₂ y riego sólo se apagan; luz se apaga o se fija al X % si admite brillo; extractor, ventilador,
deshumidificador, humidificador y calefactor se apagan o prenden. Un atajo manda por encima de manual,
reglas y controladores. Al terminar vuelve la automatización sin reproducir órdenes manuales previas.
La pausa de riego corta también la cola. Luz al X % respeta las apagadas y restaura el último nivel
normal al terminar (100 % si nunca se conoció otro), también tras reiniciar. La copia activa persiste aparte de
la configuración: editarla no cambia un atajo que ya está corriendo. Sin hora tras reiniciar retiene
el atajo hasta comparar su fin; registro ilegible mantiene CO₂ pausado hasta pararlo.
Si termina con la luz apagada, conserva el nivel normal pendiente hasta que vuelva a prenderse.
Un nivel sin luz regulable se guarda y queda inactivo: no invalida configuración ni respaldo.
La prohibición de prender CO₂/riego se aplica a la salida física aunque otra Función del atajo o la base
de ventilación la alcance. Un manual con brillo sólo envía DIM a una salida regulable; una lectura
vieja posterior a pararlo no vuelve a armar ese pedido.

**Ventilación:** las salidas con Función Ventilador (`ventilador`) prenden por defecto y la base se reafirma cada tick
(causa «ventilación»). Manual, regla con duración y atajo le ganan; al terminar, vuelve sola.
Apagarla por regla exige duración: sin ella se ignora con un evento, sin pulso de relé.
Un `exhaust_role` desconocido se conserva en configuración y respaldos, pero bloquea CO₂ con un
error visible; la ausencia de salidas para una Función conocida sigue dando por cumplida esa barrera.

**Idioma:** español o inglés. La primera vez usa el del navegador; se cambia en Ajustes › Apariencia › **Idioma**, y
la elección es la misma del sitio y las guías. Cambiarlo recarga la página.

---

## 6. Base y upgrades

| Base (v1) | Upgrade (después, opcional) |
|---|---|
| master + nodos, alta con un toque | un master para varias salas |
| fases con defaults editables | recetas de fase compartibles |
| luces: el master manda o mide | timelapse con la cámara |
| controladores: higrostato, termostato, VPD, CO₂ | varios sensores con «peor punto», estratificación |
| reglas Cuando / Si / Hacer | secuencias con confirmación por sensor |
| riego: bomba + válvulas, flujo sí/no, flotantes del tanque de solución (bajo y vacío) | EC/pH (sin nodo todavía), humedad de sustrato, nivel de tanque continuo |
| potencia: on/off, dim, IR, consumo | relés propios a 220 V |
| respaldo de 48 h en nodos nuestros | RTC en los nodos |
| datos en SD + CSV | servidor con historia y gráficos; Home Assistant |
| alertas por Telegram | control remoto (HA, VPN) |
| — | latch de fuga o riego, pánico, topes de runtime |
| — | asistente: mira los datos, propone y ajusta con límites |
| — | clima exterior por API |

## 7. Lo que no es

- No vende hardware.
- No es military grade: la seguridad extra existe como upgrade, no como peaje de entrada.
- No compite con Home Assistant: la integración está planeada, todavía no existe ([§4.3](#43-equipos-ajenos)).
- No publica un tutorial de algo que no corrió en una instalación real.

## 8. Seguridad de personas

No es upgrade, y se dice una sola vez:
- Con inyección de CO₂ y gente entrando a la sala, se recomienda una **alarma de CO₂ independiente**, con su
  propio sensor, que corte la válvula y avise: es lo único que corta si falla el software o se pega el relé. Sin
  alarma, la válvula va directo a su salida; con alarma, va en serie con la válvula. Canopilot no la reemplaza: cómo se cablea, en
  [HARDWARE.md](HARDWARE.md) y [PUESTA-EN-MARCHA.md](PUESTA-EN-MARCHA.md) §1.8.
- El tutorial base **no hace cablear 220 V** a quien nunca tocó un ESP32 (§5.7).
- El corte por sobrecorriente lo hace la **térmica física**, nunca un ESP32.

