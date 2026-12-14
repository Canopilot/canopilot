**Español** · [English](README.en.md)

# Nodo Aire

ESP32-WROOM-32 (`esp32dev`) con un **LED infrarrojo externo y transistor**, apuntado al receptor del split. No hace falta abrir el equipo; el control original sigue funcionando.

Anda en un split real. El nodo envía órdenes sin confirmar recepción. Un DS18B20 opcional mide la salida del aire. GPIO27 queda libre.

Guía: [Armar el Aire](https://canopilot.com/guias/armar-el-aire.html). Recorrido: [Controlar el aire acondicionado](https://canopilot.com/guias/recorrido-aire.html).

## Armado

Materiales: devkit ESP32, fuente USB de 5 V, LED IR de 940 nm, transistor NPN (por ejemplo 2N2222), resistencias de **100 Ω**, **1 kΩ** y **10 kΩ**, cables y aislación. Identificá las patas del transistor en la hoja de datos del componente exacto: cambian según fabricante y encapsulado.

- VIN (5 V del USB) → **100 Ω** → ánodo del LED IR.
- Cátodo del LED → colector del NPN; emisor → GND del ESP32.
- GPIO25 → **1 kΩ** → base del NPN.
- **10 kΩ** entre base y emisor, para mantener apagado el LED durante el arranque.
- Alimentá el devkit por USB. Nunca alimentes el LED desde un GPIO.

![Esquema del Aire: VIN con 100 Ω al LED IR y el LED al colector de un NPN; GPIO25 con 1 kΩ a la base y 10 kΩ a masa; el DS18B20 opcional en GPIO26 con 4,7 kΩ a 3V3](diagramas/esquema.png)

Con caídas aproximadas de 1,2 V en el LED y 0,2 V en el transistor: `(5 − 1,2 − 0,2) / 100 ≈ 36 mA` durante una marca. Usá un LED que admita esa corriente y una resistencia de 100 Ω de ¼ W. El transistor da alcance; no conectes el LED directo al GPIO. [PINOUT.md](PINOUT.md) resume las conexiones.

Dejá `ir_portadora: "50%"`. La portadora suele ser 38 kHz y la fija cada protocolo. Empezá a **1-3 cm** de la ventana del receptor, apuntá el LED hacia ella y fijalo sin tapar ventilaciones. Aislá las conexiones. Ningún cable entra al split.

## Sensor opcional de salida

Podés poner un solo **DS18B20 en la rejilla**: VDD a 3,3 V, DATA a **GPIO26** y una resistencia de **4,7 kΩ** entre DATA y 3,3 V (o un módulo que ya la traiga). Detalle en [PINOUT.md](PINOUT.md#sensor-opcional-de-salida-ds18b20). Publica `sensor/Salida del aire` cada 30 s. Sin sonda, queda sin dato y el nodo funciona igual. Se detecta al arrancar: si la conectás después, reiniciá el nodo.

## ESP32-C3 SuperMini

En lugar del devkit, con `Nodos/Aire/aire-c3.yaml`: el mismo firmware, con el LED IR (la base del transistor) en **GPIO4** y el DS18B20 opcional en **GPIO5**; el resto del armado es el de arriba ([PINOUT](PINOUT.md#esp32-c3-supermini)). No se graba desde el navegador: sólo con ESPHome, como en [Cargar el nodo](#cargar-el-nodo), con `Nodos/Aire/aire-c3.yaml` en el comando. La receta todavía no se verificó.

## Cargar el nodo

**Desde el navegador, sin compilar:** en [canopilot.com](https://canopilot.com), tarjeta del Aire, **Grabar**,
con Chrome o Edge en una compu y la placa sola por USB; al final te pide la WiFi. Lo que sigue es para
cambiar la receta o grabar sin navegador.

Las claves van en `recipes/secrets.yaml`: copiá `recipes/secrets.example.yaml` y completá WiFi, clave OTA y la IP del master. `Nodos/Aire/secrets.yaml` es un enlace que genera `tools/sincronizar_nodos.py`; no lo copies a mano. No publiques `secrets.yaml`.

Desde la carpeta del repo, con ESPHome **2026.8.2** (cambiá `COMn` por el puerto de la placa):

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Aire/aire.yaml COMn
```

Primera carga por USB: con **BOOT apretado** mientras conecta, porque muchas placas devkit no entran solas en modo descarga (`docs/HARDWARE.md` §1). Las siguientes cargas, por red (OTA), cambiando `COMn` por la IP del nodo.

`comun/` lo genera `tools/sincronizar_nodos.py`; no se edita a mano.

La fábrica ofrece consigna de **18-28 °C**, inicial 24 °C. `consigna_min` y `consigna_max` (en `substitutions`) cambian el rango al recompilar: usá límites que admita el equipo. `barrido_pausa` fija la separación del barrido (8 s). No hay `remote_receiver`.

## Alta en Canopilot

1. Encendé el nodo y esperá la WiFi. En **Equipos**, confirmá el nodo `cp-aire`.
2. En **Configurar salidas**, elegí la **Función** «Aire» para el switch del nodo. Aire va sólo en un equipo que maneja el aire por IR: un relé o un enchufe no. La casilla «Apagar si queda prendida sin dueño» no aplica a ese aire: el master lo maneja por consigna. Si otro equipo (un `climate/` o el `IRHVAC` de un Tasmota IR) también tiene la función Aire, manda el nodo y un aviso nombra el que queda sin control.
3. En la página Aire del master, **Configurar equipo** si todavía no hay equipo confirmado; **Cambiar protocolo** si lo hay. Elegí **Tipo: Frío** o **Frío y calor**. Sólo con «Frío y calor» aparece Calor en Modo. El botón Calor sigue visible en la web del nodo, pero rechaza la orden para un equipo sólo frío.
4. Modos: **Dinámico**, **Fijo** y **Manual**. El master reenvía ON cada 30 min. Tras una emergencia de calor el modo queda en **Frío**: si usabas Calor, volvé a elegirlo. Estados e incidencias en [docs/API.md](https://github.com/canopilot/canopilot/blob/main/docs/API.md), lista de estados.

Hace falta el master con el módulo Aire; grabar el nodo no lo actualiza.

## Protocolo

Inicialmente queda **Sin elegir**: un nombre de marca no asegura compatibilidad.

1. Si conocés el protocolo, elegilo en **Protocolo**.
2. Si no, apuntá el LED y tocá **Buscar**. Envía frío con el ventilador en Auto, a la temperatura de prueba del firmware, un candidato cada 8 s. Seguí **Asistente** y tocá **¡Ese!** cuando responda el equipo. Se conservan el último protocolo enviado y el anterior, para cubrir tu demora.
3. Probá el candidato con **Prender** (modo, consigna y ventilador actuales), **Apagar**, **Mínima** y **Máxima** (pruebas con la consigna mínima y máxima) y **Calor** si corresponde. Las pruebas no cambian tus ajustes. Un pitido no alcanza: verificá el display, la temperatura y que el equipo apague. Respetá las pausas del compresor que indique el fabricante.
4. Guardá el equipo confirmado en el master. Un candidato o la selección del nodo no prueban recepción ni compatibilidad.

**Cancelar** detiene la búsqueda. Lo ya emitido no se puede retirar. Mientras corre el barrido, Prender, Apagar y las pruebas no envían nada: frenalo con ¡Ese! o Cancelar. Cambiar Protocolo también detiene la búsqueda.

Si ninguno responde, revisá alimentación, orientación y cableado del LED, y repetí. Eso no alcanza para declarar incompatible al split. Algunos protocolos no ofrecen todos los modos o ventiladores: el Asistente avisa si el codificador rechaza una combinación.

## Catálogo

**82 candidatos** de ESPHome 2026.8.2: 27 nativos y 55 de HeatpumpIR. Fuente: [IR Remote Climate de ESPHome](https://esphome.io/components/climate/climate_ir/).

Orden de prueba: **BGH AUD, Philco PHS32, Carrier MCA/NQV/Qlima 1/Qlima 2, Midea IR, Coolix, Noblex, Hisense AUD, Samsung AQV/FJM/AQV12MSAN y LG IR**; después, el resto de nativos, siete modelos Gree y el resto de HeatpumpIR. Ninguna marca confirma un modelo concreto. Nativos y alternativas HeatpumpIR son candidatos separados, aunque compartan fabricante.

## Control y contrato

- `switch/Aire`: último comando transmitido por el nodo, **no estado observado** del equipo.
- `sensor/Salida del aire`: temperatura de la rejilla, opcional; sin dato si no hay sonda.
- `select/Protocolo`, `select/Tipo`, `select/Modo`, `select/Ventilador`; `number/Consigna`.
- `button/Prender`, `button/Apagar`, `button/Mínima`, `button/Máxima`, `button/Calor`, `button/Buscar`, `button/¡Ese!`, `button/Cancelar`.
- `text_sensor/Asistente`: guía para la persona. `text_sensor/Candidatos`: JSON con `estado` (`idle`, `running`, `found`, `cancelled`, `done`), `candidatos`, `protocolo`, `paso` y `total`.

Los nombres son exactos, con acentos; codificalos al armar una URL. Ajustes y botones son de configuración; el asistente y sus candidatos, de diagnóstico.

Al arrancar o restaurar, el nodo no transmite. Cambiar Protocolo o Tipo cancela las reaplicaciones pendientes. Tras un Prender o un Aire ON, los cambios de Modo, Consigna y Ventilador se reenvían por IR con una espera de 300 ms. Apagar envía OFF por el protocolo elegido. Buscar actualiza el último comando y pausa la reaplicación hasta una prueba o un nuevo ON.

El protocolo se guarda **por nombre**, no por posición en el catálogo, así un cambio de orden no lo cambia. Confirmación y fecha de prueba viven en el master. Protocolo y Tipo se guardan en flash a los 2 s de cambiarlos; los demás ajustes y el último comando, dentro del minuto. El control original puede dejar desfasado el estado que muestra Aire.

## Pendiente

- Cada protocolo de la lista, uno por uno: sólo se probó el del split propio.
- Página de banco (`web.html`): sin hacer.
- Varios aires: hoy el master maneja uno solo; un segundo quedaría sin control.
