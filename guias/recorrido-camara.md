**Español** · [English](recorrido-camara.en.md)

# ¿Cómo veo la sala con una cámara?

La Cámara entrega una foto JPEG cuando la pedís desde la web del master o según el horario que configures. No transmite
video ni guarda un timelapse.

## 1. Qué vas a lograr

Ver una foto de la sala en vivo y dejar programadas hasta 48 fotos por día.

**Necesitás un master que admita la Cámara:** [cuál](../Nodos/Camara/README.md#qué-master-la-admite).

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master en una PC con Windows o una Raspberry Pi siempre prendidas | [Placas](que-comprar.md#placas) |
| 1 | Una placa de cámara de la tabla de Cámara; con la AI-Thinker, también la base ESP32-CAM-MB | [Cámara](que-comprar.md#cámara) |
| 1 | Cable USB de datos: graba la placa y, con un cargador de celular de 5 V, también la alimenta | — |
| 1 | Una caja para la sala, con la lente libre | [Cajas](que-comprar.md#cajas) |

**Sólo con la fuente central, en vez de USB**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Capacitor de 1000 µF, de 10 V o más, en la entrada del nodo | [Fuentes](que-comprar.md#fuentes) |
| — | Cable de cobre de dos polos, 0,5 mm² por polo, hasta 10 m | [Fuentes](que-comprar.md#fuentes) |
| — | Conectores de palanca tipo Wago 221, para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |

La cámara no lleva `cp_node`: el master le pide las fotos por WiFi.

## 3. Probalo antes de comprar

El [simulador del sitio](../web/index.html) no tiene cámaras: esta receta se prueba en tu master real, con la Cámara
enchufada (§6).

## 4. Armarlo

- La placa, la alimentación y la altura: [Armar la Cámara](armar-la-camara.md).
- Grabala con ESPHome, no desde el navegador ([Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)).
- Para encuadrar la sala, mirá [Dónde va cada sensor › Cámara](donde-va-cada-sensor.md#cámara).

## 5. Configurarlo en el master

1. En Más → Operar → Cámara → **Agregar cámara**, escribí el **Nombre** y, en **IP o nombre de red**, la IP de tu
   Cámara seguida de `:8080`. Sin puerto, usa 8080.
2. Tocá **Agregar cámara**: antes de guardar, prueba que esa dirección entregue una foto JPEG por HTTP. Si vence el
   plazo o no es JPEG, corregí la dirección y volvé a tocarlo. Una página de ajustes, un video o RTSP no sirven; si
   pegás una URL, se usan sólo la IP y el puerto.
3. Para elegir cuántas fotos saca sola por día, abrí **Configurar** en la tarjeta, cambiá **Fotos por día (0-48)**
   (de fábrica 4) y tocá **Guardar**. Las programadas se toman durante las horas de luz y aparecen en la galería.

«En vivo» es una foto que se renueva cada tantos segundos (**Intervalo en vivo**, en **Configurar**), no video.
**Sacar foto** pide una foto y la guarda.

## 6. Comprobar que anda

Tocá **Sacar foto** y comprobá que se vea la sala. Después elegí una frecuencia de fotos y revisá que la tarjeta muestre la
programación. Desenchufá la cámara: la tarjeta pasa a **Sin conexión** y el resto de la sala sigue igual
([Cámara › Qué pasa ante fallas](../Nodos/Camara/README.md#qué-pasa-ante-fallas)). El equipo real todavía no se probó
con esta receta.

## 7. Si no anda

- **La tarjeta dice sin conexión.** Revisá que la cámara y el master estén en la misma WiFi y que la IP y el puerto sean los del nodo.
- **La prueba no recibe JPEG o vence el plazo.** Abrí `http://<IP>:8080/` en el navegador: tiene que mostrar una foto,
  no una página de ajustes. Comprobá que el master y la cámara estén en la misma red y volvé a probar antes de agregar.
- **No aparece Cámara en el menú.** Ese master no la admite ([cuál sí](../Nodos/Camara/README.md#qué-master-la-admite)).
- **No aparece una foto nueva.** La placa sólo toma una foto cuando el master se la pide; no hay video ni timelapse.
- **La cámara no tiene WiFi.** Levanta su propia red de rescate, con la clave `fallback_password` de `secrets.yaml`, pero esa
  red no trae página para cargar la WiFi (la receta no incluye el portal cautivo). Corregí `wifi_ssid` y `wifi_password` en
  `secrets.yaml` y grabala de nuevo por USB ([Instalar › Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)).

## Seguí en

- [¿Cómo armo una regla?](usar-reglas.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
