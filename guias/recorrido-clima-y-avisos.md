**Español** · [English](recorrido-clima-y-avisos.en.md)

# ¿Cómo veo la temperatura y la humedad, y recibo avisos?

El primer recorrido, el más corto: el master, un Clima y Telegram. Es el camino principal para arrancar; después se
suman una salida y un objetivo.

Si ya hiciste [Instalar Canopilot](instalar.md) hasta el paso 4, seguí en el paso 2 de
[5. Configurarlo en el master](#5-configurarlo-en-el-master): Telegram.

## 1. Qué vas a lograr

Ver en el celular la temperatura y la humedad de la sala, y que Telegram te avise si algo falla.

## 2. Qué necesitás

**En la mesa** — etapas 1, 3 y 7 de [Armar el Clima](armar-el-clima.md#etapa-1--el-devkit-solo-grabado), el camino mínimo.

| Cant. | Qué | Precio aprox. | Dónde se elige |
|---|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | PC o Pi que ya tengas: US$ 0; ESP32-S3: US$ 12-16 | [Placas](que-comprar.md#placas) |
| 1 | Devkit ESP32-WROOM-32 | US$ 6-12 | [Placas](que-comprar.md#placas) |
| 1 | Sensor de clima: un módulo SHT30 o SHT31 | US$ 5 | [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | Protoboard de 400 puntos, opcional: para probar en la mesa sin soldar, éste y los demás nodos; nunca queda en la sala | US$ 2 | — |
| 1 | Tira de 40 cables Dupont: hembra-hembra para el sensor directo al devkit; macho-hembra si usás la protoboard | US$ 1,50 | — |
| 1 | Cable USB de datos; quizás ya tenés | US$ 2 | — |
| | **Total del Clima, con protoboard, sin USB y con tu PC de master** | **US$ 15-20** | |

**Para la sala** — etapas 2, 5 y 6 de [Armar el Clima](armar-el-clima.md#etapa-2--el-capacitor-y-el-divisor-del-riel). Se suma a lo de la mesa.

| Cant. | Qué | Precio aprox. | Dónde se elige |
|---|---|---|---|
| 1 | Capacitor de 1000 µF, de 10 V o más, en la entrada del Clima | US$ 0,17-0,35 | [Fuentes](que-comprar.md#fuentes) |
| 2 | Resistencias de 10 kΩ para el divisor del riel | US$ 0,26 el paquete de 10 | — |
| 1 | Cooler de 5 V de 30×30×10 mm, mejor de rulemán | US$ 3-5, estimado por similares | [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 m | Tubo de PVC de 40 mm: es la caja del Clima | US$ 3-4 | [Sensores de clima](que-comprar.md#sensores-de-clima) |
| 1 | Fuente de 5 V, 2-3 A, ajustable a 5,1-5,2 V (la central de la instalación completa, con la Potencia, es de 5 A) | US$ 7-11 | [Fuentes](que-comprar.md#fuentes) |
| 3 m | Cable de cobre de 2×0,5 mm², hasta 10 m; no CCA | US$ 0,50/m | [Fuentes](que-comprar.md#fuentes) |
| 1 | Shield de borneras para el devkit, o soldar | US$ 3,50-7 | — |
| — | Conectores de palanca tipo Wago 221, sólo si la fuente reparte a varios nodos | — | [Fuentes](que-comprar.md#fuentes) |
| 1 | O, si el Clima va solo: cargador de celular de 5 V y 1 A o más, con su cable USB, en lugar de la fuente, el cable y los Wago | — | [Fuentes](que-comprar.md#fuentes) |
| | **Total adicional con 3 m de cable y shield, sin Wago** | **US$ 18-29** | |

Precios de tiendas de electrónica de Buenos Aires, octubre de 2026, al dólar oficial (US$ 1 = $ 1560); fuera de Argentina suelen ser más bajos; mirá la tienda antes de comprar.

**Opcional:** un segundo sensor de clima en el mismo Clima, como respaldo; un sensor de luz BH1750, para que el master
sepa si las luces están prendidas ([Sensores de clima](que-comprar.md#sensores-de-clima)).

**Quizás ya tenés:** la PC, el router WiFi, el celular con Telegram y el tester.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html):

1. En Estado, mirá la temperatura, la humedad y el VPD del punto, con «hace» unos segundos.
2. En el panel **Simulador**, tocá **T +1 °C** dos veces y mirá cómo cambia la lectura en Estado.
3. En Gráficos, mirá cómo queda el cambio en la curva.

Telegram no se prueba en el simulador: necesita tu bot.

## 4. Armarlo

- El master: [Armar el master](armar-el-master.md).
- El Clima: [Armar el Clima](armar-el-clima.md) y [Dónde va cada sensor](donde-va-cada-sensor.md).
- Grabá el Clima ([Instalar Canopilot §3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)).

## 5. Configurarlo en el master

1. En Más → Equipos, el Clima aparece como **Nuevo**, como **Clima 1** y con sus señales ya nombradas, por ejemplo
   `clima1/sht3x_44/temp` y `clima1/sht3x_44/rh`. Tocá **Registrar las 2 marcadas** (con más sensores, el número
   es otro).
2. En Telegram, abrí @BotFather, mandá `/newbot` y copiá el token que te da. En Más → Sistema → Ajustes → Avisos,
   pegalo en **Token del bot**, escribile cualquier cosa a tu bot y tocá **Buscar el chat**: elegí el tuyo y sale un
   aviso de prueba. Si dice que nadie le escribió, mandale `/start` y tocá **Buscar de nuevo**.
3. En el mismo lugar, si querés aviso por temperatura: «Temperatura alta, avisar desde (°C)» y «Temperatura baja,
   avisar por debajo de (°C)» vienen en 0, que es no avisar.

## 6. Comprobar que anda

- **Guardar y probar** dice «Prueba: llegó.» y el mensaje aparece en el celular.
- Desenchufá el Clima: a los 5 minutos llega «Clima 1 sin señal» (de fábrica,
  [Avisos](avisos.md#2-qué-viene-prendido-de-fábrica)). El aviso de sensor sin lectura (10 minutos) sólo llega
  si el equipo sigue conectado y el sensor no lee. Enchufalo de nuevo y las lecturas vuelven a Estado.

## 7. Si no anda

- **El Clima no aparece en Equipos.** Tiene que estar en la misma red que el master. Tocá **Actualizar lista** o
  agregalo por IP en «Agregar equipo» ([Instalar › 4](instalar.md#4-conectá-el-sensor-y-dalo-de-alta-en-el-master)).
- **No llega el mensaje de Telegram.** Revisá el token y el chat, y que le hayas escrito al bot antes de buscar el chat
  ([Avisos](avisos.md#10-si-no-llega-o-llega-de-más)).

## Seguí en

- [Controlar la humedad](recorrido-humedad.md): la primera salida y el primer objetivo.
- [Todos los recorridos](README.md#qué-querés-lograr).
