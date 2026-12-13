**Español** · [English](01-leer-un-esquema.en.md)

# 01 · Leer un esquema

Antes, [00 · Seguridad](00-seguridad.md). Esta lección es de papel: no hace falta nada enchufado.

## Para qué te sirve en Canopilot

- **Cada nodo trae su esquema,** el dibujo de qué va conectado con qué:
  [Clima](../Nodos/Clima/diagramas/esquema.png),
  [Riego](../Nodos/Riego/diagramas/esquema.png) y la Potencia, en dos partes
  ([relés](../Nodos/Potencia/diagramas/esquema-reles.png) y
  [dim y puerta](../Nodos/Potencia/diagramas/esquema-dim-puerta.png)).
- **El PINOUT dice lo mismo en una lista:** cada pin del ESP32 y a qué va. Por ejemplo, el
  [PINOUT de Clima](../Nodos/Clima/PINOUT.md).
- **Las lecciones que siguen** dibujan con estos mismos símbolos.

## Teoría mínima

Un esquema es un **mapa de conexiones**: dice qué se une con qué. No dice dónde va cada cosa en la caja, ni cuánto
mide el cable, ni cómo se ve el módulo.

Con cinco reglas se leen todos nuestros esquemas:

1. **Una línea es un cable.** Larga o corta, recta o doblada: da igual.
2. **Un punto es una unión.** Dos líneas que se cruzan **sin punto no se tocan.**
3. **Un rótulo repetido es el mismo cable.** Todos los `3V3` (3,3 V) están unidos entre sí, y todos los `GND` también,
   aunque no se dibuje la línea. Así el dibujo no se llena de cables.
4. **Un rectángulo es una placa o un módulo,** con el nombre de cada pin adentro: el devkit (la placa del ESP32 con su USB y sus pines), cada sensor.
5. **El color no es eléctrico.** Sólo ayuda a seguir un cable con la vista.

![Los símbolos: unión con punto, cruce sin punto, GND, rótulo, resistencia, capacitor con + y placa o módulo con sus pines](img/01-simbolos.svg)

**Los símbolos que aparecen ya:**

- **GND:** tres rayitas que se achican. Es el negativo común; qué es y por qué importa, en la
  [02](02-tension-corriente-gnd.md).
- **Resistencia:** el zigzag, con su valor al lado (10 kΩ: diez mil ohmios; qué es un ohmio, en la [02](02-tension-corriente-gnd.md)).
- **Capacitor:** dos rayitas paralelas. Si tiene un **+**, tiene polaridad: el + del dibujo va a la pata + del
  capacitor. El capacitor marca la otra, la −, con una franja.

Los demás (relé, transistor, interruptor) los explica la lección que los usa.

**El nombre de un pin.** El esquema y el PINOUT dicen `GPIO21`, el nombre del pin en el chip. En la placa ese pin
puede estar impreso como `21`, `D21`, `G21` o `IO21`, y algunos llevan otro nombre: en el devkit de 30 pines, el
GPIO17 dice `TX2` ([PINOUT de Clima](../Nodos/Clima/PINOUT.md)). **El orden de los pines cambia de una placa a otra:
buscá el nombre impreso (la serigrafía), no cuentes patas.**

## Práctica: seguí los cables del Clima

**Necesitás:** el [esquema del Clima](../Nodos/Clima/diagramas/esquema.png) abierto, y papel. Si ya tenés el devkit,
también.

**Hacés:** contestá cada pregunta mirando sólo el esquema, y anotá la respuesta.

1. ¿A qué pin del ESP32 va el **SDA** del SHT31?
2. Siguiendo para abajo el **SCL** del SHT31, se cruza con la línea del SDA. ¿Se tocan?
3. ¿Con qué se alimenta el **VCC** de los sensores de arriba?
4. ¿Y el **VCC** de los DHT, a la derecha?
5. ¿Qué hay en el **GPIO35**?
6. Si tenés el devkit: buscá el pin del punto 1 por lo que dice impreso.

**Tenés que ver:**

- **1:** `GPIO21`. El SDA de los tres sensores llega a la misma línea azul: los dos primeros se unen con un punto; el del
  BH1750 llega en una esquina, donde la línea doblada termina, y no lleva punto.
- **2:** No: se cruzan sin punto.
- **3:** `3V3`, el rótulo naranja al lado de cada VCC.
- **4:** `+5 V`, el rótulo rojo.
- **5:** Dos resistencias de 10 kΩ: una a +5 V y otra a GND. Es el divisor que mide el riel de 5 V (la línea que lleva los 5 V a la placa); lo vas a medir en la
  [02](02-tension-corriente-gnd.md).
- **6:** Un pin que dice `21`, `D21`, `G21` o `IO21`. Comparalo con el dibujo del
  [PINOUT de Clima](../Nodos/Clima/PINOUT.md): si tu placa no se parece al dibujo, manda lo impreso.

Si las cinco primeras coinciden, ya leés cualquier esquema de Canopilot.

## Errores típicos

- **Unir dos cables que se cruzan sin punto.** No se tocan.
- **Buscar el cable de GND dibujado hasta la placa.** Los rótulos iguales ya están unidos.
- **Contar patas en vez de leer el nombre.** El orden cambia entre placas de 30 y 38 pines, y entre clones.
- **Leer `TX2` o `RX2` y no encontrar el GPIO17 o el 16.** Son los mismos pines con otro nombre.
- **Dar vuelta un capacitor con +.** Al revés se calienta y puede reventar.
- **Tomar el esquema por el dibujo de la caja.** Dice qué va con qué, no dónde ni con cuánto cable: eso está en la
  guía de armado de cada nodo.

## Seguí en

- [02 · Tensión, corriente y GND común](02-tension-corriente-gnd.md).
- [Nodos](../Nodos/README.md): el README y el PINOUT de cada uno.
- [Todas las lecciones](README.md).
