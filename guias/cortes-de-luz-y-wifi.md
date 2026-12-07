**Español** · [English](cortes-de-luz-y-wifi.en.md)

# ¿Qué pasa si se corta la luz o la WiFi?

Si el master deja de estar disponible, los nodos Canopilot con salidas repiten su actividad reciente como respaldo. Los equipos ajenos quedan como estaban, salvo la bomba y la válvula de riego en un Shelly, que se apagan solas al vencer el tiempo que el master les mandó.

## 1. Qué vas a lograr

Saber qué sigue funcionando durante un corte, qué depende de tener hora y cómo retoma el master.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master y los nodos de tu instalación | [Nodos](../Nodos/README.md) |
| 1 | La receta y el horario local del master | [Armar el master](armar-el-master.md) |

Con 3 minutos sin el master, el respaldo repite el prendido/apagado de cada salida en las últimas 48 horas, agrupado por
franjas de 15 minutos de fábrica: en cada franja, lo que hizo ayer y anteayer a esa hora. Una franja sin historia
completa en esos dos días (un nodo recién grabado, o con menos de un día con el master) deja la salida apagada.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html), mirá Estado y las lecturas mientras corre el cuarto simulado. El simulador
no representa un corte real de alimentación o WiFi; para los detalles del respaldo, leé lo que sigue.

## 4. Armarlo

- El master y cada nodo tienen su guía: [Armar el master](armar-el-master.md), [el tablero](armar-el-tablero.md),
  [el Clima](armar-el-clima.md), [Riego](armar-el-riego.md).

## 5. Configurarlo en el master

No hay un modo de emergencia para activar. Con el master ausente, los nodos con salidas usan el respaldo guardado en el
nodo. Conectados a la red toman hora sincronizada. Si reinician sin poder sincronizar, usan la última hora real guardada
más el tiempo de funcionamiento desde que arrancaron: esa hora estimada queda corrida por lo que duró el corte.

## 6. Comprobar que anda

- **Potencia y Riego:** repiten aproximadamente el duty de las últimas 48 horas por franja horaria. Un toque manual en
  el nodo dura hasta la franja siguiente.
- **Luces:** la Potencia termina la franja de luz en curso y después sigue el horario sola, contando con su reloj
  interno, hasta que vuelva el master. Si la Potencia se reinicia sin el master, las luces quedan apagadas.
- **CO₂:** la válvula queda cerrada en respaldo, porque el nodo no sabe si hay luces y extracción seguras. Si se corta
  el master con la válvula abierta, el nodo la cierra al vencer el pulso máximo configurado (30 s de fábrica).
- **Clima:** mide en el nodo; sin el master no puede entregarle las lecturas. La Cámara no toma fotos sin pedidos del
  master; si pierde WiFi, levanta su punto de acceso de rescate.
- **Si vuelve la tensión sin red:** las luces quedan apagadas hasta que vuelva el master. Con hora estimada, el riego
  sigue su perfil; CO₂ queda cerrado y las otras salidas repiten su duty promedio. Sin ninguna hora, el riego queda
  apagado.

Cuando el master vuelve, retoma el control y los nodos dejan de repetir. Si usás una PC como master, que arranque sola al
volver la luz depende del ajuste de encendido tras pérdida de corriente de la PC.

## 7. Si no anda

- **No vuelve el master de la PC.** Revisá en el firmware de la PC el ajuste de encendido cuando vuelve la corriente; el repo indica que hay que configurarlo.
- **No vuelven las tareas con horario.** Revisá que el master tenga hora válida; la hora estimada del nodo no sustituye la hora del master.
- **La Cámara no aparece.** Revisá su WiFi; si no tiene conexión, su punto de acceso de rescate permite volver a configurarla.

## Seguí en

- [Armar el master](armar-el-master.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
