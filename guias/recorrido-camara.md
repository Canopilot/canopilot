**Español** · [English](recorrido-camara.en.md)

# ¿Cómo veo el cuarto con una cámara?

La Cámara entrega una foto JPEG cuando la pedís desde la web del master o según el horario que configures. No transmite
video ni guarda un timelapse.

## 1. Qué vas a lograr

Ver una foto de la sala en vivo y dejar programadas hasta 48 fotos por día.

**Necesitás el master en una PC o una Raspberry Pi.** La ruta Cámara sigue disponible en ESP32 para explicar que ese master no admite capturas; no ofrece un alta que no pueda ejecutar.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master en una PC con Windows o una Raspberry Pi siempre prendidas | [Placas](que-comprar.md#placas) |
| 1 | Una placa de cámara de la tabla de Cámara; con la AI-Thinker, también la base ESP32-CAM-MB | [Cámara](que-comprar.md#cámara) |
| 1 | Capacitor de 1000 µF, de 10 V o más, en la entrada del nodo | [Fuentes](que-comprar.md#fuentes) |
| — | Cable de cobre de dos polos, 0,5 mm² por polo, hasta 10 m | [Fuentes](que-comprar.md#fuentes) |
| 1 | Una caja para el cuarto, con la lente libre | [Cajas](que-comprar.md#cajas) |

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| — | Conectores de palanca tipo Wago 221, para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |

La cámara no lleva `cp_node`: el master le pide las fotos por WiFi.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html), abrí Más → Operar → Cámara. Agregá una cámara simulada y tocá **Sacar foto**:
la tarjeta muestra la foto; elegí también fotos por día y guardá para ver cómo queda la programación.

## 4. Armarlo

- La placa, la fuente, la altura y el alta en el master: [Armar la Cámara](armar-la-camara.md).
- Para encuadrar la sala, mirá [Dónde va cada sensor › Cámara](donde-va-cada-sensor.md#cámara).

## 5. Configurarlo en el master

En Más → Operar → Cámara → **Agregar cámara**, poné un nombre, la IP del nodo y el puerto 8080. El endpoint debe entregar un JPEG con `GET http://<IP>:<puerto>/`: no sirve una página de administración, un stream de video ni RTSP. El transporte actual usa HTTP; no admite HTTPS ni rutas personalizadas. Si pegás una URL, se toman el host y el puerto.

**Agregar cámara** prueba el endpoint antes de guardar. Esperá la comprobación del JPEG: si vence el plazo o el formato no sirve, corregí la dirección y reintentá; no se incorpora una ficha por una prueba fallida. Después elegí cuántas fotos por día querés, hasta 48. **Sacar foto** pide y muestra una foto en vivo; las programadas aparecen en la galería.

## 6. Comprobar que anda

Tocá **Sacar foto** y comprobá que se vea la sala. Después elegí una frecuencia de fotos y revisá que la tarjeta muestre la
programación. El equipo real todavía no se probó con esta receta.

## 7. Si no anda

- **La tarjeta dice sin conexión.** Revisá que la cámara y el master estén en la misma WiFi y que la IP y el puerto sean los del nodo.
- **La prueba no recibe JPEG o vence el plazo.** Abrí el endpoint de snapshot, no la web de ajustes. Comprobá que el master PC pueda acceder y volvé a probar antes de agregar.
- **El master dice que Cámara no está disponible.** El master ESP32 no implementa el transporte de capturas; usá el master PC para esta función.
- **No aparece una foto nueva.** La placa sólo toma una foto cuando el master se la pide; no hay video ni timelapse.
- **La cámara no tiene WiFi.** Levanta su propio punto de acceso de rescate; los datos de acceso salen de la receta.

## Seguí en

- [Armar la Cámara](armar-la-camara.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
