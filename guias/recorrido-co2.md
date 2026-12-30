**Español** · [English](recorrido-co2.en.md)

# ¿Cómo sumo CO₂ a mi sala?

El Clima mide el CO₂ y la Potencia abre la electroválvula por pulsos. Se recomienda una alarma independiente: es lo
único que corta la válvula si falla el software o se pega el relé, y suena con su propio sensor si la válvula se traba
abierta. Antes de conectar la garrafa: [00 · Seguridad](../aprender/00-seguridad.md) y
[La alarma de CO₂ independiente](alarma-co2.md). Los números de ejemplo son para aprender a usarlo, no una
recomendación de cultivo.

## 1. Qué vas a lograr

Que el master sume CO₂ por pulsos con las luces prendidas, hasta el objetivo, y que nunca pase de 2000 ppm.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | La Potencia Waveshare (ESP32-S3-ETH-8DI-8RO), la recomendada: trae el ESP32 y 8 relés; la válvula va en una de sus salidas | [Placas](que-comprar.md#placas) |
| 1 | Clima: un devkit ESP32-WROOM-32 y un sensor de clima SHT3x, SHT4x o DHT22 | [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | Sensor de CO₂ en el Clima: SCD41, SCD40 o SCD30 por I²C, o MH-Z19 o Senseair S8 por UART, y un buzzer activo de 3 pines con transistor propio | [Sensor de CO₂](que-comprar.md#sensor-de-co₂) |
| 1 | Electroválvula normal cerrada, de resorte, rosca NPT, sin capacitor de cierre, en una salida libre de la Potencia | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |
| 1 | Garrafa de CO₂ con regulador con caudalímetro (L/min) | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |

El resto de los materiales del Clima está en su [PINOUT](../Nodos/Clima/PINOUT.md).

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Tubo de PVC de 40 mm y cooler de 5 V de 30×30×10 mm: el tubo es la caja del Clima | [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | Capacitor de 1000 µF y cable de cobre de dos polos, 0,5 mm² por polo, hasta la fuente central | [Fuentes](que-comprar.md#fuentes) |
| — | Manguera y abrazaderas del regulador a la válvula, y de la válvula a la sala | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Fuente de 12 o 24 V y 1 A o más para la Potencia (acepta de 7 a 36 V): va aparte, por bornera | [Fuentes](que-comprar.md#fuentes) |
| 1 | Opcional, con la 8DI-8RO: cable de red de la Potencia al router; sin él, va por WiFi, con su antena | [Placas](que-comprar.md#placas) |
| — | Conectores de palanca tipo Wago 221 para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |
| 1 | Caja IP65 con prensacables para la Potencia, con su diferencial, térmica y fusibles | [Cajas](que-comprar.md#cajas), [Qué pedirle al electricista](que-pedirle-al-electricista.md) |

**Opcional:** la alarma de CO₂ independiente, recomendada, con contacto fail-safe en serie con la válvula
([Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta)); y un sensor de luz BH1750 en el Clima, para que el CO₂
siga a las luces medidas ([Sensores de clima](que-comprar.md#sensores-de-clima)).

**Quizás ya tenés:** la garrafa y el tester.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html) hay un ambiente de CO₂ armado, con objetivo 1200 ppm y banda 100 ppm.

1. **Predecí.** Con esos números, abre un pulso cuando el CO₂ baja de 1150 ppm (el objetivo menos media banda) y
   después espera que se mezcle antes de medir otra vez.
2. En Estado, mirá el CO₂: dice «Inyectando» o «Mezclando» mientras dosifica.
3. Tocá el atajo «Estoy en la sala» en Estado y después **Lanzar**: el CO₂ se frena mientras dura.

## 4. Armarlo

- El Clima: [Armar el Clima](armar-el-clima.md).
- La alarma, si la tenés: [La alarma de CO₂ independiente](alarma-co2.md).
- La válvula en la Potencia: [Armar el tablero](armar-el-tablero.md).
- La garrafa, el regulador y el tope por hora: [15 · Garrafa, regulador y caudal](../aprender/15-garrafa-regulador-caudal.md).
- El gas, en este orden: garrafa › regulador › válvula › manguera hasta la sala. Cómo se une la válvula de rosca NPT a la
  manguera: [15 › Teoría mínima](../aprender/15-garrafa-regulador-caudal.md#teoría-mínima).
- Grabá el Clima ([Instalar §3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)) y la Potencia desde su tarjeta en el sitio.

## 5. Configurarlo en el master

1. **Primero el sensor.** En Más → Equipos, el Clima aparece como **Nuevo**, con su CO₂ como una señal más, por
   ejemplo `clima1/scd4x_62/co2`. Tocá **Registrar las 3 marcadas** (con un SHT y un SCD: temperatura, humedad y CO₂; con más sensores, el número es otro). Sin un sensor de
   CO₂ en la sala, el master no deja asignar la válvula.
2. En la tarjeta de la Potencia, **Configurar salidas** (si estaba en **Nuevo**, se da de alta con [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#alta-potencia-riego)): en la salida donde cableaste la válvula elegí en
   **Función** «Válvula de CO₂». En **Revisar y guardar** aparece «Confirmo que en … está conectada la válvula de CO₂»: tildala, porque sin esa tilde **Guardar salidas** queda deshabilitado. La válvula va en el puerto que elijas en «Puerto de la válvula CO2»: el master
   se lo pide al nodo.
3. En Control → Ambiente, **Agregar ambiente**: **Mira** CO₂, el **Objetivo** (el CO₂ usa sólo el de día), la **Banda
   total**, la **Fuente de medición** (el punto del sensor) y una salida con **Función** «Válvula de CO₂». En
   **Avanzado**: Pulso mínimo s, Pulso máximo s y Espera de mezcla s
   ([SISTEMA §5.4](../docs/SISTEMA.md#54-controladores-de-clima-y-co₂)). Dejá prendido el interruptor de la tarjeta
   (**Automático**) y tocá **Guardar cambios**.
4. En Más → Equipos, en la tarjeta de la Potencia › **Editar equipo** › **Avanzado**, «CO2 tope por hora»: el techo de dosis que no depende del sensor, calculado con tu caudal
   ([15 › Práctica](../aprender/15-garrafa-regulador-caudal.md#práctica-leer-el-caudal-y-calcular-tu-tope)).
5. **Que la puerta corte el gas** (opcional, con un sensor de puerta en la Potencia): en Más → Equipos, en la tarjeta de la Potencia ›
   **Editar equipo**, en la señal Puerta, tildá «Cortar el CO₂ con la puerta abierta». Viene apagado. Con la tilde, el nodo cierra la
   válvula apenas se abre la puerta.
6. **Cuánto gas te queda** (opcional): en Más → Ajustes, en Avisos, cargá «Caudal del regulador de CO₂ (L/min)». Después, en Control, abrí **Gas
   de CO₂**, poné el contenido del tubo en kg y tocá **Registrar tubo nuevo**. Ahí ves lo usado hoy, lo gastado desde que lo pusiste y
   cuántos días quedan, según el uso. Sin el caudal muestra sólo el tiempo de válvula. Sólo cuenta: no mueve ningún equipo.

## 6. Comprobar que anda

Antes de la garrafa, con la válvula cableada y **sin gas**: en Estado, prendé a mano la válvula (ON: te pide cuántos
segundos, dejá 60 y tocá **OK**; el nodo la corta sola a los 30 s). Sin alarma, la válvula abre: se oye el clic del
solenoide. Con alarma, sus tres pruebas, en [La alarma de CO₂ › Cómo se prueba](alarma-co2.md#cómo-se-prueba). Si
alguna no da, la garrafa queda desconectada. Recién después conectá la garrafa, abrí la llave y mirá un
ciclo: pulso, espera de mezcla y la lectura que sube.

## 7. Si no anda

- **El ON de la válvula aparece deshabilitado.** Dice por qué: sin sensor de CO₂, sin lectura o en el tope. Revisá en
  Estado que el CO₂ tenga lectura ([Armar el Clima](armar-el-clima.md)).
- **No inyecta y Estado dice «extractor prendido, sin CO₂».** Con un extractor asignado, el CO₂ no inyecta mientras
  corre, y el extractor tiene que figurar apagado y al día en el master. Sin extractor asignado, no hace falta ninguno.
- **Avisa que el CO₂ no sube con los pulsos.** Garrafa vacía, llave cerrada, regulador chico o la sala pierde
  ([15](../aprender/15-garrafa-regulador-caudal.md)).

## Seguí en

- [¿Cómo veo la sala con una cámara?](recorrido-camara.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
