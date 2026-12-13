**Español** · [English](alarma-co2.en.md)

# La alarma de CO₂ independiente

Con inyección de CO₂ y gente entrando a la sala, **es recomendada, no obligatoria**: es lo único que corta la válvula
si falla el software o se pega el relé, y suena con su propio sensor si la válvula se traba abierta
([PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas)).

**Antes de empezar:** [00 · Seguridad](../aprender/00-seguridad.md) y [04 · Multímetro](../aprender/04-multimetro.md).

## Por qué no alcanza con Canopilot

- **La válvula puede quedar trabada abierta.** Es normal cerrada, pero el software no la puede cerrar: sólo avisa que
  cierres la llave de la garrafa ([SISTEMA §5.4](../docs/SISTEMA.md)).
- **El relé de la válvula se puede soldar** y dejar la válvula con tensión ([07 · Relés](../aprender/07-reles.md)).
- **Un sensor que lee de menos, pero se mueve,** no se distingue de uno sano ([README](../README.md#seguridad)).
- **El sensor del Clima no cuenta.** Es el mismo que dosifica, y su buzzer suena con ese mismo sensor
  ([PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas)).

## Qué tiene que cumplir

| # | Requisito | De dónde sale |
|---|---|---|
| 1 | **Sensor propio**, que no sea el del Clima. | [PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas) |
| 2 | **Suena sola**, aunque el master, la Potencia y el Clima estén caídos. Va con su propia alimentación, no con los 5 V de Canopilot. | [PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas) |
| 3 | **Un contacto que cierre sólo con la alarma alimentada y sin disparo.** Sin tensión o disparada, abre. Se le dice relé **fail-safe** o normalmente energizado. | [HARDWARE §4](../docs/HARDWARE.md#4-buzzer-y-alarma-independiente) |
| 4 | **Ese contacto banca la tensión y la corriente de tu válvula.** Mirá la hoja de la alarma y la de la válvula. | La de tu válvula: conviene una de 220 V si el contacto la banca; con un contacto de 30 V DC, una de 12 V DC, con su fuente, diodo y fusible, dentro de la corriente del contacto ([HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)) |
| 5 | **El sensor va abajo**, porque el CO₂ es más pesado que el aire (densidad relativa 1,53). Los fabricantes lo piden a unos 30 a 45 cm del piso. | [NIOSH](https://www.cdc.gov/niosh/npg/npgd0103.html), [Analox, manual Ax60+ §1](https://www.keison.co.uk/products/analox/AX60+Manual.pdf), [CO2Meter, manual RAD-0102-6](https://cdn.shopify.com/s/files/1/0019/5952/files/MAN-RAD-0102-6-Remote-CO2-Storage-Safety-3-Alarm-CO2Meter-Rev03.08.pdf) |
| 6 | **Se ve y se oye desde afuera de la sala**, antes de entrar. | Práctica de fabricante: CO2Meter pone el display afuera del espacio vigilado, a la altura de los ojos ([manual RAD-0102-6](https://cdn.shopify.com/s/files/1/0019/5952/files/MAN-RAD-0102-6-Remote-CO2-Storage-Safety-3-Alarm-CO2Meter-Rev03.08.pdf)). Es una recomendación de esta guía. |

Ojo con el 3: la mayoría de las alarmas traen un relé que **se activa al disparar** y queda suelto en reposo. Con
una de esas, si se queda sin tensión, el contacto queda como en reposo y la válvula sigue recibiendo tensión. Eso
**no cumple** el requisito.

**Umbral.** El buzzer del Clima suena a 5000 ppm
([Clima](armar-el-clima.md)); la alarma independiente, en ese valor o
más abajo. De referencia, NIOSH pone el límite en 5000 ppm promedio en 8 h y 30.000 ppm como
tope por 15 min ([NIOSH](https://www.cdc.gov/niosh/npg/npgd0103.html)). Las alarmas de abajo traen de fábrica
niveles en 5000 ppm y en 3 %.

## Modelos

Ninguno se probó con Canopilot, y no todos se consiguen en Argentina: son ejemplos de lo que cumple.

**Hoy ningún modelo está confirmado.** El Ax60+ vale sólo si Analox confirma por escrito que su relé es fail-safe
(normalmente energizado); el RAD-0102-6 no vale; el Aerosphere es otro sistema.

| Modelo | Contacto | ¿Cumple el 3? | A tener en cuenta |
|---|---|---|---|
| **Analox Ax60+** ([producto](https://analoxgroup.com/product/ax60/)) | 2 relés SPDT en la central. El manual de usuario dice **30 V DC, 1 A**; la hoja de datos, **250 V AC / 30 V DC, 3 A** ([manual P0159-800](https://www.keison.co.uk/products/analox/AX60+Manual.pdf), [hoja](https://www.rockallsafety.co.uk/wp-content/uploads/2018/08/Ax60Datasheet.pdf)). No coinciden: tomá el más bajo, 30 V DC y 1 A. | **Sólo si el relé está en fail-safe.** Confirmalo con el [manual de servicio](https://www.safelincs.co.uk/templates_safelincs/files/datasheets/5421_Ax60+%20Service%20Manual.pdf) o con Analox antes de comprar, y probalo como dice abajo. | El manual pide que lo conectado a los relés tenga aislación doble o reforzada respecto de la red. Con 30 V DC y 1 A, una válvula de 220 V no va directo: hace falta una válvula de baja tensión. Hasta 80 m³ por sensor, a 30,5-45,7 cm del piso ([manual](https://www.keison.co.uk/products/analox/AX60+Manual.pdf)). |
| **CO2Meter RAD-0102-6-HS2** ([producto](https://www.co2meter.com/products/co2-storage-safety-alarm)) | 3 relés SPDT de contacto seco, < 2 A a 30 V DC o 250 V AC ([producto](https://www.co2meter.com/products/co2-storage-safety-alarm)) | **No.** Los relés se activan cuando el CO₂ pasa el nivel ([manual](https://cdn.shopify.com/s/files/1/0019/5952/files/MAN-RAD-0102-6-Remote-CO2-Storage-Safety-3-Alarm-CO2Meter-Rev03.08.pdf)). Desenchufada, el contacto queda como en reposo. | No corta la válvula: no sirve acá. Niveles de fábrica: 5000 ppm promedio, 5000 ppm y 3 %. Se enclava al pasar el nivel alto y hay que resetearla. El sensor va a 12" (30 cm) del piso ([manual](https://cdn.shopify.com/s/files/1/0019/5952/files/MAN-RAD-0102-6-Remote-CO2-Storage-Safety-3-Alarm-CO2Meter-Rev03.08.pdf)). |
| **Aerosphere** (monitor con su válvula de corte) ([válvula](https://aerospheremonitoring.com/products/aerosphere-supply-line-shut-off-solenoid)) | No da un contacto: maneja su propia válvula normal cerrada, que va a la salida del regulador. | **Cumple de otra forma.** La válvula está abierta sólo con el monitor alimentado y sin alarma ([instrucciones](https://cdn.shopify.com/s/files/1/0918/6462/9543/files/Aerosphere_CO2_Supply_Line_Shut_Off_Solenoid_Install_Instructions.pdf)). | Es una **segunda válvula** en la línea de gas, no un contacto en serie con CH7. Además cubre la válvula de Canopilot trabada abierta. Va con un monitor de la misma marca: confirmá cuál con el vendedor. |

**El contacto tiene que aguantar la tensión de la válvula:** con uno de 30 V DC, la válvula es de baja tensión.

## Cómo se cablea

Sin alarma, CH7 va directo a la válvula. Con alarma, su contacto va **entre CH7 y la válvula**
([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md), [HARDWARE §4](../docs/HARDWARE.md#4-buzzer-y-alarma-independiente)).
CH7 es la salida de fábrica de la válvula; en la Relay-6CH, **CH6** (no tiene CH7). Si la pusiste en otra salida, donde
esta guía dice CH7, leé esa:

```
alimentación de la válvula ──► CH7 COM ──► CH7 NA ──► contacto de la alarma ──► válvula ──► vuelta
```

Así la válvula recibe tensión sólo si se cumplen las dos cosas: Canopilot manda ON **y** la alarma está alimentada y
sin disparo.

![La válvula en serie con CH7 y con el contacto de la alarma](img/alarma-serie.svg)

**Qué par de bornes usar.** En un relé fail-safe, el contacto que está cerrado con la alarma tranquila es el que el
relé cierra **al energizarse**. Medilo; no lo deduzcas del dibujo:

1. Con la alarma desenchufada y el tester en continuidad, buscá el par que **no** pita.
2. Enchufala y esperá a que termine de arrancar: ese mismo par ahora **pita**.
3. Disparala con su botón de prueba: deja de pitar.

Si no encontrás un par que haga las tres cosas, el relé no está en fail-safe: no sirve así.

⚡ Si la válvula es de 220 V, todo este cableado va con las térmicas bajas, en caja cerrada
([00 · Seguridad](../aprender/00-seguridad.md)).

## Cómo se prueba

Antes de la garrafa, con la válvula cableada y **sin gas**. En cada prueba, mandá ON a la válvula y fijate si abre:

- **ON, aun sin el master:** en la web de la Potencia, `http://<IP>/`, prendé **Valvula CO2**: el nodo la corta solo a
  los 30 s. Con la válvula ya asignada, también sirve el ON de Estado.
- **Si abre:** se oye el clic del solenoide. Si la válvula es de 220 V y hay que medir en sus bornes, esa medida la hace
  el electricista.

1. **Alarma alimentada y sin disparo:** la válvula abre. Si no abre, las otras dos no valen.
2. **Alarma disparada,** con su botón de prueba: no abre.
3. **Alarma desenchufada:** no abre.
4. Al final, repetí la 1: vuelve a abrir.

Si alguna no da lo que dice, la garrafa queda desconectada. Las pruebas se repiten cada vez que tocás ese cableado.
Mantenimiento, calibración y cada cuánto probarla: lo que pida el fabricante de tu alarma.

## Seguí en

- [PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): lo que se cumple antes de conectar la garrafa.
- [HARDWARE §4 y §6](../docs/HARDWARE.md).
- [00 · Seguridad](../aprender/00-seguridad.md) y [07 · Relés](../aprender/07-reles.md).
- [Dónde va cada sensor](donde-va-cada-sensor.md) y [Qué comprar y qué evitar](que-comprar.md).
- [Todas las guías](README.md).
