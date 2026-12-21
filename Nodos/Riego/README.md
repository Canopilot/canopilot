**Español** · [English](README.en.md)

# Nodo Riego

**Qué te deja hacer:** regar: la bomba y hasta seis zonas, con el programa en el master; con los flotantes, no riega
con el tanque vacío. Le alcanza con el master: no necesita la Potencia. Recorrido: [Regar](https://canopilot.com/guias/recorrido-riego.html). Guía de armado: [Armar el Riego](https://canopilot.com/guias/armar-el-riego.html).

**Qué necesitás:** un devkit ESP32-WROOM-32, un módulo de relés de 4 u 8 canales, un capacitor de 1000 µF, cable de
5 V hasta la fuente central (o, en lugar de esas cuatro, una placa Waveshare con los relés incluidos:
[PINOUT › Placas Waveshare](PINOUT.md#placas-waveshare)), una caja IP65, la bomba y una válvula por zona que cierre sola sin tensión. Lo de
220 V, si nunca lo cableaste, lo hace un electricista matriculado
([Qué pedirle al electricista](https://canopilot.com/guias/que-pedirle-al-electricista.html)). La lista completa, en
[PINOUT › Materiales](PINOUT.md#materiales);
qué buscar de cada pieza, en [Qué comprar y qué evitar](https://canopilot.com/guias/que-comprar.html).

ESP32-WROOM-32 (devkit de 38 o 30 pines, `esp32dev`) con un módulo de relés de disparo en bajo, de 4 u 8 canales. Maneja la bomba de riego y hasta seis zonas
(una válvula por zona, que cierre sola sin tensión); cada carga puede ser de 220 V o de una
fuente aparte, y zonas y flotantes son opcionales. Lee los dos flotantes del tanque de solución: con el tanque vacío, el riego se traba solo
en el nodo, sin pasar por WiFi; sirve mientras el tanque quede a pocos metros del nodo. El desagote no es parte del sistema: desagüe directo o tu
propia bomba, aparte.

Los flotantes del tanque de solución vienen apagados de fábrica: «Flotantes instalados» queda destildado hasta que
los instales.

- **Web del nodo:** [web.html](web.html), pinout interactivo, cableado, grabado y banco. Se abre sola, sin internet.
- Receta: [`riego.yaml`](riego.yaml) (esta carpeta).
- Placas Waveshare con los relés incluidos, el mismo firmware: ESP32-S3-ETH-8DI-8RO o ESP32-S3-POE-ETH-8DI-8RO en `riego-s3.yaml` (bomba y seis zonas, por WiFi o cable de red) y ESP32-S3-Relay-6CH en `riego-s3-6ch.yaml` (bomba y cinco zonas, WiFi). Cableado: [PINOUT.md](PINOUT.md#placas-waveshare).
- Compilar: las claves van en el `secrets.yaml` de esta carpeta: copiar `secrets.example.yaml` con ese nombre y completar WiFi, clave OTA y la IP del master. En el repo completo ya existe como enlace a `recipes/secrets.yaml` (lo genera `tools/sincronizar_nodos.py`): se completa ése, sin copiarlo a mano. Después, correr `esphome run riego.yaml` (ESPHome 2026.11.3). Lo común que usa (componentes, paquetes y docs generales) viene en `comun/`.
- Cableado pin por pin: [PINOUT.md](PINOUT.md). Esquema: [diagramas/esquema.png](diagramas/esquema.png).
- Banco y puesta en marcha: [`comun/docs/PUESTA-EN-MARCHA.md`](comun/docs/PUESTA-EN-MARCHA.md) §2 (grabar), §3 (alta en Equipos y avisos) y §4 (primeras comprobaciones).
- Por qué está así cada salida: [`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.md) §2 (fila «Riego») y §3 (alimentación).

## Qué hace cada salida

| Salida | GPIO | Carga | Contacto | Sin 5 V o durante un reinicio |
|---|---|---|---|---|
| Bomba | 16 | bomba de riego | COM–NO (recomendado) | suelta: apagada |
| Zona 1 | 17 | válvula esférica motorizada | COM–NO (recomendado) | suelta: la válvula cierra |
| Zona 2 | 18 | válvula esférica motorizada | COM–NO (recomendado) | suelta: la válvula cierra |
| Zona 3 | 21 | válvula esférica motorizada | COM–NO (recomendado) | suelta: la válvula cierra |
| Zona 4 | 22 | válvula esférica motorizada | COM–NO (recomendado) | suelta: la válvula cierra |
| Zona 5 | 23 | válvula esférica motorizada | COM–NO (recomendado) | suelta: la válvula cierra |
| Zona 6 | 13 | válvula esférica motorizada | COM–NO (recomendado) | suelta: la válvula cierra |

Los GPIO son los del devkit; los de la ESP32-C3 SuperMini (`riego-c3.yaml`: la bomba, las zonas 1 y 2 y los flotantes) y los de las otras placas, en [PINOUT › Otras placas](PINOUT.md#otras-placas).

Al arrancar, ESPHome pone todas las salidas en apagado; antes de eso el pin flota y el módulo no dispara. Sin el 5 V
de JD-VCC ninguna bobina puede cerrar.

- **Bomba de riego:** fusible recomendado en el vivo o el +; si es de continua, diodo en paralelo, con la banda del lado del + (HARDWARE §3). Arranca con una zona abierta, o sin zona si
  `bomba_sin_valvulas: "true"`. Con zona, la bomba espera «Bomba demora apertura» (10 s de fábrica) desde que la zona
  se energiza: es el tiempo para abrir la válvula esférica.
- **Zonas:** «Zona min abierta» de fábrica 30 s (rango 30-3600). Por debajo de ese mínimo la válvula puede quedar
  abierta. «Zona max abierta» en 0 bloquea nuevas aperturas.
- **Válvulas:** las esféricas motorizadas con capacitor de retorno cierran solas al quitarles tensión, pero necesitan
  unos 30 s prendidas para cargarlo; el nodo lo hace cumplir (HARDWARE §5). Verificar en banco que sin tensión queda
  cerrada, y la tensión en la etiqueta antes de conectarla (HARDWARE §3). Ojo con la rosca
  (NPT o BSP).
- **Zonas:** todas opcionales, también la 1. Una zona sin relé cableado no hace nada, y en el master queda sin función (Equipos).
- **Qué se usa:** todo es opcional: cablear sólo lo que se use y asignar las funciones en el master (Equipos). Lo mínimo es
  sólo la bomba, con `bomba_sin_valvulas: "true"`; bomba de demanda, presostato o gravedad = sólo zonas. Lo que no
  se cablea no hace nada: no hace falta tocar la receta.
- **Libres:** GPIO4, 14, 19, 25, 26 y 33 no se usan ([PINOUT](PINOUT.md#pines-libres)).

## Entradas

| GPIO | Entrada | Lectura |
|---|---|---|
| 27 | flotante BAJO del tanque de solución | contacto a GND; mojado = cerrado = nivel 0; filtro de 5 lecturas |
| 32 | flotante CORTE del tanque de solución | igual |

## Flotantes del tanque de solución

- **Qué son:** dos flotantes de contacto (reed). BAJO (GPIO27) da el aviso «Tanque de riego bajo» y no corta nada. CORTE
  (GPIO32) traba: con CORTE seco la bomba de riego no arranca y, si anda, se corta. La traba vive en el nodo, sin master.
- **Compra y montaje:** reed con rosca M16 (agujero de 16 mm), 0,5 A máx. Se invierten dando
  vuelta el flotante en su vástago: montarlos para que cierren a GND (con agua, contacto cerrado = nivel 0). **Probarlos
  con tester antes de instalar.**
- **Falla segura:** cable cortado, flotante desenchufado o reed pegado en seco se leen SECOS: traba y aviso, nunca riego
  con el tanque vacío.
- **Alturas:** CORTE 3-5 cm arriba de la toma de la bomba de riego. BAJO: Δh [dm] = consumo diario [L] × días de margen /
  área del tanque [dm²]; la receta trae de ejemplo 20 L/día × 2 días / 20 dm² = 2 dm por encima de CORTE.
- **Filtro:** un cambio de BAJO o CORTE cuenta recién si se sostiene 5 lecturas seguidas (1 s cada una), por el oleaje al
  llenar o al arrancar la bomba. Las primeras 5 lecturas tras el arranque pasan tal cual. Hasta la primera lectura, CORTE
  se asume seco: no riega.
- **Incoherencia:** BAJO mojado con CORTE seco (flotante trabado o cable cortado) se trata como vacío y marca «Flotantes
  incoherentes».
- **Nunca** se conecta la bomba al flotante: el flotante sólo le avisa al nodo, que decide.
- **Encendido:** con «Flotantes instalados» destildado, lo de fábrica, no hay traba ni aviso (los binary_sensor dan OFF).
  Se tilda en la web del master, en Equipos › el equipo de riego › Avanzado, recién cuando los flotantes estén
  instalados. Queda guardado en el nodo y sobrevive al reinicio.
- **Avisos:** tres sensores llegan a Avisos con la función «Falla»: «Tanque de riego
  bajo», «Riego trabado por tanque vacío» y «Flotantes incoherentes».

## Protecciones (valores de fábrica)

Viven en el nodo, no en el master: siguen andando si el master o la WiFi se caen.

![La zona abre, la bomba espera 10 s, bombea como máximo 600 s y después descansa 1440 s](diagramas/ciclo-riego.svg)

| Ajuste | Fábrica | Rango | Qué hace |
|---|---|---|---|
| Bomba demora apertura | 10 s | 0-120 | espera desde que se energiza una zona, antes de arrancar la bomba |
| Bomba max | 600 s | 1-3600 | tope de una ráfaga de bomba: al llegar, se corta y no acumula marcha sin «Bomba descanso» |
| Bomba descanso | 1440 s | 0-7200 | descanso de la bomba después del tope (24 min) |
| Zona min abierta | 30 s | 30-3600 | mínimo abierto de una zona; por debajo, la válvula puede quedar abierta |
| Zona max abierta | 0 | 0-604800 | tope de una zona abierta; **0 bloquea** la apertura |
| Flotantes instalados | destildado | — | con la tilde, los flotantes traban el riego y avisan |

## Qué pasa ante fallas

- **Traba del tanque de solución:** con CORTE seco (ya filtrado) y «Flotantes instalados» tildado, la bomba de riego no
  arranca y, si anda, se corta.
- **Tope de la bomba:** al llegar a «Bomba max» se corta y descansa «Bomba descanso» antes de volver a arrancar.
- **Reinicio u OTA:** antes de empezar, el OTA apaga la bomba y los relés de zona 1 a 6, sin esperar el
  mínimo de las válvulas («Corte de emergencia»). Las zonas no recuperan su estado tras un reinicio
  (`restore_mode: DISABLED`). `zona_bloqueada` y `bomba_en_tope` sí persisten (`restore_value: true`).
- **Nodo sin 5 V o colgado al arrancar:** los relés sueltan; con las cargas en NA, todo apagado y las válvulas cerradas.
- **Escritura de relé sin confirmar (8DI-8RO):** un apagado o un cierre sin confirmar se reintenta cada segundo, y
  hasta que sale la salida figura prendida; un prendido o una apertura sin confirmar se apaga. Al arrancar, cada zona se cierra hasta que se confirma: el
  expansor puede conservar los relés del arranque anterior. El OTA hace tres intentos.

## Grabar

**Desde el navegador, sin compilar:** en [canopilot.com](https://canopilot.com), tarjeta del Riego, **Grabar**,
con Chrome o Edge en una compu y la placa sola por USB; al final te pide la WiFi (la 8DI-8RO, con la antena enroscada y sin el cable de red: [Placas Waveshare](PINOUT.md#placas-waveshare)). El nodo se anuncia `cp-riego-` y seis letras y números de su placa, y en Equipos aparece como **Riego 1** (el segundo, **Riego 2**); la receta propia se llama `cp-riego`, con nombre fijo, y lo conserva. En el devkit WROOM, ese binario espera un módulo de relés de disparo en bajo, el común: si el tuyo dispara en alto (PUESTA-EN-MARCHA 1.0b), grabalo con ESPHome y `reles_invertidos: "false"`. Tampoco trae `bomba_sin_valvulas: "true"`: con la bomba sola también hay que grabar con ESPHome. Lo que sigue es para
cambiar la receta o grabar sin navegador.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Riego/riego.yaml COMn
```

Cambiar `COMn` por el puerto de la placa; después, por OTA con la IP del nodo. Por USB, con la fuente de 5 V
desconectada del nodo. Antes del primer grabado, revisar la polaridad del módulo de relés (PUESTA-EN-MARCHA §1.0b): es del
mismo tipo que el de la Potencia (HARDWARE §2).

Muchas placas devkit no entran solas en modo descarga: **mantener BOOT apretado** mientras esptool conecta
(HARDWARE §1).

⚡ Bomba o válvulas pueden ser de 220 V: esas van con la fase por COM–NA, fusible antes (recomendado) y la tierra directa a la
carga, sin pasar por el módulo.

## Antes de conectarlo

- El banco de PUESTA-EN-MARCHA §2 (riego).
- «Zona max abierta» viene en 0 y no abre ninguna zona, tampoco desde la web del nodo: pasala a más de 0 para probar.
- Válvula: verificar en banco que sin tensión queda cerrada (HARDWARE §5).
- Flotantes: medir los dos reed con tester antes de instalar; después tildar «Flotantes instalados».
- Comprobar en banco que cada relé suelte con el nodo apagado y durante un reinicio.
- Sensor de flujo: PUESTA-EN-MARCHA §3 lo lista «si está instalado»; esta receta no lo tiene.
