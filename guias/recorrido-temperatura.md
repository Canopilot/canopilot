**Español** · [English](recorrido-temperatura.en.md)

# ¿Cómo controlo la temperatura?

Un termostato del master: un calefactor que sube la temperatura y un extractor que la baja con el aire de afuera. Los
números de ejemplo son para aprender a usarlo, no una recomendación de cultivo.

## 1. Qué vas a lograr

Que el calefactor y el extractor mantengan la temperatura de la sala en el número de la fase, solos.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | Clima: un devkit ESP32-WROOM-32 y un sensor de clima (SHT3x o SHT4x), en su tubo de PVC con el cooler de 5 V | [Placas](que-comprar.md#placas), [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | La Potencia Waveshare (ESP32-S3-ETH-8DI-8RO), la recomendada: trae el ESP32 y 8 relés, dos para lámparas (CH1-CH2) y seis salidas libres | [Placas](que-comprar.md#placas) |
| 1 | Calefactor cuya corriente entre en el relé; si no entra, un contactor | [Equipos de clima](que-comprar.md#equipos-de-clima) |
| 1 | Extractor, en una salida libre | [Equipos de clima](que-comprar.md#equipos-de-clima) |

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Fuente de 12 o 24 V y 1 A o más para la Potencia (acepta de 7 a 36 V): va aparte, por bornera | [Fuentes](que-comprar.md#fuentes) |
| 1 | Opcional, con la 8DI-8RO: cable de red de la Potencia al router; sin él, va por WiFi, con su antena | [Placas](que-comprar.md#placas) |
| 1 por nodo | Capacitor de 1000 µF y cable de cobre de dos polos, 0,5 mm² por polo, hasta 10 m | [Fuentes](que-comprar.md#fuentes) |
| — | Conectores de palanca tipo Wago 221 para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |
| 1 | Caja IP65 con prensacables para la Potencia, con su diferencial, térmica y fusibles | [Cajas](que-comprar.md#cajas), [Qué pedirle al electricista](que-pedirle-al-electricista.md) |

**Opcional:** con más de seis equipos, un devkit WROOM con módulos de relés llega a 12 salidas ([Placas](que-comprar.md#placas)).

**Quizás ya tenés:** el calefactor, el extractor y el tester.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html) hay un ambiente de temperatura sin salidas: sólo vigila.

1. En Control → Ambiente, abrí **Editar** en el de temperatura: el objetivo sale de la fase, y la **Banda total** es
   de 2 °C, la mínima.
2. En el panel **Simulador**, tocá **T +1 °C** hasta salir de la banda. El ambiente pasa a «fuera de banda»: sin
   salidas, avisa y no prende nada.
3. Pensá qué haría con un calefactor y un extractor: la banda se reparte mitad arriba y mitad abajo del objetivo. Con
   objetivo 25 °C y banda total 2 °C, el calefactor arranca en 24 °C y para en 26 °C; el extractor arranca en 26 °C y
   para en 24 °C.

## 4. Armarlo

- El master: [Armar el master](armar-el-master.md).
- El Clima: [Armar el Clima](armar-el-clima.md) y [Dónde va cada sensor](donde-va-cada-sensor.md).
- La Potencia: [Armar el tablero](armar-el-tablero.md). Como criterio, el calefactor va en NA (normal abierto; en la placa dice NO) para que sin 5 V se apague, y la corriente tiene que entrar en el
  relé ([Potencia › Qué hace cada salida](../Nodos/Potencia/README.md#salidas-configurables)).
- Lo de 220 V: [Qué pedirle al electricista](que-pedirle-al-electricista.md).
- Grabá el Clima ([Instalar Canopilot §3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)) y la Potencia desde su tarjeta en el sitio.

## 5. Configurarlo en el master

1. En Más → Equipos, los nodos aparecen como **Nuevo**:
   - En el Clima, con sus señales ya nombradas (por ejemplo `clima1/sht3x_44/temp`), tocá **Registrar las 2 marcadas** (con más sensores, el número es otro).
   - En la tarjeta de la Potencia, dala de alta con [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#alta-potencia-riego): en una salida libre elegí en **Función** «Calefactor» y en otra, «Extractor». En **Revisar y guardar** aparece «Confirmo que en … está conectado el calefactor»: tildala, porque sin esa tilde **Guardar salidas** queda deshabilitado.
2. En Más → Cultivo → Fases, la temperatura de día y de noche de cada fase: es el objetivo del termostato si el
   ambiente no pone uno propio.
3. En Control → Ambiente, **Agregar ambiente**: **Mira** Temperatura, la **Banda total**, la **Fuente de medición** (el
   punto del Clima) y dos salidas con **Agregar salida**: **Función** «Calefactor» y **Función** «Extractor». En el
   extractor, el **Sentido** se elige porque depende del aire de afuera: si afuera está más fresco, baja.
4. Abajo dice cuándo arranca y cuándo para cada uno. Dejá prendido el interruptor de la tarjeta (**Habilitar
   ambiente**) y tocá **Guardar cambios**.

## 6. Comprobar que anda

Con el calefactor enchufado, en Control → Ambiente subí el objetivo del ambiente hasta que la temperatura actual quede
abajo del número en que arranca el calefactor (lo dice la frase del editor), y tocá **Guardar cambios**. El calefactor prende y en Estado su salida dice ON. Volvé a dejar el
objetivo vacío para que rija el de la fase.

## 7. Si no anda

- **El calefactor no aparece entre las funciones del ambiente.** El ambiente ofrece sólo las funciones que mueven lo
  que mira: revisá que la salida tenga la **Función** en Equipos, en **Configurar salidas** ([13 · La web del master, primeros pasos](../aprender/13-web-del-master.md)).
- **El relé hace clic y el calefactor no prende.** Revisá el cableado del lado de 220 V con el electricista
  ([Qué pedirle al electricista](que-pedirle-al-electricista.md)).

## Seguí en

- [Controlar el aire acondicionado](recorrido-aire.md), si la sala tiene uno.
- [¿Cómo manejo las luces?](recorrido-luces.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
