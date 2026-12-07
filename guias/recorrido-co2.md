**Español** · [English](recorrido-co2.en.md)

# ¿Cómo sumo CO₂ a mi cuarto?

El Clima mide el CO₂, la Potencia abre la electroválvula por pulsos y una alarma independiente corta el gas aunque todo
lo demás falle. Antes de conectar la garrafa: [00 · Seguridad](../aprender/00-seguridad.md) y
[La alarma de CO₂ independiente](alarma-co2.md). Los números de ejemplo son para aprender a usarlo, no una
recomendación de cultivo.

## 1. Qué vas a lograr

Que el master sume CO₂ por pulsos con las luces prendidas, hasta el objetivo, y que nunca pase de 2000 ppm.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | Potencia: una Waveshare ESP32-S3-ETH-8DI-8RO, que trae el ESP32 y 8 relés: la válvula va en CH7 | [Placas](que-comprar.md#placas) |
| 1 | Clima: un devkit ESP32-WROOM-32 y un sensor de clima SHT3x, SHT4x o DHT22 | [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | Sensor de CO₂ en el Clima: SCD41, SCD40 o SCD30 por I²C, o MH-Z19 o Senseair S8 por UART, y un buzzer activo de 3 pines con transistor propio | [Sensor de CO₂](que-comprar.md#sensor-de-co₂) |
| 1 | Alarma de CO₂ independiente, con contacto fail-safe, en serie con la válvula | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |
| 1 | Electroválvula normal cerrada, de resorte, rosca NPT, sin capacitor de cierre, en la Salida CH7 | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |
| 1 | Garrafa de CO₂ con regulador con caudalímetro (L/min) | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |

El resto de los materiales del Clima está en su [PINOUT](../Nodos/Clima/PINOUT.md).

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Tubo de PVC de 40 mm y cooler de 5 V de 30×30×10 mm: el tubo es la caja del Clima | [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | Capacitor de 1000 µF y cable de cobre de dos polos, 0,5 mm² por polo, hasta la fuente central | [Fuentes](que-comprar.md#fuentes) |
| — | Manguera y abrazaderas del regulador a la válvula, y de la válvula al cuarto | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Fuente de 12 o 24 V y 1 A o más, para la placa de la Potencia | [Fuentes](que-comprar.md#fuentes) |
| — | Conectores de palanca tipo Wago 221 para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |
| 1 | Caja IP65 con prensacables para la Potencia, con su diferencial, térmica y fusibles | [Cajas](que-comprar.md#cajas), [Qué pedirle al electricista](que-pedirle-al-electricista.md) |

**Opcional:** un sensor de luz BH1750 en el Clima, para que el CO₂ siga a las luces medidas
([Sensores de clima](que-comprar.md#sensores-de-clima)).

**Quizás ya tenés:** la garrafa y el tester.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html) hay un ambiente de CO₂ armado, con objetivo 1200 ppm y banda 100 ppm.

1. **Predecí.** Con esos números, abre un pulso cuando el CO₂ baja de 1100 ppm y después espera que se mezcle antes de
   medir otra vez.
2. En Estado, mirá el CO₂: dice «Inyectando» o «Esperando que se mezcle» mientras dosifica.
3. Prendé el atajo «Estoy en el cuarto» en Estado: el CO₂ se frena mientras dura.

## 4. Armarlo

- El Clima: [Armar el Clima](armar-el-clima.md).
- La alarma: [La alarma de CO₂ independiente](alarma-co2.md).
- La válvula en la Potencia: [Armar el tablero](armar-el-tablero.md).
- La garrafa, el regulador y el tope por hora: [15 · Garrafa, regulador y caudal](../aprender/15-garrafa-regulador-caudal.md).

## 5. Configurarlo en el master

1. **Primero el sensor.** En Más → Configurar → Equipos, confirmá el Clima: su CO₂ aparece como un punto más, por
   ejemplo `clima1/scd4x_62/co2`. Tocá **Guardar equipo**. Sin un sensor de CO₂ en el cuarto, el master no deja asignar la válvula.
2. En la Potencia, la entidad **Valvula CO2** (sale por CH7; se cambia con «Puerto de la válvula CO2») con **Rol** «Válvula de CO₂». **Guardar equipo**.
3. En Control → Ambiente, **Agregar ambiente**: **Mira** CO₂, el **Objetivo** (el CO₂ usa sólo el de día), la **Banda**, la
   **Fuente de medición** (el punto del sensor) y una salida con **Rol** «Válvula de CO₂». En **Avanzado**: Pulso mínimo
   s, Pulso máximo s y Espera de mezcla s ([SISTEMA §5.4](../docs/SISTEMA.md#54-controladores-de-clima-y-co₂)).
4. En la Potencia, en **Avanzado**, «CO2 tope por hora»: el techo de dosis que no depende del sensor; de fábrica 120 s, ajustable de 1 a 3600 s
   ([15](../aprender/15-garrafa-regulador-caudal.md)).

## 6. Comprobar que anda

Con la llave de la garrafa **cerrada**, seguí las pruebas de la alarma de la puesta en marcha: con la alarma disparada o
desenchufada la válvula no abre, y con la alarma sana, sí
([PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.md)). Recién después abrí la llave y mirá un ciclo: pulso, espera de mezcla y
la lectura que sube.

## 7. Si no anda

- **El ON de la válvula aparece deshabilitado.** Dice por qué: sin sensor de CO₂, sin lectura o en el tope. Revisá en
  Estado que el CO₂ tenga lectura ([Armar el Clima](armar-el-clima.md)).
- **Avisa que el CO₂ no sube con los pulsos.** Garrafa vacía, llave cerrada, regulador chico o el cuarto pierde
  ([15](../aprender/15-garrafa-regulador-caudal.md)).

## Seguí en

- [La alarma de CO₂ independiente](alarma-co2.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
