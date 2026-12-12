**Español** · [English](PUESTA-EN-MARCHA.en.md)

# Puesta en marcha

Checklist para poner en marcha una instalación como la de referencia ([HARDWARE.md](HARDWARE.md)), en el orden en
que lo hacés. Cada paso dice qué hacer y qué tenés que ver para darlo por
bueno; si algo no da, pará ahí. Los comandos van en PowerShell, en la carpeta del repo, con ESPHome instalado
([Instalar › Sin navegador](../guias/instalar.md#sin-navegador-grabar-con-esphome)).

⚡ El paso 1 va **sin cargas**: la placa alimentada por el USB (o su fuente de 5 V), y nada
de 220 V en los relés hasta el 1.7.

## 0. Una sola vez, antes de empezar

- [ ] **La web del master anda:** abrí `http://<ip-del-master>:8080/cp/` desde la PC y desde el celular.
  Bien: abre Estado (barra inferior). Si no abre, fijate en el Programador de tareas que corra `Canopilot master`.
  Instalarlo: [Instalar §2](../guias/instalar.md#2-instalá-el-master-en-la-pc).
- [ ] **Primer acceso.**
  - Una instalación nueva pide usuario `admin` y clave `canopilot`.
  - En el primer recorrido, completá **Nombre de la sala (opcional)** o tocá **Ahora no**.
  - **Cambiar clave** abre Ajustes → Acceso, con **Usuario: admin** a la vista. Después de cambiarla, el navegador la
    vuelve a pedir.

  Bien: el nombre queda en la cabecera y entrás con la clave nueva.
- [ ] **IP fija de la PC:** reservá en el router la IP de la PC (`master_ip` en `recipes/secrets.yaml`). Las recetas
  la usan como servidor de hora; si cambia, los nodos caen a `pool.ntp.org`.
- [ ] **`recipes/secrets.yaml`:** copialo de `recipes/secrets.example.yaml` y completá `wifi_ssid` y `wifi_password`
  (red de 2,4 GHz: los ESP32 no ven 5 GHz), `fallback_password` (la clave de la red de rescate de los nodos, §2: de 8 a 64 caracteres) y `ota_password` (8 o más).
  Bien: `tools/flash.ps1` deja de decir "sigue con un valor de ejemplo".
- [ ] **Puerto COM de cada placa:** enchufala por USB y corré `[System.IO.Ports.SerialPort]::GetPortNames()`.
  El que aparece nuevo es el de la placa. En los comandos de abajo va `COMn`: cambialo por ese.

## 1. Banco de la Potencia, sin cargas

**Qué pasos te tocan según la placa:**

- **Waveshare (8DI-8RO, la recomendada, o Relay-6CH):** el banco de
  [Armar el tablero §5](../guias/armar-el-tablero.md#5-con-una-placa-waveshare) en lugar del 1.0 al 1.5b, el 1.6b, el
  1.3 y el 1.4. Después, acá: 1.6, 1.7, 1.7b, 1.7c y 1.8, con los canales y el GPIO del dim de su §5.1 o §5.2 (el mapa
  de esta sección, CH9 a CH12 incluidos, es del devkit).
- **Devkit ESP32 WROOM con módulos de 8 y 4 relés:** todo este paso, en orden. Receta `Nodos/Potencia/potencia.yaml`;
  va por WiFi, sin Ethernet.

Tester en continuidad (con pitido) entre COM y NA del canal que se indica.

- [ ] **1.0 Armar el módulo.** Todo con el ESP32 sin energía y con el
  [PINOUT de la Potencia](../Nodos/Potencia/PINOUT.md) a mano: qué cable va a qué pin. El dim se cablea en 1.7b, y la puerta lleva su 1 kΩ de GPIO35 a 3,3 V: es obligatorio.

  Módulos de disparo en bajo (lo común en los de 8 y de 4): **sacar el jumper JD-VCC** de los dos, VCC del módulo a 3,3 V y JD-VCC a 5 V.
  Así el alto de 3,3 V suelta el relé de verdad. Si el módulo dispara en alto, `reles_invertidos: "false"` en la receta.
- [ ] **1.0b Polaridad del módulo (IN a GND), antes de grabar.** El módulo como en 1.0 pero sin ningún IN conectado al
  ESP32, y el tester en COM–NA de un canal. Energizá el módulo: 5 V en JD-VCC y 3,3 V en VCC, del pin 3V3 del ESP32
  alimentado por USB o de una fuente de banco (GND común). Sin 3,3 V en VCC el lado de los IN queda sin alimentar y el
  puente no prende nada. Puente de un IN a GND del módulo. Bien: ese canal
  cierra (pitido, y el LED del canal prende); al sacar el puente, abre. Eso confirma disparo en bajo, que es lo que
  asume `reles_invertidos: "true"`, el de fábrica en `Nodos/Potencia/potencia.yaml`. Si con IN a GND el canal **no** cierra, el módulo
  es de disparo en alto: poné `reles_invertidos: "false"` antes de grabar.
- [ ] **1.1 Grabar.**
  `powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Potencia/potencia.yaml COMn`
  Bien: compila, graba y el log muestra la IP por WiFi. Anotá la IP. Ctrl+C sale del log. Si Windows no muestra un
  COM: otro cable de datos o el driver ([Instalar §3](../guias/instalar.md#3-grabá-el-primer-clima-desde-el-navegador)).
  Si no conecta, BOOT apretado mientras conecta.
- [ ] **1.2 Arranque en frío.** Sin cargas ni cables, cortá la alimentación, esperá 10 s y volvé. Bien:
  - CH1, CH2, CH3 y CH4 quedan con COM–NA abierto: antes del alta, **Lámparas** no prende, porque el master le da
    permiso sólo a un equipo dado de alta. Las lámparas se prueban en 1.3 y 1.4, después del alta (1.6b);
  - CH5 (Salida 5, extracción) queda con COM–NA abierto;
  - CH6, CH7 y CH9 a CH12 quedan con COM–NA abierto;
  - CH8 tiene COM–NC cerrado con el ESP32 sin energía y **abierto** apenas arranca la receta (relé prendido = ventilación
    parada), hasta que el master mande la ventilación.
- [ ] **1.5 Válvula de CO₂ (CH7).** Sin tensión la válvula es NC y queda cerrada.
  - Prendé "Valvula CO2" en la web del nodo: CH7 cierra COM–NA y, sin tocar nada, **abre sola a los 30 s**.
  - Prendela y reiniciá por OTA, con el comando de 1.3 (más abajo): CH7 queda suelto (abierto) y no vuelve a cerrar solo.
  - Con la válvula en el regulador y sin energía, no pasa gas (es NC).
  - Sin otra condición: la cuidan el pulso de 30 s, el tope por hora y el guardián del master; la alarma de CO₂ independiente es recomendada (§1.8).
- [ ] **1.5b Puerta.** Antes de cablear, con el tester: el switch pita entre las patas que vas a usar con el émbolo apretado
  y no pita suelto (COM–NO). En la web del nodo, "Puerta" dice cerrada con la puerta cerrada y abierta al abrirla 1-2 cm.
  Desenchufá un faston: tiene que leer abierta (la falla queda a la vista). Esto prueba también el 1 kΩ: GPIO35 no
  tiene pull-up propio y, sin la resistencia, puede leer cerrada con el faston suelto. Si lee cerrada, falta la
  resistencia: no sigas hasta poner el 1 kΩ. Si lee al revés (abierta con la puerta cerrada), el switch es NC: cambialo
  por uno NO o tildá «Invertir puerta» en Avanzado (invertida, el faston suelto se lee cerrada). Lo que haga la puerta
  («Puerta corta CO2», el aviso, una regla) viene apagado: prendé sólo lo que quieras.
- [ ] **1.6 Deshumidificador D-30, todavía sin la placa.** Prendelo desde su panel, desenchufalo andando, esperá 10 s
  y enchufalo. Bien: vuelve a arrancar solo, quizás después de la espera del compresor. **Si queda
  apagado, la Salida 6 no lo puede manejar:** no lo cablees ahí.
- [ ] **1.6b Alta de la potencia en Equipos, antes de cablear.** Con el nodo de potencia en la red, en la web del master:
  Más → Equipos. El título de la tarjeta sale del id: `Potencia` si la agregaste por IP con Nombre `Potencia`; `Cp-potencia` si la encontró mDNS, por el `name: cp-potencia` de la receta.
  1. En la tarjeta **Nuevo** de la potencia, tocá **Configurar salidas**.
     Bien: se abre el bloque **Luz** y, debajo, **Salidas**: una fila por CH, con su selector de Función en «Elegí…».
  2. Elegí la **Función** de cada salida, como en la tabla de abajo (siempre revisable). El **Nombre (opcional)** de cada una está en el desplegable «Configurar CH…» de su fila.
     Bien: cada CH de la tabla muestra su Función.
  3. Tocá **Revisar y guardar**. Con Calefactor, la revisión pide tildar «Confirmo que en … está conectado el calefactor»: tildala sólo con el calefactor cableado (1.7); hasta entonces dejá CH9 en «Elegí…» y asignalo después.
     Bien: cada salida figura con su CH y su Función («… / CH5 → Extractor»); las que dejaste en «Elegí…» dicen «sin cambios».
  4. Tocá **Guardar salidas**: con eso la potencia queda dada de alta.
     Bien: aparece «Guardado», la tarjeta deja de estar en **Nuevo** y Estado → Salidas lista las salidas con Función, con el Nombre que les diste o, si queda vacío, el de la Función: Luz, Extractor, Deshumidificador, Ventilador, Calefactor, Humidificador. Una salida sin Función ni Nombre aparece sólo prendida o en manual: la Salida 7 aparece en el paso 3, con la Válvula de CO₂.

  | Entidad | Función |
  |---|---|
  | Luces dim como `luces_dim` | **Luz** (`luz`), en el bloque **Luz**, «Brillo (dimmer)»: el horario la prende y la apaga con la "Rampa luces"; a mano o con un atajo tarda 5 s. "Luces" no aparece: es interna, la usa el respaldo |
  | Salida 5 (CH5) como `extraccion` | **Extractor** (`extractor`) |
  | Lámparas (CH1-CH4) | Cada CH con una lámpara, en la sección **Lámparas** del bloque **Luz** (§3): por ahora dejalos en «Elegí…». **Nunca Luz (`luz`):** es alimentación y sólo se corta por mantenimiento |
  | Salida 6 como `deshumidificador` | **Deshumidificador** (`deshumidificador`) |
  | Salida 7 (CH7) como `co2_valvula` | **Sin Función por ahora:** dejala en «Elegí…»; la **Válvula de CO₂** se elige en el paso 3, después del sensor de CO₂ |
  | Salida 8 como `ventilacion` | **Ventilador** (`ventilador`): prendida salvo que un atajo, un manual o una regla con duración la paren |
  | Salida 9 (CH9) como `salida9` | **Calefactor** (`calefactor`) |
  | Salida 10 (CH10) como `salida10` | **Humidificador** (`humidificador`) |
  | Salida 11 (CH11) como `salida11` y Salida 12 (CH12) como `salida12` | **Sólo manual y reglas** (sin Función): son libres; las maneja una regla (Reglas, en la web del master) o la mano |

- [ ] **1.3 Reinicio, ya con el alta (1.6b).** Un OTA o un reset **apagan las lámparas a propósito** (nunca restauran un ON), igual que en la Waveshare; esta receta
  además **no tiene arranque en caliente**: los 12 relés se sueltan unos segundos. Con CH1-CH4 cerrados, tester con pitido en COM–NA de CH1, y OTA:
  `powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Potencia/potencia.yaml <IP>`.
  Bien: el pitido **se corta** y sigue cortado hasta que el master pide las lámparas; entonces CH1 a CH4 vuelven de a una. Luces dim arranca apagada (DIM a masa por el 2N2222) hasta que
  vuelva la orden de día: las lámparas, cuando el master las pide, rearrancan en oscuro.
- [ ] **1.4 Escalonado desde la web del nodo, ya con el alta.** Abrí `http://<IP>/`. Apagá "Lámparas": CH1-CH4 abren juntos.
  Prendela: vuelven de a una. "Escalonar lámparas" viene tildado: dejalo así. Si el nodo se reinicia, las lámparas
  quedan apagadas (nunca restaura un ON) y vuelven de a una cuando el master las pide.
- [ ] **1.7 Cablear.** Con la placa sin energía y las térmicas bajas: lámparas a CH1-CH4 (NA), DIM al 2N2222
  (1.7b), extractor a CH5 (COM–NA), deshumidificador a CH6, ventilación a CH8 (**COM–NC**), calefactor a CH9 (COM–NA), humidificador a CH10 (COM–NA), lo que vaya en las salidas libres a CH11 y CH12 (COM–NA), válvula a CH7, directo o, si tenés alarma de CO₂, con su contacto en serie (§1.8). El DIM es baja tensión al lado de bornes de 220 V: sin
  pelos sueltos. Subí las térmicas y energizá la placa.
  Bien: las lámparas se conectan de a una **sin prender**, porque el DIM está en corto. En Estado → Salidas
  del master, prendé "Luces dim" (Minutos vacío = 30 min): en 5 s las 4 prenden. Apagalas: se apagan del todo, sin ninguna tenue.
  ⚡ Con el DIM abierto van al 100 %: la térmica y el cable de la sala tienen que bancarlo
  ([cuánto suma](../guias/que-pedirle-al-electricista.md#2-qué-le-pedís)).

- [ ] **1.7b Dim.** Sin energía: 2N2222 en la caja de la potencia
  (`Nodos/Potencia/PINOUT.md`, "Dim por PWM"): base por 1 kΩ a GPIO32 y 10 kΩ de base a emisor; colector al `DIM+`
  (RJ45 pin 3); emisor al `DIM−` (pin 5) y al GND de la placa. Con las lámparas conectadas y "Luces dim" prendida
  (día), bajala desde la página del nodo (`http://<IP de la potencia>/`). Bien: las luces bajan con DIM, y con "Luces
  dim" apagada quedan oscuras. Lo que mide el autor (tensiones, los 16 drivers, la rampa y los lux) está en
  [DESARROLLO › Banco del autor](DESARROLLO.md#banco-del-autor).

- [ ] **1.7c Fuga de luz.** Si el dim falla de noche, las lámparas van al 100 %. Las dos reglas vienen de
  fábrica **pausadas**, armadas para `clima1/bh1750_23/lux` (la luz del primer Clima), `cp-potencia/luces_dim` y
  `cp-potencia/lamparas`. Cada una aparece en Control › Reglas cuando existen sus equipos: activala. Si tu BH1750
  es `_5c` o está en otro Clima, «Fuga de luz» no aparece: tocá **Agregar regla** y armala con estos valores y tu
  sensor de luz.
  - **Fuga de luz:** Cuando el sensor de luz de Clima 1 está por encima de 1000 lx, con la casilla "sostenido =
    rampa de luces + 1 min", y si Luces dim está apagado (condición "un equipo"): Apagar Lámparas (sin duración) y
    avisar "Fuga de luz: corté las lámparas".
  - **Lámparas antes del día:** Cuando las luces se prenden, 5 min antes: Prender Lámparas (sin duración).
  Bien: las dos reglas quedan activas en Control › Reglas. Una configuración guardada conserva sus reglas, aunque
  la lista esté vacía: si venís de una versión anterior y faltan, agregalas con estos valores. Sin master no corren.

- [ ] **1.8 Antes de conectar la garrafa de CO₂.** Sin los dos primeros, la garrafa queda desconectada; el tercero
  es recomendado. La válvula eléctrica no es barrera de personas: es NC y puede quedar trabada abierta.
  - [ ] **Llave manual en la garrafa,** al alcance: cierra con la mano y la garrafa queda cerrada en reposo.
  - [ ] **Caudal y tope por hora:** el caudal, en el caudalímetro del regulador, a la presión de trabajo. Con ese
    caudal, el tope en «CO2 tope por hora» (Más → Equipos, «Avanzado» de la tarjeta de la potencia):
    [la cuenta, en la lección 15](../aprender/15-garrafa-regulador-caudal.md#práctica-leer-el-caudal-y-calcular-tu-tope). Sin el caudal, los ppm por hora no se conocen.
  - [ ] **Alarma de CO₂ independiente, recomendada, armada por quien lo instala:** es lo único que corta la válvula si
    falla el software o se pega el relé, y suena con su propio sensor aunque el master y la potencia estén caídos.
    Sin alarma, CH7 va directo a la válvula. Con alarma, va en serie con el relé de la válvula: su contacto, entre CH7
    y la válvula, cierra sólo con la alarma alimentada y sin disparo. El SCD del Clima no cuenta: es el mismo sensor
    que dosifica. Si tenés alarma, probala con la válvula cableada y **sin garrafa**
    ([cómo](../guias/alarma-co2.md#cómo-se-prueba)):
    - [ ] Alarma alimentada y sin disparo: la válvula abre *(si no abre, la prueba no vale)*.
    - [ ] Alarma disparada (su botón de prueba, sin gas): la válvula no abre.
    - [ ] Alarma desenchufada: la válvula no abre.

    Si alguna no da lo que dice, la garrafa queda desconectada.

## 2. Grabar los otros nodos

Por cada nodo, la primera vez por USB y después por OTA a su IP:
`powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/<Nodo>/<receta>.yaml COMn`, con **BOOT
apretado** mientras esptool conecta (muchas placas devkit no entran solas en modo descarga: HARDWARE §1).

**Alimentación de los nodos:** fuente central de 5 V al pin 5V/VIN de cada uno; la sección del cable, el capacitor y
cuándo va 12 V con buck, en [Qué comprar › Fuentes](../guias/que-comprar.md#fuentes). Para grabar por USB, desenchufá
del nodo el cable de la fuente.

**Clima (Clima 1-3): mismo firmware adaptativo para todos.** Usar [`Nodos/Clima/clima.yaml`](../Nodos/Clima/clima.yaml)
y su [guía con diagramas](../Nodos/Clima/PINOUT.md): entrada 5 V, I2C a 3V3 en SDA GPIO21/SCL GPIO22,
DHT a 5 V mediante BSS138 en GPIO4/16/17, riel 5 V en GPIO35, CO₂ UART TX→GPIO33 y RX→GPIO32, buzzer en GPIO18. BH1750 opcional en el Clima; el SCD de CO₂ va en el tubo, después del SHT (para CO₂ se recomienda el SCD41). No borrar bloques de sensores.
Apagar, conectar y reiniciar para detectar I2C. Temperatura/humedad juntas en el escudo; BH1750 expuesto a la luz.

- [ ] **Dos SHT3x en un Clima:** el segundo necesita ADDR en alto para responder en `0x45` (el primero usa `0x44`).

- **Buzzer.** Módulo activo de 3 pines con su propio transistor: VCC, GND y I/O; el I/O va directo a GPIO18 del Clima, sin BC337.

| Nodo | Receta | Chip | Bien si en la web del nodo (`http://<IP>/`) ves… |
|---|---|---|---|
| Clima 1, 2 y 3 | `Nodos/Clima/clima.yaml` | ESP32 WROOM-32 | Una entidad por canal que haya dado una lectura válida; sin sensores ficticios. Cada SHT y DHT muestra sus propios valores; BH1750 muestra luz si está conectado. Con sensor de CO₂: «CO2 clima_scd4x_62» (o su variante) da ppm a los pocos segundos; «Alarma CO2» apagada. |
| Riego | `Nodos/Riego/riego.yaml` | ESP32 WROOM | Bomba y las zonas, de Zona 1 a Zona 6 (sin agua en el circuito, no las prendas) |
| Riego (tanque de solución) | `Nodos/Riego/riego.yaml` | ESP32 WROOM | Antes de probar: instalar los dos flotantes y tildar «Flotantes instalados» en Más → Equipos, «Avanzado» de la tarjeta del riego (destildado, lo de fábrica, no hay traba ni aviso). Probar cada uno mojando y secando: el sensor en Equipos y el log del nodo tienen que seguir el cambio. Con CORTE seco la bomba no arranca ni queda pendiente, y el log dice «bomba: trabada por tanque de solución vacío» una sola vez; con BAJO seco prende «Tanque de riego bajo» y el riego anda. Al volver CORTE mojado se destraba sola. Cable cortado = seco (falla segura) |

**En la web del master:** Más → Equipos. Bien: cada nodo aparece como tarjeta con la etiqueta **Nuevo**;
el master los encuentra solo por mDNS. Con Equipos vacío, la pantalla dice «Conectá tu nodo; va a
aparecer acá». Mientras Equipos está abierto la lista se vuelve a mirar sola, también con nodos ya dados de alta; **Actualizar lista** mira en el momento. Si alguno no aparece: «Agregar equipo», con
Tipo **ESPHome**, IP y Nombre, y **Agregar**: el master prueba esa dirección y la tarjeta aparece sólo si el equipo
contesta; si no, dice qué revisar y deja lo escrito. La línea «Búsqueda automática (mDNS)» dice si el master está
buscando. Para preparar un equipo todavía apagado: **Avanzado** → **Agregar sin contacto** (queda «pendiente de contacto»).

- [ ] **Chequeo tras grabar:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <IP>`; si marca Nuevo, completá el paso 3 y repetí.

**Si un nodo no conecta a la WiFi** (por ejemplo, con la clave mal escrita), a los 10 min abre su propia red.
Conectate desde el celular y cargá la WiFi. La red se llama como el nodo en su receta (`name:`):
`cp-potencia` (la 8DI-8RO no: va por cable), `cp-riego`, y cada Clima `cp-clima-` seguido de seis letras y números de su
placa. Grabado desde la portada, el Riego también lleva ese sufijo (`cp-riego-a1b2c3`). La clave es `fallback_password`, de `recipes/secrets.yaml`. Grabado desde la portada, la clave es `canopilot`, y
mientras no tenga la WiFi cargada la red está desde que arranca. El detalle, en
[DESARROLLO › Banco del autor](DESARROLLO.md#banco-del-autor).

**La Cámara no tiene esa página:** a los 90 s levanta su red (`cp-camara`), pero no ofrece dónde cargar la WiFi.
Corregí `wifi_ssid` y `wifi_password` en `recipes/secrets.yaml` y volvé a grabarla por USB
([Instalar › Sin navegador](../guias/instalar.md#sin-navegador-grabar-con-esphome)).

## 3. Alta en Equipos

Cada nodo aparece en Más → Equipos como una tarjeta **Nuevo**. La potencia se dio de alta antes, en 1.6b; acá, el resto.
Las Funciones de la tabla son una propuesta, siempre revisable.

- [ ] **Clima, cada uno: registrar sus señales.**
  1. En su tarjeta **Nuevo**, mirá la lista «Señales que se dan de alta»: las que el master reconoce vienen tildadas con **Usar**; tildá las que falten.
     Bien: cada señal tildada muestra su nombre, como en la tabla de abajo.
  2. Tocá **Registrar las N marcadas**.
     Bien: aparece «Guardado» y la tarjeta deja de estar en **Nuevo**.
- [ ] **Riego: la Función de la bomba y de cada zona.**
  1. En su tarjeta **Nuevo**, tocá **Configurar salidas**.
     Bien: cada salida viene con la Función que le da el nodo: **Bomba**, **Zona 1**…
  2. En las zonas que no cableaste, elegí «Nada conectado (queda apagada)». Tocá **Revisar y guardar**.
     Bien: cada salida figura con su Función.
  3. Tocá **Guardar salidas**.
     Bien: aparece «Guardado» y la tarjeta deja de estar en **Nuevo**.
- [ ] **Señales con Función (sensor de luz, flujo, tanque).** En la tarjeta del equipo, **Editar equipo** → **Señales**: elegí la **Función** de la señal, como en la tabla, y tocá **Guardar equipo**.
  Bien: aparece «Guardado».

| Equipo | Entidad | Nombre | Función |
|---|---|---|---|
| Clima 1, 2 y 3 | Canales `clima_<familia>_<dirección>` y `clima_dht_1/2/3` | Automáticos tras confirmar el nodo: por ejemplo `clima1/sht4x_44/temp`, `clima1/sht4x_44/rh`, `clima1/dht_1/temp`. Elegir la fuente principal en Control › Ambiente. | Sin Función automática |
| Cualquier Clima con BH1750 | `Luz clima_bh1750_23` (o `_5c`) | Automático: `clima1/bh1750_23/lux` | Asignar **Sensor de luz** (`luz_sensor`) sólo si se quiere usar para ese ambiente |
| Riego | Bomba, Zona 1 a Zona 6 | `bomba`, `zona1` … `zona6` (sólo las zonas que cableaste) | **Bomba** (`bomba`), **Zona 1** a **Zona 6** (`zona1` … `zona6`) |
| Riego | flujo, si está instalado | `flujo` | **Flujo** (`flujo`) |
| Clima con sensor de CO₂ | CO2 `clima_scd4x_62` (o `clima_scd30_61`, `clima_mhz19_uart`, `clima_s8_uart`), «Alarma CO2», «Calibrar CO2», «Calibracion CO2» | Automático, con sufijo `co2` | Sin Función automática |
| Riego (tanque de solución) | Tanque de riego bajo, Riego trabado por tanque vacío, Flotantes incoherentes | los tres sensores del nodo de riego, con el id que muestra Equipos | **Falla** en los tres. Avisan a los 60 s, una vez por encendido; la traba la maneja el nodo solo |

- Los sufijos `temp`, `rh`, `co2` y `lux` son los que la aplicación entiende. La temperatura y la humedad de
  un mismo lugar tienen que tener el mismo prefijo.
- **Clima virtual:** en Más → Equipos, en "Sensores virtuales", "Agregar sensor virtual", con **Promedio** de los puntos que quieras.
- "Escalonar lámparas" y "Espera entre lámparas" están en Más → Equipos, tarjeta de la potencia, **Configurar salidas**, bloque **Luz**, sección **Lámparas**.
- [ ] **Cada CH con una lámpara, en la sección «Lámparas»,** antes del primer reinicio con las lámparas conectadas:
  1. En la tarjeta de la potencia, **Configurar salidas**, bloque **Luz**: en **Agregar lámpara** elegí cada CH. Pide un
     sensor de luz en la sala; sin él, dice «Falta un sensor de luz en la sala», y cada lámpara va en su CH con Función
     «Luz»: quitala de la lista y elegí esa Función en su CH.
  2. Tocá **Revisar y guardar** y después **Guardar salidas**.

  Bien: la sección dice «Lámparas · N salidas» y los lista. Esos CH son alimentación: el master no los apaga si quedan
  prendidos sin dueño. Las salidas con Función sí se apagan si quedan prendidas sin dueño; las de «Sólo manual y reglas»,
  no (en la API es `"apagar_sin_dueno"` en el link).
- [ ] **Válvula de CO₂, después del sensor.** Con el Clima de CO₂ dado de alta y su lectura en Estado:
  1. En la tarjeta de la potencia, **Configurar salidas**: en el CH donde está cableada (CH7 de fábrica) elegí la Función «Válvula de CO₂». Sin sensor, la opción sale deshabilitada y lleva al Clima.
  2. Tocá **Revisar y guardar**, tildá «Confirmo que en … está conectada la válvula de CO₂» y tocá **Guardar salidas**.

  Bien: la salida muestra la lectura, el borne pedido o confirmado y, si no abre, por qué. Un nodo anterior, sin «Puerto de la válvula CO2», muestra la fila **Valvula CO2**: la Función va ahí.
- **Luces dim lleva la tilde "Regulable"** (Equipos → **Configurar salidas** de la potencia, bloque **Luz**, en la fila «Brillo (dimmer)», sólo con la Función Luz; viene puesta). Con la tilde el master le manda brillo: luz al % de un atajo, nivel manual y reglas de dim. Sin la tilde sólo la prende y la apaga, y un dim de regla va como prender (más de 0 %) o apagar. En la API es `"dimmable"` en el link; un Guardar sin el campo conserva el valor. La rampa del horario se ajusta en Avanzado → Luces → "Rampa luces" de la misma tarjeta (5-3600 s, 60 de fábrica); a mano o con un atajo, una luz regulable tarda 5 s de cualquier nivel a cualquier otro.

- [ ] **Chequeo tras el alta (Registrar, Guardar salidas o Guardar equipo), por nodo:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <IP>` (toma el master de `master_ip` en `recipes/secrets.yaml`; si no, `-Master <ip>:8080`) (con contraseña, la pide sin mostrarla; también acepta `$env:CP_CLAVE`; simulador o nodo sin OTA: `-SinOta`); para resolución mDNS usá `-Nodo nombre.local`.

## 4. Primeras comprobaciones

Con los equipos y la configuración finales. Hacelo desde el celular.

- [ ] Antes del primer ensayo de riego, configurá "Zona max abierta": el valor de fábrica `max=0` bloquea la apertura.

Lo que prueba cada objetivo (el aviso que llega cuando se cae un sensor, el deshumidificador, el calefactor, el riego
de una zona, el ciclo de CO₂ y el horario de las luces) está en el «Comprobar que anda» de su recorrido, y no se
repite acá: [ver temperatura y humedad](../guias/recorrido-clima-y-avisos.md#6-comprobar-que-anda), [humedad](../guias/recorrido-humedad.md#6-comprobar-que-anda), [temperatura](../guias/recorrido-temperatura.md#6-comprobar-que-anda), [riego](../guias/recorrido-riego.md#6-comprobar-que-anda), [CO₂](../guias/recorrido-co2.md#6-comprobar-que-anda) y [luces](../guias/recorrido-luces.md#6-comprobar-que-anda). Acá queda lo del sistema entero.

| Caso | Cómo | Bien si |
|---|---|---|
| Cada nodo aparece | Recorré Más → Equipos y Estado (barra inferior) | ninguna tarjeta queda en **Nuevo**; las lecturas y las Funciones son las del paso 3 |
| Cada objetivo | El «Comprobar que anda» del recorrido de cada uno que armaste | lo que dice cada recorrido |
| Orden manual | Estado → Salidas: en **Lámparas** (sin Función), completá Minutos y tocá **Prender**; después **Apagar**. Minutos vacío = 30 min (en un aire, **Frío** o **Calor**) | prende y apaga; se ve quién lo manda y cuándo vence |
| Reinicio de potencia | OTA como en 1.3, ahora con cargas | las lámparas se apagan a propósito y vuelven escalonadas cuando el master las pide (nunca restaura un ON; la WROOM, además, sin arranque en caliente); el deshumidificador y la válvula hacen lo del banco |
| CO₂ pausado | Estado → Estoy en la sala: completá Minutos, tocá **Pausar** y reiniciá el master | la válvula (`co2_valvula`) queda inhibida también después del reinicio |
| PC caída | Reiniciá la PC | la automatización vuelve sola (tarea `Canopilot master`). Si configuraste el latido, llega el aviso externo ([README del master](../recipes/master/README.md#sin-esp32-el-master-en-una-pc-con-windows)) |
| Configuración descargada | Más → Sistema → Ajustes → Respaldo: **Descargar respaldo** (`http://<ip-del-master>:8080/cp/api/backup`) | baja un JSON con equipos, fases, ambientes y reglas. **Tiene credenciales: guardalo privado** |

Zigbee es opcional y va aparte, después de esto: [Zigbee](ZIGBEE.md).
