**Español** · [English](ATAJOS.en.md)

# Atajos — botones configurables que fuerzan salidas por un rato

Un atajo es un botón de la portada que fuerza un grupo de salidas por un rato y después devuelve el control a
la automatización. De fábrica vienen **Estoy en la sala** y **Fumigar**; se pueden tener hasta 4.

## Qué ve el usuario

- **Estado (portada):** una fila de botones, uno por atajo, con su ícono y su nombre. Sin descripción. Los de fábrica aparecen sólo si la sala tiene todas las salidas que usan; editados, siempre.
- Al tocar uno se abre un panel con lo que va a hacer (cuánto dura, qué salidas actúan y cuáles no tiene la sala);
  **Lanzar** (o **Lanzar igual**) lo arranca y el botón muestra la cuenta regresiva (`■ 12:34`). Tocarlo de nuevo
  lo para (Stop). Tocar otro atajo reemplaza al activo. Volver a tocar uno después de pararlo arranca de cero.
  No hay "Extender".
- **Control › Atajos:** hasta 4. Cada uno: nombre, minutos (1-1440) y una lista de acciones (destino y qué hace;
  cada destino una vez). Abajo de cada atajo, "Agregar acción" al lado de "Quitar atajo".

## Destinos y acciones

Un destino es un rol de la sala (todas sus salidas) o uno de dos grupos:

| Destino | Acciones posibles |
|---|---|
| `co2`: `co2_valvula`, `co2`, la clave `/co2` y las salidas que suben CO₂ en un controlador | apagar |
| `riego`: bomba, zonas y válvulas de enclavamiento; corta el riego en curso y su cola | apagar |
| `luz` | apagar · luz al X % · prender al X % (1-100, sólo si alguna salida `luz` es una `light` con la tilde Regulable) |
| `extractor`, `ventilador`, `deshumidificador`, `humidificador`, `calefactor` | apagar · prender |

La web ofrece los destinos que la sala tiene. Una acción guardada cuyo destino se quedó sin salidas aparece en el
grupo "Sin salidas todavía" y se guarda igual: al activar el atajo, esa acción no hace nada. **Nunca prender CO₂ ni riego desde un atajo.**
La restricción se aplica a la salida física: tampoco se fuerza `on` por otro destino que alcance esa
salida, ni por la base de `ventilador`. Incluye la bomba y válvula conservadas por un riego en curso.
Una acción `level` se puede guardar sin luz regulable: se conserva y no hace nada hasta que exista.

De fábrica (si la config no trae `shortcuts`):
- `presencia` · "Estoy en la sala" · 15 min · co2 apagar.
- `fumigar` · "Fumigar" · 30 min · co2, extractor, ventilador y luz: apagar.

## Cómo actúa

- **Apagar / prender** (`Room::set_presence` y `output_paused` en `room.cpp`): al arrancar suelta los reclamos de esas salidas, fuerza el estado en cada tick, le gana
  a manual, reglas y controladores, y saca del outbox las órdenes contrarias. Al terminar no reproduce un
  `on` previo: vuelve a mandar la automatización.
- **Prender al X %:** prende la luz, también de noche, a ese porcentaje; al terminar vuelve al horario.
- **Luz al X %:** no prende luces apagadas. Mientras dure, si la luz está prendida, el master le manda
  X % (DIM) y no deja pasar otros DIM a esa salida; los guarda como "nivel normal". Al terminar, si está
  prendida, le manda el nivel normal: el último DIM que recibió o pidió antes o durante el atajo; si no hay
  ninguno, 100 %.
  Si al terminar está apagada, conserva la restauración pendiente hasta su próximo encendido.
- **Rampa:** en una luz regulable, apagar, el X % y la vuelta al nivel normal tardan 5 s, como el manual
  (`kHandRampMs` en `room.cpp`). Lo que vuelve a mandar el horario usa la "Rampa luces" del nodo.
- Uno activo a la vez. El atajo activo persiste: tras un reinicio sin hora sigue activo hasta poder comparar el fin; ilegible = queda pausado
  el CO₂ hasta Stop. El atajo activo guarda copia de sus acciones: editar la config no lo cambia.

## Ventilación y CO₂ sin extractor

- **Rol `ventilador` prendido por defecto:** base `on` reafirmada en cada tick (causa "ventilación").
  Manual, regla con duración y atajo le ganan. Así la ventilación vuelve sola al terminar un atajo.
  Una regla que apaga un ventilador sin duración se ignora con un evento explicativo; el editor exige
  una duración para ese apagado, para evitar un pulso OFF/ON al retomar la base.
- **CO₂ sin extractor:** si no hay ninguna salida con el `exhaust_role` del controlador, el controlador se
  guarda igual y la barrera del extractor se da por cumplida (`Room::exhaust_safe_` en `room.cpp`). Con extractor
  asignado, la barrera rige.
  Un nombre `exhaust_role` desconocido no cumple la barrera: bloquea CO₂ con motivo y alerta visibles,
  pero se conserva en configuración y respaldos. Son conocidos los roles de salida de fábrica y los
  personalizados que tienen alguna salida asignada.

Un manual con `level` sólo envía DIM a una salida regulable. El pedido se consume al enviarse; un
reporte viejo, incluido el DIM impuesto que llegue después de Stop, no vuelve a armar ese pedido.

## API

- `shortcuts` es una sección más de la config (`kSections`, respaldo incluido):
  `[{"id":"fumigar","name":"Fumigar","minutes":30,"actions":[{"target":"luz","do":"level","percent":10}]}]`,
  `do` ∈ `off|on|level`. Se valida contra la tabla de arriba.
- `POST /cp/api/shortcut {"id":"fumigar"}` arranca (reemplaza al activo; requiere hora válida).
  `POST /cp/api/shortcut/stop` termina.
- `GET /state` → `"shortcut":{"active":true,"id":"fumigar","name":"Fumigar","until_epoch":…,"remaining_s":…}`
  (`remaining_s:null` sin hora).
