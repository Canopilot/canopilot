**Español** · [English](recorrido-aire.en.md)

# ¿Cómo controlo el aire acondicionado de mi sala?

Un recorrido de punta a punta: qué necesitás, armarlo, darlo de alta en el master, elegir cómo lo maneja y comprobar
que anda. Los números de ejemplo son para aprender a usarlo, no una recomendación de cultivo.

El Aire le manda la consigna al aire por infrarrojo, como un control remoto. No abre el equipo, no lleva 220 V ni
relés, y no sabe si el aire está prendido: lo que muestra es lo último que le mandó.

## 1. Qué vas a lograr

Que el master mantenga la temperatura de la sala moviéndole la consigna al aire, solo, y que te avise si el aire no
alcanza.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | Clima: un devkit ESP32-WROOM-32 y un sensor de clima (SHT3x o SHT4x), en su tubo de PVC con el cooler de 5 V: es la temperatura de la canopia que mira el master | [Placas](que-comprar.md#placas), [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | Aire: un devkit ESP32-WROOM-32 | [Placas](que-comprar.md#placas) |
| 1 | LED IR de 940 nm y un transistor NPN, por ejemplo 2N2222 | [LED IR y transistor](que-comprar.md#led-ir-de-940-nm-y-transistor-npn) |
| 3 | Resistencias de ¼ W: 100 Ω, 1 kΩ y 10 kΩ | [LED IR y transistor](que-comprar.md#led-ir-de-940-nm-y-transistor-npn) |
| 1 | Un aire acondicionado con control remoto infrarrojo (el que ya tenés) | — |

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Cable USB y fuente USB de 5 V para el Aire: el LED toma su 5 V de ahí | [Armar el Aire](armar-el-aire.md#1-lista-de-materiales) |
| 1 | Para el Clima: fuente de 5 V, 2-3 A, ajustable a 5,1-5,2 V, capacitor de 1000 µF de 10 V o más y cable de cobre de dos polos de 0,5 mm² | [Fuentes](que-comprar.md#fuentes) |
| — | Conectores de palanca tipo Wago 221, sólo si la fuente reparte a varios nodos | [Fuentes](que-comprar.md#fuentes) |
| — | Cables Dupont y protoboard para probar; para dejarlo fijo, placa perforada o un shield de borneras | [Armar el Aire](armar-el-aire.md#1-lista-de-materiales) |
| — | Cinta o soporte para fijar el LED frente al receptor del aire, sin tapar sus ventilaciones | [Armar el Aire](armar-el-aire.md#2-dónde-apuntar-el-led-no-hay-tubo) |

**Opcional:** un DS18B20 con su resistencia de 4,7 kΩ en la rejilla de salida, para que el master distinga un aire que
enfría pero no alcanza de uno que no recibe la señal ([Sensor de salida del aire](que-comprar.md#sensor-de-salida-del-aire-ds18b20-opcional)).

**Quizás ya tenés:** la PC, el router WiFi, el celular y el tester.

## 3. Probalo antes de comprar

El [simulador del sitio](../web/index.html) no trae un aire armado: la página Aire sólo muestra el primer paso,
«Conectar un equipo de aire». Antes de comprar, mirá que tu aire tenga receptor infrarrojo para su control remoto y que
puedas poner el LED a 1-3 cm de él.

## 4. Armarlo

- El master: [Armar el master](armar-el-master.md).
- El Clima: [Armar el Clima](armar-el-clima.md) y [Dónde va cada sensor](donde-va-cada-sensor.md).
- El Aire: [Armar el Aire](armar-el-aire.md). Cada etapa termina con una prueba que se mide; la del LED se hace con el
  tester y la cámara del celular.
- Grabá el Clima y el Aire, cada uno desde su tarjeta en el sitio ([Instalar §3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)).

## 5. Darlo de alta en el master

1. En Más → Equipos, el Aire aparece como **Nuevo** (`cp-aire`). Abrí su tarjeta.
2. En su tarjeta, dalo de alta con [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#alta-potencia-riego): en su salida elegí en **Función** «Aire». Sin esa función, la página Aire no maneja nada. Si otro equipo (un `climate/` de ESPHome o el
   `IRHVAC` de un Tasmota IR) también tiene la función Aire, manda el nodo y un aviso nombra el que queda sin control.
3. En Más → Cultivo → Aire, tarjeta **Equipo**, tocá **Configurar equipo** (o **Cambiar protocolo** si ya hay uno).
   Se abre el asistente (el detalle del barrido, en [Aire › Protocolo](../Nodos/Aire/README.md#protocolo)):
   - **Tipo de equipo:** **Frío**, o **Frío y calor** si tu aire también calienta. Sólo con «Frío y calor» aparece Calor.
   - Elegí el protocolo, el lenguaje en que el control le habla al aire. Tres caminos:
     - **Lo sé:** escribí la marca en «Buscá una marca o protocolo» y tocá el protocolo de la lista.
     - **Buscar:** apuntá el LED al receptor, tocá **Empezar la búsqueda** y mirá el aire: prueba un protocolo cada
       8 s (los 82 tardan unos 11 min). Cuando reaccione, tocá
       **¡Ese!** y elegí entre los candidatos que quedan (el último probado y el anterior). **Cancelar** corta la
       búsqueda sin elegir.
     - **Probar:** con un protocolo elegido, probalo con **Prender**, **Apagar**, **Mínima** y **Máxima** (y **Calor**
       con «Frío y calor»). Fijate en el display del aire y en la temperatura que prende, apaga y cambia: un pitido no
       alcanza. Respetá las pausas del compresor que indique el fabricante.
   - Esperá 3 min desde el último **Apagar** de prueba: al guardar, el master prende el aire en frío, y así cuidás el
     compresor. Tildá **El aire respondió a la prueba** (no se puede hasta que probaste) y tocá **Guardar**. Dice «Equipo guardado».
   - Si ninguno responde, revisá alimentación, orientación y cableado del LED ([Armar el Aire](armar-el-aire.md)).
4. Un aire que ya maneja un `climate/` de ESPHome o un Tasmota IR (`IRHVAC`) no usa el asistente y su estado es
   asumido; en el `IRHVAC`, elegí su marca en la página Aire.

## 6. Elegir cómo lo maneja

En Más → Cultivo → Aire, en la tarjeta **Ahora**, elegí el **Modo** y tocá **Aplicar cambios**. De fábrica es Manual.

| Modo | Qué hace | Qué completás |
|---|---|---|
| **Manual** | Vos pedís la temperatura, el modo y el ventilador; el master no los mueve. | **Temperatura pedida (°C)**, **Modo del equipo**, **Velocidad del ventilador** |
| **Fijo** | Pide una consigna fija según las luces, sin mirar la sala: aunque esté fría, la sigue pidiendo. | **Luces prendidas (°C)** y **Luces apagadas (°C)** |
| **Dinámico** | Mueve la consigna para que la temperatura de la canopia quede en el objetivo de la fase, de día o de noche. | Los objetivos de temperatura de cada fase, en Más → Cultivo → Fases |

En **Dinámico**, el master revisa cada 30 min: toma el promedio de los últimos 15 min, sin contar la puerta abierta, y si
está a más de 0,4 °C del objetivo mueve la consigna 1 o 2 °C, entre 20 y 27 °C. Al cambiar de día a noche (o al
revés), la consigna salta en el acto a la que mejor anduvo en esa franja, si ya aprendió una. No apaga el aire nunca.

En los tres modos, el master reenvía ON cada 30 min, porque el aire arranca en automático a 24 °C cuando vuelve la
corriente.

**Ajustes del control** (plegable) cambia lo de arriba y la seguridad:

- **Cómo corrige** (sólo en Dinámico): **Margen ± (°C)**, **Revisa cada (min)**, **Promedia los últimos (min)**, **Consigna mínima (°C)**,
  **Consigna máxima (°C)**. **Cuidar el VPD** viene apagado: cerca del objetivo (**Banda sana ± (°C)**, 1), el master no
  sube la consigna con el VPD bajo y el deshumidificador al máximo, ni la baja con el VPD alto y el deshumidificador
  apagado. Necesita un ambiente que regule el VPD y una salida con la función Deshumidificador.
- **Seguridad:** **Emergencia si la canopia llega a (°C)** (30), **Mirando los últimos (min)** (10) y **Alarma si llega
  a (°C)** (32). En emergencia, el master pide Frío con la consigna mínima del equipo y reenvía ON; al bajar medio grado
  del límite retoma: la fija, la manual de antes o, en Dinámico, la anterior menos 1 °C. La emergencia y la alarma te
  avisan por Telegram ([Avisos › Aire](avisos.md#8-aire)).
- **Sensores de la canopia:** sin tildar ninguno, usa los nodos Clima.

**Forzar apagado**, al pie de la página, apaga el aire y el master deja de mandarle órdenes, también en una emergencia.
**Retomar control** lo suelta.

## 7. Comprobar que anda

1. En **Manual**, elegí **Modo del equipo** Frío y una **Temperatura pedida (°C)** que el aire admita, y tocá **Aplicar
   cambios**. Dice «Ajustes pedidos al nodo» y el aire prende en frío con esa temperatura; lo ves en su display. Si no prende en un minuto, mirá §8.
2. Pasá a **Dinámico** y tocá **Aplicar cambios**. En **Ahora**, **Planta** muestra la temperatura de la canopia y su
   objetivo, y al lado el rótulo **Consigna pedida** con su valor. Si dice «Consigna calculada, no enviada», el master
   no la está mandando: el texto de abajo dice por qué.
3. Dejalo andar unas horas. Con la sala fuera de objetivo, la consigna cambia de a 1 o 2 °C, como mucho cada
   **Revisa cada** minutos.

## 8. Si no anda

- **«Falta confirmar el protocolo. Completá el asistente.»** Abrí el asistente de §5 y guardá un equipo probado.
- **«No hay un aire para manejar…»** Falta la función Aire en la salida del nodo: §5, paso 2.
- **«El aire no contesta…»** El master no llega al nodo (señal floja o colgado): revisá su alimentación y la WiFi. No manda nada hasta que vuelva; si no vuelve solo, reiniciá el nodo.
- **El aire no reacciona a nada.** Repetí la prueba del LED con la cámara del celular
  ([Armar el Aire › Etapa 2](armar-el-aire.md#etapa-2--led-y-transistor)); después, la posición del LED.
- **Lo apagaste y no prende enseguida.** El master protege el compresor y retiene el ON hasta 3 min desde el último
  apagado; la tilde **Protección del compresor** está en la salida, en Más → Equipos.
- **El control remoto original cambió algo.** El Aire no lo sabe: manda lo último que le pidió el master. Volvé a
  aplicar.
- **Un aviso.** Los del Aire, con su texto y qué hacer, están en [Avisos › Aire](avisos.md#8-aire).

## Seguí en

- [¿Cómo manejo las luces?](recorrido-luces.md).
- [Nodo Aire](../Nodos/Aire/README.md).
- [Usar el master, pantalla por pantalla](usar-el-master.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
