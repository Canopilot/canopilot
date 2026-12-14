**Español** · [English](recorrido-humedad.en.md)

# ¿Cómo controlo la humedad de mi sala?

Un recorrido de punta a punta: qué necesitás, probarlo antes de comprar, armarlo, configurarlo en el master y comprobar
que anda. Los números de ejemplo son para aprender a usarlo, no una recomendación de cultivo.

## 1. Qué vas a lograr

Que el deshumidificador mantenga la humedad de la sala en el número que elijas, solo.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | Clima: un devkit ESP32-WROOM-32 y un sensor de clima (SHT3x o SHT4x), en su tubo de PVC con el cooler de 5 V | [Placas](que-comprar.md#placas), [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | La Potencia Waveshare (ESP32-S3-ETH-8DI-8RO), la recomendada: trae el ESP32 y 8 relés, dos para lámparas (CH1-CH2) y seis salidas libres | [Placas](que-comprar.md#placas) |
| 1 | Un deshumidificador que vuelva a arrancar solo cuando vuelve la tensión | [Equipos de clima](que-comprar.md#equipos-de-clima) |

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Fuente de 12 o 24 V y 1 A o más para la Potencia (acepta de 7 a 36 V): va aparte, por bornera | [Fuentes](que-comprar.md#fuentes) |
| 1 | Opcional, con la 8DI-8RO: cable de red de la Potencia al router; sin él, va por WiFi, con su antena | [Placas](que-comprar.md#placas) |
| 1 por nodo | Capacitor de 1000 µF, de 10 V o más, en la entrada de cada nodo | [Fuentes](que-comprar.md#fuentes) |
| 1 por nodo | Cable de cobre de dos polos, 0,5 mm² por polo, hasta 10 m | [Fuentes](que-comprar.md#fuentes) |
| — | Conectores de palanca tipo Wago 221 para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |
| 1 | Caja IP65 con prensacables para la Potencia, con su diferencial, térmica y fusible: los pide el electricista | [Cajas](que-comprar.md#cajas), [Qué pedirle al electricista](que-pedirle-al-electricista.md) |

**Opcional:** un humidificador en una salida libre, para que también suba la humedad cuando baja
([Equipos de clima](que-comprar.md#equipos-de-clima)), o en un enchufe WiFi, sin gastar una salida
([Enchufes WiFi: Shelly y Tasmota](enchufes-wifi.md)); un segundo Clima, para promediar dos puntos de la sala o usar
uno de respaldo ([Sensores de clima](que-comprar.md#sensores-de-clima)).

**Quizás ya tenés:** la PC, el router WiFi, el celular, el tester y el deshumidificador.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html) ya hay un ambiente de humedad armado, con el deshumidificador.

1. **Poné tus números.** En Control → Ambiente, abrí **Editar** en el ambiente de humedad, escribí **Objetivo** 60 y
   **Banda total** 5, y tocá **Guardar cambios**. La frase de abajo dice «el deshumidificador arranca en 62,5 % y para
   en 57,5 %»: la banda se reparte mitad arriba y mitad abajo del objetivo.

   ![El deshumidificador prende con 62,5 % y apaga con 57,5 %; adentro de la banda sigue como estaba](img/banda-humedad.svg)
2. **Cambiá la humedad simulada.** En el panel **Simulador**, tocá **HR +5 %** hasta pasar 62,5 %. En Estado, mirá que el
   deshumidificador prende; esperá a que la humedad baje a 57,5 % y mirá que para.
3. **Mirá quién manda.** En Más → Equipos, en la Potencia, prendé a mano el deshumidificador. En Control,
   «Quién maneja cada salida ahora» dice que lo maneja el manual: el manual gana sobre el ambiente. Tocá **AUTO** y el
   ambiente vuelve a mandar.

## 4. Armarlo

- El master: [Armar el master](armar-el-master.md).
- El Clima: [Armar el Clima](armar-el-clima.md) y [Dónde va cada sensor](donde-va-cada-sensor.md).
- La Potencia: [Armar el tablero](armar-el-tablero.md). Lo de 220 V: [Qué pedirle al electricista](que-pedirle-al-electricista.md).
- Grabá el Clima ([Instalar Canopilot §3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)) y la Potencia desde su tarjeta en el sitio.
- Con el Clima andando, la prueba de la sal corrige la humedad de su sensor, de 8 a 12 horas ([Armar el Clima › Etapa 7](armar-el-clima.md#etapa-7--alta-en-canopilot)).

## 5. Configurarlo en el master

1. En Más → Equipos, los nodos aparecen como **Nuevo**:
   - En el Clima, con sus señales ya nombradas (por ejemplo `clima1/sht3x_44/rh`), tocá **Registrar las 2 marcadas**.
   - En la tarjeta de la Potencia, dala de alta con [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#alta-potencia-riego): en una salida libre elegí en **Función** «Deshumidificador».
2. En Control → Ambiente, **Agregar ambiente**:
   - **Mira:** Humedad.
   - **Objetivo** y **Banda total:** por ejemplo 60 y 5. Con el objetivo vacío sigue a la fase, sólo si la fase fija la
     humedad en %; si la fase va por VPD, el ambiente dice «la fase controla por VPD» y no regula.
   - **Fuente de medición:** el punto del Clima. Con dos o más puntos se despliega «Cómo se combinan los puntos»
     (promedio, uno solo, principal con respaldo…).
   - **Salidas:** una con **Función** «Deshumidificador»; si no está, **Agregar salida**.
   - Abajo dice cuándo arranca y cuándo para, y cambia mientras editás.
3. Dejá prendido el interruptor de la tarjeta (**Habilitar ambiente**) y tocá **Guardar cambios**.

## 6. Comprobar que anda

Con el deshumidificador conectado a su salida de la Potencia, en Control → Ambiente bajá el objetivo hasta que la humedad actual
quede arriba del número en que arranca (lo dice la frase del editor), y tocá **Guardar cambios**. El deshumidificador prende y en Estado su salida dice ON. Si estuvo
apagado hace poco, espera su mínimo apagado antes de prender ([Deshumidificador](que-comprar.md#deshumidificador)).
Volvé a poner tu objetivo.

## 7. Si no anda

- **El ambiente dice «Sin lectura del sensor: no regula».** El Clima no llega al master: mirá en Estado que su
  humedad tenga «hace» unos segundos ([13 · La web del master, primeros pasos](../aprender/13-web-del-master.md)).
- **La salida dice ON y el deshumidificador no arranca.** Puede que no vuelva a arrancar solo, o que esté en su propio
  modo apagado ([Deshumidificador](que-comprar.md#deshumidificador)).

## Seguí en

- [¿Cómo armo el plan de cultivo por fases?](recorrido-fases.md): el horario de luz y los objetivos que toman los recorridos siguientes.
- [Todos los recorridos](README.md#qué-querés-lograr).
