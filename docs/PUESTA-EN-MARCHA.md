**Español** · [English](PUESTA-EN-MARCHA.en.md)

# Puesta en marcha

Checklist para poner en marcha una instalación como la de referencia ([HARDWARE.md](HARDWARE.md)), en el orden en
que lo hacés. Cada paso dice qué hacer y qué tenés que ver para darlo por
bueno; si algo no da, pará ahí. Los comandos van en PowerShell, en la carpeta del repo, con ESPHome instalado
([Instalar › Sin navegador](../guias/instalar.md#sin-navegador-grabar-con-esphome)). Es la puesta en marcha completa de la
instalación de referencia: la primera vez, empezá por [Instalar](../guias/instalar.md).

⚡ El paso 1 va **sin cargas**: la placa alimentada por el USB (o su fuente de 5 V), y nada
de 220 V en los relés hasta el 1.7.

Si grabaste desde el navegador ([Instalar §3](../guias/instalar.md#3-grabá-el-primer-clima-desde-el-navegador)): salteá en el 0 el `secrets.yaml` y el puerto COM, y los comandos de grabar (1.1, §2) y `bringup.ps1`; seguí con el [checklist](../guias/checklist-puesta-en-marcha.md). Un módulo que dispara en alto no anda con ese grabado: [Armar el tablero §6.1](../guias/armar-el-tablero.md#61-el-esp32-y-los-módulos-cableados).

**Ir a:** [0 Antes de empezar](#0-una-sola-vez-antes-de-empezar) · [1 Banco de la Potencia](#1-banco-de-la-potencia-sin-cargas) · [2 Grabar los otros nodos](#2-grabar-los-otros-nodos) · [3 Alta en Equipos](#3-alta-en-equipos) · [4 Primeras comprobaciones](#4-primeras-comprobaciones)

**Pasos del banco (§1):** [1.0](#paso-1-0) · [1.0b](#paso-1-0b) · [1.1](#paso-1-1) · [1.2](#paso-1-2) · [1.3](#paso-1-3) · [1.3b](#paso-1-3b) · [1.4](#paso-1-4) · [1.4b](#paso-1-4b) · [1.5](#paso-1-5) · [1.6](#paso-1-6) · [1.7](#paso-1-7) · [1.7b](#paso-1-7b) · [1.8 antes de la garrafa de CO₂](#paso-1-8)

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
  Bien: `tools/flash.ps1` deja de decir «sigue con un valor de ejemplo».
- [ ] **Puerto COM de cada placa:** enchufala por USB y corré `[System.IO.Ports.SerialPort]::GetPortNames()`.
  El que aparece nuevo es el de la placa. En los comandos de abajo va `COMn`: cambialo por ese.

## 1. Banco de la Potencia, sin cargas

**Qué pasos te tocan según la placa:**

- **Waveshare (8DI-8RO, la recomendada, o Relay-6CH):** el banco de
  [Armar el tablero §5](../guias/armar-el-tablero.md#5-con-una-placa-waveshare) en lugar del 1.0 al 1.3b, el 1.4b, el
  1.5 y el 1.6. Después, acá: 1.4, 1.7, 1.7b y 1.8, con los canales y el GPIO del dim de su §5.1 o §5.2 (el mapa
  de esta sección, CH9-CH12 incluidos, es del devkit).
- **Devkit ESP32-WROOM-32 con módulos de 8 y 4 relés:** todo este paso, en orden. Receta `Nodos/Potencia/potencia.yaml`;
  va por WiFi, sin Ethernet.

Tester en continuidad (con pitido) entre COM y NA del canal que se indica.

- [ ] <a id="paso-1-0"></a>**1.0 Armar el módulo.** Todo con el ESP32 sin energía y con el
  [PINOUT de la Potencia](../Nodos/Potencia/PINOUT.md) a mano: qué cable va a qué pin. Con los dos módulos (8 + 4), el de 4 lleva CH1-CH4 (las lámparas) y el de 8, CH5-CH12; con uno solo, el de 8 va en CH1-CH8 y el de 4, en CH1-CH4. El 2N2222 del dim (PINOUT, «Dim por PWM») y el 1 kΩ de la puerta, de GPIO35 a 3,3 V (obligatorio), van en la placa de baja tensión antes del 1.3; los cables del DIM a las lámparas, en 1.7.

  Módulos de disparo en bajo (lo común en los de 8 y de 4): **sacar el jumper JD-VCC** de los dos, VCC del módulo a 3,3 V y JD-VCC a 5 V.
  Así el alto de 3,3 V suelta el relé de verdad. Si el módulo dispara en alto, `reles_invertidos: "false"` en la receta.
- [ ] <a id="paso-1-0b"></a>**1.0b Polaridad del módulo (IN a GND), antes de grabar.** El módulo como en 1.0 pero sin ningún IN conectado al
  ESP32, y el tester en COM–NA de un canal. Energizá el módulo: 5 V en JD-VCC y 3,3 V en VCC, del pin 3V3 del ESP32
  alimentado por USB o de una fuente de banco (GND común). Sin 3,3 V en VCC el lado de los IN queda sin alimentar y el
  puente no prende nada. Puente de un IN a GND del módulo. Bien: ese canal
  cierra (pitido, y el LED del canal prende); al sacar el puente, abre. Eso confirma disparo en bajo, que es lo que
  asume `reles_invertidos: "true"`, el de fábrica en `Nodos/Potencia/potencia.yaml`. Si con IN a GND el canal **no** cierra, el módulo
  es de disparo en alto: poné `reles_invertidos: "false"` antes de grabar.
- [ ] <a id="paso-1-1"></a>**1.1 Grabar.**
  `powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Potencia/potencia.yaml COMn`
  Bien: compila, graba y el log muestra la IP por WiFi. Anotá la IP. Ctrl+C sale del log. Si Windows no muestra un
  COM: otro cable de datos o el driver ([Instalar §3](../guias/instalar.md#3-grabá-el-primer-clima-desde-el-navegador)).
  Si no conecta, BOOT apretado mientras conecta.
- [ ] <a id="paso-1-2"></a>**1.2 Arranque en frío.** Sin cargas ni cables, cortá la alimentación, esperá 10 s y volvé. Bien:
  - CH1, CH2, CH3 y CH4 quedan con COM–NA abierto: antes del alta, **Lámparas** no prende, porque el master le da
    permiso sólo a un equipo dado de alta. Las lámparas se prueban en 1.5 y 1.6, después del alta (1.4b);
  - las salidas en NA quedan con COM–NA abierto. Una con «Salida N NC» prendido en la web del nodo es NC: mirá cuáles hay antes de cablear (se cambia en el master: Equipos › Configurar CHN › Contacto);
  - una salida en NC tiene COM–NC cerrado con el ESP32 sin energía y **abierto** apenas arranca la receta (relé prendido = carga
    parada), hasta que el master la mande. Con la receta andando su COM–NA está **cerrado** (pita).
- [ ] <a id="paso-1-3"></a>**1.3 Válvula de CO₂.** La válvula es NC (sin tensión queda cerrada) y su CH va en NA: con «Salida N NC» tildado quedaría abierta sin energía.
  - Prendé «Valvula CO2» en la web del nodo: su CH (el puerto que elegiste en «Puerto de la válvula CO2», en la web del nodo) cierra COM–NA y, sin tocar nada, **abre sola a los 30 s**.
  - Prendela y tocá **Reiniciar** en la web del nodo: queda suelto (abierto) y no vuelve a cerrar solo; «Valvula CO2» no vuelve a abrir hasta 15 min después.
  - Con la válvula en el regulador y sin energía, no pasa gas (es NC).
  - Sin otra condición: la cuidan el pulso de 30 s, el tope por hora y el guardián del master; la alarma de CO₂ independiente es recomendada (§1.8).
- [ ] <a id="paso-1-3b"></a>**1.3b Puerta.** Antes de cablear, con el tester: el switch pita entre las patas que vas a usar con el émbolo apretado
  y no pita suelto (COM–NO). En la web del nodo, «Puerta» dice cerrada con la puerta cerrada y abierta al abrirla 1-2 cm.
  Desenchufá un faston: tiene que leer abierta (la falla queda a la vista). Esto prueba también el 1 kΩ: GPIO35 no
  tiene pull-up propio y, sin la resistencia, puede leer cerrada con el faston suelto. Si lee cerrada, falta la
  resistencia: no sigas hasta poner el 1 kΩ. Si lee al revés (abierta con la puerta cerrada), el switch es NC: cambialo
  por uno NO o tildá «Invertir puerta» en la web del nodo (invertida, el faston suelto se lee cerrada). Lo que haga la puerta
  («Puerta corta CO2», el aviso, una regla) viene apagado: prendé sólo lo que quieras.
- [ ] <a id="paso-1-4"></a>**1.4 Deshumidificador, todavía sin la placa.** Prendelo desde su panel, desenchufalo andando, esperá 10 s
  y enchufalo. Bien: vuelve a arrancar solo, quizás después de la espera del compresor. **Si queda
  apagado, ninguna salida lo puede manejar:** no lo cablees a la Potencia.
- [ ] <a id="paso-1-4b"></a>**1.4b Alta de la Potencia en Equipos, antes de cablear.** Con la Potencia en la red, en la web del master:
  Más → Equipos. El título de la tarjeta sale del id: `Potencia` si la agregaste por IP con Nombre `Potencia`; `Cp-potencia` si la encontró mDNS, por el `name: cp-potencia` de la receta.
  Los pasos son los del [alta de una Potencia o un Riego](#alta-potencia-riego) (§3); acá, lo propio de la Potencia:
  1. **Configurar salidas.**
     Bien: se abre el bloque **Luz** y, debajo, **Salidas**: una fila por CH, con su selector de Función en «Elegí…».
  2. Elegí la **Función** de cada salida, como en la tabla de abajo (siempre revisable). El **Nombre (opcional)** de cada una está en el desplegable «Configurar CH…» de su fila.
     Bien: cada CH de la tabla muestra su Función.
  3. **Revisar y guardar.** Con Calefactor, la revisión pide tildar «Confirmo que en … está conectado el calefactor»: tildala sólo con el calefactor cableado (1.7); hasta entonces dejá esa salida en «Elegí…»: se asigna en §3.
     Bien: cada salida figura con su CH y su Función («… / CH*n* → *Función*»); las que dejaste en «Elegí…» dicen «sin cambios».
  4. **Guardar salidas.**
     Bien: lo mismo que en el alta y, además, Estado → Salidas lista las salidas con Función, con el Nombre que les diste o, si queda vacío, el de la Función: Luz, Extractor, Deshumidificador, Ventilador, Calefactor, Humidificador. Una salida sin Función ni Nombre aparece sólo prendida o en manual: la salida de la Válvula de CO₂ aparece en §3.

  | Entidad | Función |
  |---|---|
  | Lámparas (CH1-CH4) | Vienen en la sección **Lámparas** del bloque **Luz**: dejalas ahí (el grupo se completa en §3). Mientras estén en esa sección, **nunca Luz (`luz`)**: es alimentación y la maneja el master (§3) |
  | Salida 5 a Salida 12 (CH5-CH12) | **La Función de lo que vas a cablear en cada una**; las que no uses, en «Elegí…». La **Válvula de CO₂** se elige en §3, después del sensor de CO₂ |
  | Luces dim como `luces_dim` | **Luz** (`luz`), en el bloque **Luz**, «Brillo (dimmer)»: el horario la prende y la apaga con la «Rampa luces»; a mano o con un atajo tarda 5 s. «Luces» no aparece: es interna, la usa el respaldo |

  Ninguna salida tiene un equipo fijo. Las Funciones que hay: **Luz**, **Extractor**, **Deshumidificador**,
  **Humidificador**, **Calefactor**, **Ventilador** (prendida salvo que un atajo, un manual o una regla con duración la
  paren) y **Válvula de CO₂**; para cualquier otra cosa, **Otro**, con el Nombre que le pongas. Una salida sin Función
  queda para manual y reglas (Reglas, en la web del master).

- [ ] <a id="paso-1-5"></a>**1.5 Reinicio, ya con el alta (1.4b).** Un reinicio o un OTA **apagan las lámparas a propósito** (nunca restauran un ON), igual que en la Waveshare; esta receta
  además **no tiene arranque en caliente**: los 12 relés se sueltan unos segundos. En la web del nodo (`http://<IP>/`), prendé
  «Lámparas» (antes del alta no prende: el master le da permiso sólo a un equipo dado de alta). Con CH1-CH4 cerrados, tester con pitido en COM–NA de CH1, tocá **Reiniciar** en la misma web.
  Bien: el pitido **se corta** y no vuelve: «Lámparas» queda apagada. Hasta §3 las lámparas se prenden desde la web del
  nodo; después, las pide el master.
- [ ] <a id="paso-1-6"></a>**1.6 Escalonado desde la web del nodo, ya con el alta.** Abrí `http://<IP>/`. Prendé «Lámparas»: CH1-CH4 cierran de a una
  («Espera entre lámparas»: 60 s de fábrica). Apagala: abren juntos. «Escalonar lámparas» viene tildado: dejalo así.
- [ ] <a id="paso-1-7"></a>**1.7 Cablear.** Con la placa sin energía y las térmicas bajas: lámparas a CH1-CH4 (NA) o, mejor, el contactor o el SSR que las prende ([16](../aprender/16-cargas-grandes-contactor.md#teoría-mínima)), el DIM al 2N2222 (colector al `DIM+`,
  RJ45 pin 3; emisor al `DIM−`, pin 5), válvula (si usás CO₂) al puerto que elegiste en «Puerto de la válvula CO2», directo o, si tenés alarma de CO₂, con su contacto en serie (§1.8), y cada equipo en la salida a la que le diste su Función: en COM–NA o COM–NC, como lo elegiste en el master. El DIM es baja tensión al lado de bornes de 220 V: sin
  pelos sueltos. Subí las térmicas y energizá la placa.
  Bien: las lámparas no prenden: «Lámparas» arranca apagada (1.5).
  ⚡ Con el DIM abierto van al 100 %: la térmica y el cable de la sala tienen que bancarlo
  ([cuánto suma](../guias/que-pedirle-al-electricista.md#2-qué-le-pedís)).

- [ ] <a id="paso-1-7b"></a>**1.7b Dim.** En la web del nodo, prendé «Lámparas»: se conectan de a una **sin prender** si «Luces dim» está apagada
  (el 2N2222 deja el DIM en corto). En Estado → Salidas del master, en la luz con **Nivel** (la de «Luces dim»), tocá **ON**
  (30 min de fábrica): en 5 s prenden. Bajá el **Nivel**: bajan. **OFF**: se apagan del todo, sin ninguna tenue. Tocá
  **AUTO** y apagá «Lámparas» en la web del nodo. Sin DIM, salteá este paso.
  Lo que mide el autor (tensiones, los 16 drivers, la rampa y los lux) está en
  [DESARROLLO › Banco del autor](DESARROLLO.md#banco-del-autor).

- [ ] <a id="paso-1-8"></a>**1.8 Antes de conectar la garrafa de CO₂.** Sin los dos primeros, la garrafa queda desconectada; el tercero
  es recomendado. La válvula eléctrica no es barrera de personas: es NC y puede quedar trabada abierta.
  - [ ] **Llave manual en la garrafa,** al alcance: cierra con la mano y la garrafa queda cerrada en reposo.
  - [ ] **Caudal y tope por hora:** el caudal, en el caudalímetro del regulador, a la presión de trabajo. Con ese
    caudal, el tope en «CO2 tope por hora» (Más → Equipos, «Avanzado» de la tarjeta de la Potencia):
    [la cuenta, en la lección 15](../aprender/15-garrafa-regulador-caudal.md#práctica-leer-el-caudal-y-calcular-tu-tope). Sin el caudal, los ppm por hora no se conocen.
  - [ ] **Alarma de CO₂ independiente, recomendada, armada por quien lo instala:** es lo único que corta la válvula si
    falla el software o se pega el relé, y suena con su propio sensor aunque el master y la Potencia estén caídos.
    Sin alarma, la válvula va directo a su salida. Con alarma, va en serie con el relé de la válvula: su contacto, entre esa salida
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
del nodo el cable de la fuente. El Riego en una placa Waveshare no lleva ese cable: se alimenta de 7 a 36 V por su bornera
([Qué comprar › Fuente de 12 o 24 V](../guias/que-comprar.md#fuente-de-12-o-24-v-de-la-potencia-y-el-riego-waveshare)).

**Clima (Clima 1-3): mismo firmware adaptativo para todos.** Usar [`Nodos/Clima/clima.yaml`](../Nodos/Clima/clima.yaml)
y su [guía con diagramas](../Nodos/Clima/PINOUT.md): entrada 5 V, I²C a 3V3 en SDA GPIO21/SCL GPIO22,
DHT a 5 V mediante BSS138 en GPIO4/16/17, riel 5 V en GPIO35, CO₂ UART TX→GPIO33 y RX→GPIO32, buzzer en GPIO18. BH1750 opcional en el Clima; el SCD de CO₂ va en el tubo, después del SHT (para CO₂ se recomienda el SCD41). No borrar bloques de sensores.
Apagar, conectar y reiniciar para detectar I²C. Temperatura/humedad juntas en el escudo; BH1750 expuesto a la luz.

- [ ] **Dos SHT3x en un Clima:** el segundo necesita ADDR en alto para responder en `0x45` (el primero usa `0x44`).

- **Buzzer.** Módulo activo de 3 pines con su propio transistor: VCC, GND y I/O; el I/O va directo a GPIO18 del Clima, sin BC337.

| Nodo | Receta | Chip | Bien si en la web del nodo (`http://<IP>/`) ves… |
|---|---|---|---|
| Clima 1, 2 y 3 | `Nodos/Clima/clima.yaml` | ESP32-WROOM-32 | Una entidad por canal que haya dado una lectura válida; sin sensores ficticios. Cada SHT y DHT muestra sus propios valores; BH1750 muestra luz si está conectado. Con sensor de CO₂: «CO2 clima_scd4x_62» (o su variante) da ppm a los pocos segundos; «Alarma CO2» apagada. |
| Riego | `Nodos/Riego/riego.yaml` | ESP32-WROOM-32 | Bomba y las zonas, de Zona 1 a Zona 6 (sin agua en el circuito, no las prendas). De fábrica «Zona max abierta» es 0 y bloquea abrir una zona: para probarla, ponela en más de 0 (en la web del nodo o en Riego › Instalación) |
| Riego (tanque de solución) | `Nodos/Riego/riego.yaml` | ESP32-WROOM-32 | Antes de probar: instalar los dos flotantes y tildar «Flotantes instalados» en Más → Equipos, «Avanzado» de la tarjeta del riego (destildado, lo de fábrica, no hay traba ni aviso). Probar cada uno mojando y secando: el sensor en Equipos y el log del nodo tienen que seguir el cambio. Con CORTE seco la bomba no arranca ni queda pendiente, y el log dice «bomba: trabada por tanque de solución vacío» una sola vez; con BAJO seco prende «Tanque de riego bajo» y el riego anda. Al volver CORTE mojado se destraba sola. Cable cortado = seco (falla segura) |
| Riego en la Waveshare 8DI-8RO | `Nodos/Riego/riego-s3.yaml` | ESP32-S3 | Lo de las dos filas de arriba: la bomba en CH1 y las zonas 1 a 6 en CH2-CH7, y los flotantes entre DI1 (BAJO) y DI2 (CORTE) y DGND, sin resistencias. Va por WiFi, con su antena, o por cable de red ([Riego › Placas Waveshare](../Nodos/Riego/PINOUT.md#placas-waveshare)). El armado, en [Armar el Riego §5.1](../guias/armar-el-riego.md#51-esp32-s3-eth-8di-8ro) |
| Riego en la Waveshare Relay-6CH | `Nodos/Riego/riego-s3-6ch.yaml` | ESP32-S3 | Lo mismo, con la bomba en CH1 y las zonas 1 a 5 en CH2-CH6 (no hay zona 6), y los flotantes en GPIO4 (BAJO) y GPIO5 (CORTE) del conector H1, con sus resistencias. Va por WiFi. El armado, en [Armar el Riego §5.2](../guias/armar-el-riego.md#52-esp32-s3-relay-6ch) |
| Aire | `Nodos/Aire/aire.yaml` | ESP32-WROOM-32 | Aparece `cp-aire` como **Nuevo**; el alta (Función «Aire» y protocolo) y la prueba, en el [recorrido del aire](../guias/recorrido-aire.md#5-darlo-de-alta-en-el-master) |
| Cámara | `Nodos/Camara/camara.yaml` | ESP32 con cámara (AI-Thinker, de fábrica) | Aparece como **Nuevo**; sólo con el master en una PC o una Raspberry Pi. El alta y la foto de prueba, en el [recorrido de la cámara](../guias/recorrido-camara.md) |

**En la web del master:** Más → Equipos. Bien: cada nodo aparece como tarjeta con la etiqueta **Nuevo**;
el master los encuentra solo por mDNS. Con Equipos vacío, la pantalla dice «Conectá tu equipo; va a
aparecer acá.». Mientras Equipos está abierto la lista se vuelve a mirar sola, también con nodos ya dados de alta; **Actualizar lista** mira en el momento. Si alguno no aparece: «Agregar equipo», con
Tipo **ESPHome**, IP y Nombre, y **Agregar**: el master prueba esa dirección y la tarjeta aparece sólo si el equipo
contesta; si no, dice qué revisar y deja lo escrito. La línea «Búsqueda automática (mDNS)» dice si el master está
buscando. Para preparar un equipo todavía apagado: **Avanzado** → **Agregar sin contacto** (queda «pendiente de contacto»).

- [ ] **Chequeo tras grabar:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <IP>`; si marca Nuevo, completá §3 y repetí.

**Si un nodo no conecta a la WiFi** (por ejemplo, con la clave mal escrita), a los 10 min abre su propia red.
Conectate desde el celular y cargá la WiFi. La red se llama como el nodo en su receta (`name:`):
`cp-potencia`, `cp-riego` (en la 8DI-8RO, sólo con el cable de red desenchufado: [Potencia › Placas Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare)) y cada Clima `cp-clima-` seguido de seis letras y números de su
placa. Grabado desde la portada, el Riego también lleva ese sufijo (`cp-riego-a1b2c3`). La clave es `fallback_password`, de `recipes/secrets.yaml`. Grabado desde la portada, la clave es `canopilot`, y
mientras no tenga la WiFi cargada la red está desde que arranca. El detalle, en
[DESARROLLO › Banco del autor](DESARROLLO.md#banco-del-autor).

**La Cámara no tiene esa página:** a los 90 s levanta su red (`cp-camara-` seguido de seis letras y números de su placa), pero no ofrece dónde cargar la WiFi.
Corregí `wifi_ssid` y `wifi_password` en `recipes/secrets.yaml` y volvé a grabarla por USB
([Instalar › Sin navegador](../guias/instalar.md#sin-navegador-grabar-con-esphome)).

## 3. Alta en Equipos

Cada nodo aparece en Más → Equipos como una tarjeta **Nuevo**. La Potencia se dio de alta antes, en 1.4b; acá, el resto.
Las Funciones de la tabla son una propuesta, siempre revisable.

<a id="alta-potencia-riego"></a>**Alta de una Potencia o un Riego.** En su tarjeta **Nuevo**:

1. Tocá **Configurar salidas**.
2. En cada salida, elegí su **Función**.
3. Tocá **Revisar y guardar** (no se puede tocar hasta que haya una Función elegida).
4. Tocá **Guardar salidas**: con eso queda dada de alta.
   Bien: aparece «Guardado» y la tarjeta deja de estar en **Nuevo**.

No hace falta tocar **Dar de alta**, el desplegable de abajo de la tarjeta: es para el nombre, la conexión y los ajustes del nodo (**Avanzado**), no para las salidas.

- [ ] **Clima, cada uno: registrar sus señales.**
  1. En su tarjeta **Nuevo**, mirá la lista «Señales que se dan de alta»: las que el master reconoce vienen tildadas con **Usar**; tildá las que falten.
     Bien: cada señal tildada muestra su nombre, como en la tabla de abajo.
  2. Tocá **Registrar las N marcadas**.
     Bien: aparece «Guardado» y la tarjeta deja de estar en **Nuevo**.
- [ ] **Riego: la Función de la bomba y de cada zona,** con el [alta de arriba](#alta-potencia-riego): en **Configurar salidas**, cada salida viene con la Función que le da el nodo (**Bomba**, **Zona 1**…); en las zonas que no cableaste, elegí «Nada conectado (queda apagada)».
  Bien: en **Revisar y guardar**, cada salida figura con su Función.
- [ ] **Señales con Función (sensor de luz, flujo, tanque).** En la tarjeta del equipo, **Editar equipo** → **Señales**: elegí la **Función** de la señal, como en la tabla, y tocá **Guardar equipo**.
  Bien: aparece «Guardado».

| Equipo | Entidad | Nombre | Función |
|---|---|---|---|
| Clima 1, 2 y 3 | Canales `clima_<familia>_<dirección>` y `clima_dht_1/2/3` | Automáticos tras confirmar el nodo: por ejemplo `clima1/sht4x_44/temp`, `clima1/sht4x_44/rh`, `clima1/dht_1/temp`. Elegir la fuente principal en Control › Ambiente. | Sin Función automática |
| Cualquier Clima con BH1750 | `Luz clima_bh1750_23` (o `_5c`) | Automático: `clima1/bh1750_23/lux` | Asignar **Sensor de luz** (`luz_sensor`) sólo si se quiere usar para ese ambiente |
| Clima con sensor de CO₂ | CO2 `clima_scd4x_62` (o `clima_scd30_61`, `clima_mhz19_uart`, `clima_s8_uart`), «Alarma CO2», «Calibrar CO2», «Calibracion CO2» | Automático, con sufijo `co2` | Sin Función automática |
| Riego | Bomba, Zona 1 a Zona 6 | `bomba`, `zona1` … `zona6` (sólo las zonas que cableaste; la Relay-6CH no tiene `zona6`) | **Bomba** (`bomba`), **Zona 1** a **Zona 6** (`zona1` … `zona6`) |
| Riego | flujo, si está instalado | `flujo` | **Flujo** (`flujo`) |
| Riego (tanque de solución) | Tanque de riego bajo, Riego trabado por tanque vacío, Flotantes incoherentes | los tres sensores del nodo de riego, con el id que muestra Equipos | **Falla** en los tres. Avisan a los 60 s, una vez por encendido; la traba la maneja el nodo solo |

- Los sufijos `temp`, `rh`, `co2` y `lux` son los que la aplicación entiende. La temperatura y la humedad de
  un mismo lugar tienen que tener el mismo prefijo.
- **Clima virtual:** en Más → Equipos, en «Sensores virtuales», «Agregar sensor virtual», con **Promedio** de los puntos que quieras.
- «Escalonar lámparas» y «Espera entre lámparas» están en Más → Equipos, tarjeta de la Potencia, **Configurar salidas**, bloque **Luz**, sección **Lámparas**.
- [ ] **Lámparas.** Con el DIM cableado (1.7b), si lo tenés:
  1. En la tarjeta de la Potencia, **Configurar salidas**, bloque **Luz**: la sección **Lámparas** trae sus CH (para
     sumar uno, **Agregar lámpara**). Tocá **Revisar y guardar** y después **Guardar salidas**.
     Bien: la sección dice «Lámparas · N salidas» y los lista.
  2. **Sin BH1750 o sin DIM:** nada más. En Más → Cultivo → Luces, «Alimentación» viene en **Automática**: el master
     usa el grupo **Lámparas**. Las reglas de los pasos 3 y 4 quedan pausadas.
     Bien: «Alimentación» dice «Automática:» con el grupo; a la hora de la luz prenden de a una, y de noche el master
     las corta con el relé al terminar la rampa.
  3. **Con el Clima del BH1750 registrado (su señal `…/lux`) y el DIM:** en Control › Reglas, activá **Lámparas antes
     del día**, que viene pausada: prende las lámparas 5 min antes de la luz y es la que las vuelve a prender al otro
     día después de un corte de la fuga (paso 4). Con esta regla activa, «Alimentación» en Automática no las maneja:
     manda la regla.
     Bien: queda activa; 5 min antes de la luz las lámparas prenden y de noche siguen prendidas (la oscuridad la hace el dim).
  4. **Fuga de luz** (si el dim falla de noche, las lámparas van al 100 %): en Control › Reglas viene
     **pausada**, armada para `clima1/bh1750_23/lux` (la luz del primer Clima), `cp-potencia/luces_dim` y
     `cp-potencia/lamparas`: activala. Si tu BH1750 es `_5c` o está en otro Clima, no aparece: tocá **Agregar regla**
     y armala con tu sensor: cuando el sensor de luz está por encima de 1000 lx, con la casilla «sostenido = rampa de
     luces + 1 min», y si Luces dim está apagado (condición «un equipo»): Apagar Lámparas (sin duración) y avisar
     «Fuga de luz: corté las lámparas».
     Bien: queda activa en Control › Reglas. Si venís de una versión anterior y no está, agregala con estos valores. Sin master no corre.

  Los CH del grupo son alimentación: el master no los apaga por quedar prendidos sin dueño, sólo con el horario
  (paso 2). Las salidas con Función sí se apagan si quedan prendidas sin dueño; las de «Sólo manual y reglas», no (en la
  API es `"apagar_sin_dueno"` en el link).
- [ ] **Válvula de CO₂, después del sensor.** Con el Clima de CO₂ dado de alta y su lectura en Estado:
  1. En la tarjeta de la Potencia, **Configurar salidas**: en el CH donde está cableada elegí la Función «Válvula de CO₂». Sin sensor, la opción sale deshabilitada y lleva al Clima.
  2. Tocá **Revisar y guardar**, tildá «Confirmo que en … está conectada la válvula de CO₂» y tocá **Guardar salidas**.

  Bien: la salida muestra la lectura, el borne pedido o confirmado y, si no abre, por qué. Un nodo anterior, sin «Puerto de la válvula CO2», muestra la fila **Valvula CO2**: la Función va ahí.
- [ ] **Calefactor, ya cableado (1.7).** En la tarjeta de la Potencia, **Configurar salidas**: en su CH elegí la Función
  «Calefactor», tocá **Revisar y guardar**, tildá «Confirmo que en … está conectado el calefactor» y tocá **Guardar salidas**.
  Bien: aparece «Guardado» y Estado → Salidas lo lista.
- **Luces dim lleva la tilde «Regulable»** (Equipos → **Configurar salidas** de la Potencia, bloque **Luz**, en la fila «Brillo (dimmer)», sólo con la Función Luz; viene puesta). Con la tilde el master le manda brillo: luz al % de un atajo, nivel manual y reglas de dim. Sin la tilde sólo la prende y la apaga, y un dim de regla va como prender (más de 0 %) o apagar. En la API es `"dimmable"` en el link; un Guardar sin el campo conserva el valor. La rampa del horario se ajusta en Avanzado → Luces → «Rampa luces» de la misma tarjeta (5-3600 s, 60 de fábrica); a mano o con un atajo, una luz regulable tarda 5 s de cualquier nivel a cualquier otro.

- [ ] **Chequeo tras el alta (Registrar, Guardar salidas o Guardar equipo), por nodo:** `powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <IP>` (toma el master de `master_ip` en `recipes/secrets.yaml`; si no, `-Master <ip>:8080`) (con contraseña, la pide sin mostrarla; también acepta `$env:CP_CLAVE`; simulador o nodo sin OTA: `-SinOta`); para resolución mDNS usá `-Nodo nombre.local`.

## 4. Primeras comprobaciones

Con los equipos y la configuración finales. Hacelo desde el celular.

- [ ] Antes del primer ensayo de riego, configurá «Zona max abierta» en Riego › Instalación: el valor de fábrica `max=0` bloquea la apertura.

Lo que prueba cada objetivo (el aviso que llega cuando se cae un sensor, el deshumidificador, el calefactor, el riego
de una zona, el ciclo de CO₂ y el horario de las luces) está en el «Comprobar que anda» de su recorrido, y no se
repite acá: [ver temperatura y humedad](../guias/recorrido-clima-y-avisos.md#6-comprobar-que-anda), [humedad](../guias/recorrido-humedad.md#6-comprobar-que-anda), [temperatura](../guias/recorrido-temperatura.md#6-comprobar-que-anda), [riego](../guias/recorrido-riego.md#6-comprobar-que-anda), [CO₂](../guias/recorrido-co2.md#6-comprobar-que-anda), [luces](../guias/recorrido-luces.md#7-comprobar-que-anda), [aire](../guias/recorrido-aire.md#7-comprobar-que-anda) y [cámara](../guias/recorrido-camara.md#6-comprobar-que-anda). Acá queda lo del sistema entero.

| Caso | Cómo | Bien si |
|---|---|---|
| Cada nodo aparece | Recorré Más → Equipos y Estado (barra inferior) | ninguna tarjeta queda en **Nuevo**; las lecturas y las Funciones son las de §3 |
| Cada objetivo | El «Comprobar que anda» del recorrido de cada uno que armaste | lo que dice cada recorrido |
| Orden manual | Estado → Salidas: en una salida con Función, tocá **ON**, después **OFF** y por último **AUTO**. El plazo está en «Cambiar duración»: «Sin vencimiento» viene tildado salvo en una luz regulable; destildalo y completá Minutos (vacío = 30 min; en un aire, también Modo y Temperatura) | prende, apaga y vuelve al automático; se ve quién lo manda y, con plazo, cuándo vence |
| Reinicio de la Potencia | **Reiniciar** en la web del nodo, como en 1.5, ahora con cargas | las lámparas se apagan a propósito y vuelven escalonadas cuando el master las pide (nunca restaura un ON; la WROOM, además, sin arranque en caliente); el deshumidificador y la válvula hacen lo del banco |
| CO₂ pausado | En Estado, tocá el atajo «Estoy en la sala» y **Lanzar**; después reiniciá el master | la válvula (`co2_valvula`) queda inhibida también después del reinicio |
| PC caída | Reiniciá la PC | la automatización vuelve sola (tarea `Canopilot master`). El aviso externo del latido no llega con un reinicio: se prueba con la PC apagada 10 minutos ([Instalar](../guias/instalar.md#2-instalá-el-master-en-la-pc)) |
| Configuración descargada | Más → Sistema → Ajustes → Respaldo: **Descargar respaldo** (`http://<ip-del-master>:8080/cp/api/backup`) | baja un JSON con equipos, fases, ambientes y reglas. **Tiene credenciales: guardalo privado** |

Zigbee es opcional y va aparte, después de esto: [Zigbee](ZIGBEE.md).
