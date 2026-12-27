**Español** · [English](avisos.en.md)

# Avisos: qué significa cada uno y qué hacer

Todo lo que el master te muestra como aviso o te manda por Telegram, con el texto como sale, qué quiere decir, qué
hacer y dónde se ajusta o se apaga. Los números de los textos son ejemplos; los umbrales de fábrica son los reales.

Donde dice **Ajustes → Avisos** es **Más → Sistema → Ajustes → Avisos**.

**Ir a:** [1 Dónde los ves](#1-dónde-los-ves-y-cómo-llegan) · [2 De fábrica](#2-qué-viene-prendido-de-fábrica) · [3 Clima](#3-clima) · [4 CO₂](#4-co₂) · [5 Luces](#5-luces) · [6 Riego](#6-riego) · [7 Equipos y red](#7-equipos-y-red) · [8 Aire](#8-aire) · [9 Configuración](#9-configuración) · [10 Si no llega o llega de más](#10-si-no-llega-o-llega-de-más)

## 1. Dónde los ves y cómo llegan

- **En el master:** Estado, tarjeta **Avisos**. Cada aviso activo dice hace cuánto y trae un botón que lleva a la causa
  (**Ver el equipo**, **Ver el ajuste**, **Ver la causa** o **Reasignar**). **Limpiar aviso** (o **Limpiar todos**, con dos o
  más) lo saca de esa vista: no borra el historial ni arregla la causa. **Historial** guarda los últimos que pasaron.
- **Por Telegram:** el texto empieza con ⚠️. Si el aviso sigue activo y se repite, empieza con «⚠️ Sigue:». Cuando se
  resuelve, cierra con ✅ y su propio texto, sólo si el aviso había salido. Los que salen a la vez (en 5 s) van en un
  mismo mensaje, una línea cada uno. Lo que escribe una regla con «avisar por Telegram» sale tal cual, sin ⚠️.
  Telegram siempre los manda en español.
- **Sin Telegram,** la tarjeta dice «Sin Telegram: los avisos quedan sólo acá» con el enlace **Configurarlo**. El paso a
  paso está en [Ver la temperatura y la humedad, y recibir avisos](recorrido-clima-y-avisos.md#5-configurarlo-en-el-master).
  Si dice «Falló el último envío a Telegram», tocá **Revisar**.
- **Qué vigila:** debajo de la lista, las líneas «Vigila: …», «Sin lectura: …» y «No se evalúa: …» dicen qué avisos
  están mirando algo, cuáles no tienen de dónde leer y cuáles están configurados pero no se pueden evaluar (con el
  motivo). En Ajustes → Avisos se suma «Apagados: …».
- **Repetición:** con **Repetir el mismo aviso cada** en 0, un aviso sale una vez mientras siga activo; con un valor,
  se repite cada esos minutos con «⚠️ Sigue:». Si se cierra y vuelve, no sale de nuevo antes de ese tiempo (con 0,
  10 min).
- **Un equipo que desenchufás a propósito:** en Más → Equipos, en su tarjeta, **Pausar avisos** (**1 h**, **8 h**,
  **24 h** o **Hasta reactivar**) calla los avisos de ese equipo y de sus sensores; **Reactivar** los vuelve. Una pausa
  por horas necesita que el master tenga la hora.

## 2. Qué viene prendido de fábrica

**Prendidos:**

- Equipo sin señal, a los 5 min.
- Sensor sin lectura, a los 10 min.
- Luz en la noche, a los 10 min (sólo con las luces por horario y una fase con noche).
- Humedad alta, sobre 85 % de HR durante 15 min.
- Desvío del objetivo, durante 15 min: 5 °C de temperatura, 15 puntos de HR y 500 ppm de CO₂ sobre el objetivo.
- Principal y respaldo que no coinciden (sólo en un sensor virtual con «Miden el mismo aire»): 0,6 °C o 5 % de HR de
  diferencia durante 15 min.
- Nodo que se reinicia más de 3 veces por hora.
- Equipo prendido casi todo el día: que ayer estuvo 90 % del día o más.
- Guardia del CO₂: tope de 2000 ppm y subida de 30 ppm/min con la válvula cerrada.
- Temperatura alta (32 °C) y temperatura baja (15 °C), sólo en una instalación nueva: una que ya existía las conserva
  como estaban (en 0 no avisan).

   ![El buzzer del Clima suena con 5000 ppm o más y calla bajo 4000; el master corta el gas al pasar 2000 ppm y lo suelta bajo 1900](img/histeresis-alarma-co2.svg)
- Sin ajuste, siempre que exista lo que vigilan: manual hace más de 12 h, riego, falla, aire, nombre repetido, salida o
  sensor perdido, fase terminada, lectura descartada, orden no enviada, historial sin guardar, CO₂ que no sube y lámparas que siguen sin prender
  a los 10 min en su horario.

**Apagados** (en 0; los prendés en Ajustes → Avisos):

- Puerta abierta.
- Puerta abierta que corta el gas del CO₂.
- La regla «Fuga de luz» viene como plantilla sin activar: no avisa hasta que la completes y la actives
  ([Usar reglas](usar-reglas.md)).

## 3. Clima

| Aviso | Qué significa y qué hacer | Ajuste |
|---|---|---|
| `Temperatura alta: 31 °C en Clima 1 (avisa desde 30 °C)`. Se cierra con `Temperatura normal de nuevo` | Algún sensor de temperatura de la sala pasó el límite. Mirá la sala y el equipo que la baja. Se cierra medio grado adentro del límite; mientras tanto el texto suma «se cierra bajo …». | Temperatura alta, avisar desde (°C): 0 a 50, 0 apaga |
| `Temperatura baja: 17 °C en Clima 1 (avisa por debajo de 18 °C)`. Se cierra con `Temperatura normal de nuevo` | Lo mismo, hacia abajo. | Temperatura baja, avisar por debajo de (°C): 0 a 50, 0 apaga, menor que la alta |
| `Temperatura sobre el objetivo: 29 °C en Temperatura (objetivo 25 °C) durante 15 min`; también `Temperatura bajo el objetivo`, `Humedad sobre el objetivo` y `Aire seco respecto del objetivo`. Se cierran con `Desvío respecto del objetivo resuelto en …` | La lectura se alejó del objetivo del ambiente más que el margen y no volvió en el tiempo sostenido. Sólo avisa: no cambia ninguna salida. Mirá si el equipo de ese ambiente prende, y su capacidad. | Desvío de temperatura (°C), Desvío de humedad (puntos de HR), Desvío sostenido, avisar tras (min); 0 apaga ese umbral |
| `Humedad alta: 88 % (límite 85 %)`. Se cierra con `Humedad normal de nuevo` | La humedad principal (la del primer ambiente de humedad) se quedó sobre el límite, sea cual sea el objetivo. Se cierra 2 puntos adentro. | Humedad alta (% de HR): 50 a 100, 0 apaga; el tiempo es el de Desvío sostenido |
| `Clima 1 y Clima 2 no coinciden: 0,8 °C y 6 % HR de diferencia` | Dos sensores que miden el mismo aire leen distinto: uno está mal puesto, mojado o dañado. Compará con otro termómetro y revisá [dónde va cada sensor](donde-va-cada-sensor.md). No cambia cuál manda. | Principal y respaldo: diferencia de temperatura (0,1 a 5 °C), de humedad (0,5 a 30 %) y avisar tras (1 a 240 min); en Más → Equipos, el sensor virtual con «Miden el mismo aire: avisar si no coinciden» |
| `Controlador Humedad sin dato válido: apagó sus salidas`. Se cierra con `Controlador Humedad: volvió el dato, retoma el control` | El ambiente se quedó sin lectura y apagó sus salidas (con un corte de menos de 1 min no las toca; el de CO₂ las apaga en el acto). Buscá el aviso de sensor sin lectura o de equipo sin señal. En Control → Ambiente dice «Sin lectura del sensor: no regula». | Edad máxima de una señal (s): 60 a 600 |
| `Lectura descartada fuera de rango: clima1/sht3x_44/rh = -2.000000`. Se cierra con `La lectura volvió al rango válido: …` | El sensor mandó un valor imposible (por ejemplo una humedad negativa) y el master lo ignoró. Revisá el cable y la alimentación del sensor. | Sin ajuste |

## 4. CO₂

| Aviso | Qué significa y qué hacer | Ajuste |
|---|---|---|
| `CO2 sobre el objetivo: 1400 ppm en CO2 (objetivo 900 ppm) durante 15 min` | El CO₂ está más de 500 ppm sobre el objetivo. Sólo por arriba: por debajo no avisa. No cambia ninguna salida. | CO₂ sobre el objetivo (ppm): 0 a 5000, 0 apaga |
| `CO2 bloqueado: la lectura pasó los 2000 ppm. Se desbloquea solo cuando baje de 1900 ppm.` | El master cortó el gas. Ventilá y mirá por qué subió. Se suelta solo al bajar 100 ppm del tope. | Tope de CO2 (ppm): 500 a 2000 |
| `CO2 bloqueado: sube con la válvula cerrada. Cerrá la llave de la garrafa y revisá la válvula y el regulador. Se desbloquea solo cuando deje de subir.` | El CO₂ sube con la válvula cerrada: está pegada o pierde. Cerrá la llave de la garrafa primero. | Subida con la válvula cerrada (ppm/min): 5 a 500 |
| `CO2 bloqueado: el sensor de CO2 repite exactamente el mismo número hace 5 min; puede estar trabado. Se desbloquea solo cuando la lectura se mueva.` | El sensor está congelado y no se sabe cuánto CO₂ hay: corta el gas. Revisá el sensor (cable y alimentación); si sigue igual, cambialo. | Sin ajuste |
| `CO2 bloqueado: el sensor de CO2 da lecturas que saltan sin sentido (¿mojado o dañado?). Se desbloquea solo después de 10 min de lecturas normales.` | El sensor da saltos imposibles. Revisalo (humedad, cable) antes de dejar que vuelva el gas. | Sin ajuste |
| `CO2 desbloqueado: …` (una frase por cada bloqueo de arriba) | El bloqueo terminó y el gas vuelve a estar permitido. Sólo informa. | Sin ajuste |
| `El CO2 está en 380 ppm con la válvula pulsando: ¿garrafa vacía o llave cerrada?` | Con luz y la puerta cerrada, hay menos CO₂ que afuera la válvula pulsó en los últimos 20 min y no está subiendo: no está entrando gas. Con una garrafa nueva se cierra al pasar los 420 ppm. Revisá la garrafa y la llave; si las dos están bien, calibrá el sensor. | Sin ajuste |
| `El CO2 no sube con los pulsos hace 1 h: ¿garrafa vacía, llave cerrada, regulador chico o la sala pierde?` | El gas se manda y el CO₂ no sube. Revisá la garrafa, la llave, el regulador y que la sala no pierda. | Sin ajuste |
| «Puerta abierta» que corta el gas | Con la puerta abierta o sin informar, el master corta el gas pero no manda aviso: lo ves en la válvula, que dice «No abre: CO2 bloqueado: la puerta lleva N min abierta, así que no entra gas…». | Puerta abierta, cortar el gas tras (min, 0 = nunca): 0 a 60, 0 apaga |
| `Sensor de CO₂ sin calibrar: Avanzado del equipo → Calibrar CO2`, o `La última calibración no tomó: la lectura no fue a ~400 ppm` | Calibrá al aire libre: [Armar el Clima](armar-el-clima.md). | Sin ajuste |
| `Menos de 400 ppm` o `Más de 1500 ppm`, en la tarjeta de CO₂ de Estado | La lectura está fuera de lo que se espera en una sala. Se explica solo; si es siempre así, calibrá. | Sin ajuste |

## 5. Luces

| Aviso | Qué significa y qué hacer | Ajuste |
|---|---|---|
| `Salida de luz prendida en la noche hace 10 min: Lámparas`, o `Luz detectada en la noche hace 10 min: Clima 1 marca 340 lx`. Se cierra con `Ya no hay luz en la noche` | En la noche de la fase, una luz informa prendida o el sensor de luz marca más que «Apaga con lux». Casi siempre es un manual olvidado o una fuga de luz. Sólo avisa. | Luz en la noche, avisar tras (min): 0 a 240, 0 apaga |
| `No se evalúa: Luz en la noche (sin hora)`, `(las luces no van por horario)` o `(la fase no tiene noche)` | Está configurado pero no se puede mirar: falta la hora, las luces van por sensor o la fase tiene luz las 24 h o ninguna. | Luces (el modo); Fases |
| `Lámparas lleva más de 10 min sin prender en horario de luz`. Se cierra con `Lámparas prendió` | El nodo dice que las lámparas están apagadas y nadie lo pidió. Prendelas desde la web del nodo; si no prenden, revisá la Potencia y su alimentación. Sólo avisa. | Sin ajuste |
| `Fuga de luz: corté las lámparas` | La regla «Fuga de luz» cortó las lámparas porque el sensor de luz pasó de 1000 lx. Buscá por dónde entra luz. Sólo sale si completaste y activaste la regla. | Control → Reglas |
| `Luces sin respuesta` | El equipo informa un estado distinto del que el master pidió. Revisá el equipo y su alimentación. | Sin ajuste |
| `Luces sin confirmar` | El master no sabe cómo están las luces. Mirá que el equipo tenga señal. | Sin ajuste |
| `Luces en manual` o `Luces fuera del horario` | Las luces están distintas de lo que pide el horario: a mano (volvé a automático) o por otra causa (atajo, regla). | Sin ajuste |
| `Luces apagadas por …` | Un atajo las tiene apagadas; la frase dice cuál. | Control → Atajos |
| `Luces en espera de hora confiable` o `Apagado de luces en …` | El master no tiene una hora confiable y no puede seguir el horario. Con «Apagado de luces en …» dice cuánto falta para que se apaguen; con la otra frase todavía no puede decirlo. Se arregla cuando el master recupera la hora. | Sin ajuste |
| `Alimentación cortada · Vuelve al horario en …` o `Alimentación cortada (mantenimiento) · Tocá Reanudar` | Se cortaron las lámparas para trabajar en la sala. **Reanudar** vuelve al horario. | Luces |

## 6. Riego

| Aviso | Qué significa y qué hacer | Ajuste |
|---|---|---|
| `Sin flujo a mitad de riego (zona 2)` | Había flujo y dejó de haber: el master cortó la corrida. Revisá el tanque, la bomba y las mangueras. | Riego → Instalación → Caudal y chequeo de flujo → Chequeo de flujo (s), Caudal mínimo |
| `La bomba prendió y no hubo flujo (Bomba)`, o `La válvula abrió y no hubo flujo (Zona 2)` | Pasó el chequeo y la señal de flujo nunca llegó. Tanque vacío, bomba sin cebar, llave cerrada o sensor de flujo mal. | Chequeo de flujo (s), de 5 a 120; de fábrica 15 |
| `La válvula de la zona 2 no confirmó` | El master mandó abrir y el nodo no confirmó a tiempo. Mirá que el nodo de riego tenga señal. | Sin ajuste |
| `Riego cortado (zona 2): el nodo no confirmó la válvula abierta en 120 s`, o `…la bomba apagada en …`, o `…bomba sin válvula abierta (…)` | El riego se cortó por seguridad: el nodo no respondió, o la bomba pedía agua sin válvula abierta. Revisá la conexión del nodo y probá la zona. | Sin ajuste |
| `Venció la espera del apagado de la bomba. Se ordena cerrar la válvula sin confirmación.` | La bomba no confirmó que se apagó y el master cerró la válvula igual. Mirá la bomba a ojo: si sigue prendida, cortala. | Sin ajuste |
| `Se canceló la cola de riego (2 zonas): no se confirmó el cierre de la zona anterior ni el apagado de su bomba.` | Las zonas que esperaban no riegan hasta que el nodo confirme. Revisá el nodo y volvé a regar. | Sin ajuste |
| `Se canceló la reanudación del riego (zona 2): no se confirmó el apagado de la bomba. La zona sigue en pausa.` | No se pudo reanudar. Mirá la bomba y tocá **Reanudar** en Riego → Hoy, o **Parar riego**. | Sin ajuste |
| `Riego en pausa hace 1 h` | El riego quedó pausado una hora. **Reanudar** o **Parar riego** en Riego → Hoy. | Sin ajuste |
| `No se pudo guardar la marca del turno de riego; no se inicia.` | El master no pudo guardar la marca de que ese turno empezó, y no lo inicia para no regar dos veces. Podés regar a mano desde Riego → Hoy. | Sin ajuste |
| `El riego perdió su límite: Riego reporta 0 s y el máximo pedido era 120 s` | El nodo de riego informa 0 s de tiempo máximo con la válvula abierta y habías pedido más. Cuando el nodo vuelve a conectar, el master se lo manda de nuevo; se cierra con `El riego recuperó su límite`. | Sin ajuste |
| `Interrumpido por reinicio`, en la pantalla Riego, con la zona y la última etapa confirmada | El master se reinició con un riego en curso y no lo retoma solo. Mirá el estado de la zona y volvé a regar. | Sin ajuste |
| `Tanque de riego bajo`, `Riego trabado por tanque vacío` o `Flotantes incoherentes` | Los flotantes del tanque de solución avisan, tras 60 s. Rellená el tanque o revisá los flotantes ([Regar una zona](recorrido-riego.md)). Se cierran con `…: normal de nuevo`. | Sin ajuste; la Función **Falla** de cada sensor, en Más → Equipos |

## 7. Equipos y red

| Aviso | Qué significa y qué hacer | Ajuste |
|---|---|---|
| `Clima 1 sin señal`. Se cierra con `Clima 1 volvió tras 7 min sin señal` | El master no oye al equipo hace más del tiempo configurado. Revisá su alimentación y la WiFi ([Cortes de luz y de WiFi](cortes-de-luz-y-wifi.md)). Si lo desenchufaste a propósito: **Pausar avisos**. | Equipo sin señal, avisar tras (min): 1 a 60 |
| `Clima 1 · Temperatura sin lectura hace 12 min`. Se cierra con `Clima 1 · Temperatura volvió a dar lectura` | El equipo responde pero ese sensor no manda valor: cable o sensor. No sale si el equipo está sin señal. | Sensor sin lectura, avisar tras (min): 1 a 120 |
| `Clima 1 se reinició 4 veces en la última hora (último motivo: …). Revisá la alimentación y el cable del nodo; cada reinicio está en su ficha, en Equipos.` | El nodo se cae y arranca de nuevo: casi siempre la fuente o el cable. Cada reinicio, con su motivo, está en su tarjeta. | Nodo que se reinicia: avisar con más de (por hora): 0 a 60, 0 apaga |
| `Clima 1 perdió el sensor configurado: …` o `Potencia perdió la salida asignada: …` | El equipo ya no informa una señal o una salida que tenías asignada. **Reasignar** abre el equipo para asignarla de nuevo. | Sin ajuste |
| `orden no enviada: Deshumidificador …` | El master no pudo mandar la orden a esa salida. Mirá que el equipo tenga señal. Se cierra cuando una orden sale. | Sin ajuste |
| `Nombre repetido: cp-clima en <IP nueva>, ya está en <IP registrada>` | Dos equipos de la red anuncian el mismo nombre. **Ver el equipo** abre el que ya estaba registrado; cambiale el nombre a uno de los dos. | Sin ajuste |
| `Deshumidificador está en manual hace más de 12 h` | Una salida quedó prendida o apagada a mano. Tocá **AUTO** en Estado. | Sin ajuste |
| `Ayer el deshumidificador estuvo prendido 94 % del tiempo: revisá el equipo (puede no dar abasto, tener el tanque lleno, una falla o estar apagado)` | Sale una vez, al empezar el día. Revisá el tanque y que el equipo alcance. Vale para deshumidificador, humidificador, extractor y calefactor. | Equipo prendido casi todo el día, avisar desde (% del día): 50 a 100, 0 apaga |
| `Puerta abierta hace 15 min`. Se cierra con `Puerta cerrada` | La puerta lleva abierta más del tiempo. | Puerta abierta, avisar tras (min): 0 a 240, 0 apaga |
| El nombre del sensor, por ejemplo `Tanque de riego bajo` | Un sensor con la Función **Falla** se activó y siguió así 60 s. Se cierra con `…: normal de nuevo`. | La Función, en Más → Equipos |
| `El historial no se puede guardar en el disco: 35 filas en memoria` (o `en la tarjeta SD`). Se cierra con `El historial se volvió a guardar` | El master sigue controlando y guarda las filas en memoria hasta que el disco las acepte; si se reinicia antes, se pierden. Cerrá el CSV si lo tenés abierto en Excel, y mirá que el disco no esté lleno o la tarjeta floja. | Sin ajuste |
| `Se perdió 1 fila del historial: la tarjeta SD no la aceptó y no entró en la memoria` (o `el disco`) | Ese dato no queda en el CSV. El control sigue igual y el aviso se cierra solo a la hora. Mirá que el disco no esté lleno o la tarjeta floja. | Sin ajuste |
| `El master arrancó a las 14:32; último registro ayer a las 23:10` | El master se reinició. Sólo informa y queda en el historial. | Sin ajuste |

## 8. Aire

Estos avisos salen de la página Aire ([Controlar el aire acondicionado](recorrido-aire.md)). Los trae el master en
español.

| Aviso | Qué significa y qué hacer | Ajuste |
|---|---|---|
| `Emergencia: el canopy promedió 31 °C en 10 min. Pedí Frío con consigna de 18 °C y le reenvié ON. Revisá que el aire esté prendido y enfriando.` | La canopia llegó a la temperatura de emergencia y el master le pide frío con la consigna mínima del equipo. Fijate que el aire esté prendido y enfriando. | Aire → Ajustes del control → Seguridad → Emergencia si la canopia llega a (°C), Mirando los últimos (min) |
| `Alarma de temperatura: el canopy promedia 33 °C. Revisá el aire ya: que esté prendido, en frío y que el equipo enfríe.` | La canopia pasó la alarma. Andá a la sala. | Alarma si llega a (°C) |
| `El aire está en su mínima, 20 °C, y el canopy sigue en 22,7 °C; objetivo 22 °C` | En Dinámico, la consigna ya está en la mínima y la canopia no bajó en unos 90 min. El master no la puede bajar más: la mínima se cambia en Aire. | Consigna mínima (°C) |
| `El aire está enfriando pero no le da la potencia`, `El aire no está enfriando: revisá que reciba la señal (prendido, en Frío, LED)` o `El aire no logra bajar la temperatura. Puede que no reciba la señal (…) o que no le dé la potencia` | En Dinámico, la canopia no bajó en unos 90 min aunque el master bajó la consigna 3 °C o más. El primero dice que el equipo enfría pero no alcanza; el segundo, que no está enfriando; el tercero es cuando no se puede saber (sin la sonda de la rejilla, o con una diferencia intermedia). | Sin ajuste |
| `Sin dato del canopy: el aire quedó en 24 °C`, o `…el nodo no informó la consigna` | No hay temperatura de la canopia y el aire sigue en la última consigna. Revisá los sensores. | Aire → Ajustes del control → Sensores de la canopia |
| `El aire no obedece: el equipo perdió el protocolo «…» (pasa si se corta la luz poco después de configurarlo). Abrí Aire, tocá «Cambiar protocolo» y repetí la prueba.`, o `…tiene otro protocolo o tipo que el confirmado…` | Después de 2 min, el master ve que el nodo no tiene el protocolo que confirmaste. En Aire, **Cambiar protocolo**, elegilo de nuevo y repetí la prueba. | Sin ajuste |
| `El aire quedó sin control: el equipo no informa su protocolo hace 10 min. Revisá su WiFi y reinicialo.` | El nodo responde, pero el master no recibió su protocolo o su tipo. Mientras tanto no le manda consigna. Revisá la señal WiFi del nodo y reinicialo. | Sin ajuste |
| `Hay 2 salidas con rol Aire y el master maneja una sola («…»). Quedan sin control: «…». Sacales el rol Aire en Equipos.` | Hay más de un equipo con la Función Aire; el master maneja uno. Sacale esa Función a los demás en Más → Equipos. | Sin ajuste |
| `Lectura del canopy apartada de los demás puntos: Clima 3` | Con tres o más sensores de la canopia, uno lee muy distinto de los otros y se deja afuera del promedio. Revisá ese sensor. | Aire → Ajustes del control → Sensores de la canopia |

Los textos de la página Aire, bajo «Ahora», están en
[¿Cómo controlo el aire acondicionado de mi sala? §8](recorrido-aire.md#8-si-no-anda).

## 9. Configuración

| Aviso | Qué significa y qué hacer | Ajuste |
|---|---|---|
| `La fase Floración terminó su duración y no tiene fase siguiente` | El plan se quedó sin fase: sigue con la última. En Fases, elegí la **Siguiente fase** o alargá la duración. | Más → Cultivo → Fases |

## 10. Si no llega o llega de más

- **No llega ninguno por Telegram.** Revisá «Sin Telegram…» en Estado y el estado del envío en Ajustes → Avisos; el paso a
  paso está en [Ver la temperatura y la humedad, y recibir avisos](recorrido-clima-y-avisos.md#7-si-no-anda).
- **Llega el mismo una y otra vez.** Con **Repetir el mismo aviso cada** en 0 sale una vez mientras siga activo; un valor
  mayor lo repite con «⚠️ Sigue:».
- **Llega uno que no querés.** Poné en 0 su ajuste, o **Pausar avisos** del equipo.
- **No llega uno que esperabas.** Mirá «Apagados» y «No se evalúa» en Ajustes → Avisos: dicen si está apagado o por qué
  no se puede mirar.

## Seguí en

- [¿Cómo veo la temperatura y la humedad, y recibo avisos?](recorrido-clima-y-avisos.md).
- [Usar reglas](usar-reglas.md), para un aviso propio.
- [13 · La web del master, primeros pasos](../aprender/13-web-del-master.md).
- [Todas las guías](README.md).
