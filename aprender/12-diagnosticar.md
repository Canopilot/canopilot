**Español** · [English](12-diagnosticar.en.md)

# 12 · Diagnosticar

Esta lección junta las anteriores: casi toda falla se separa con un tester ([04](04-multimetro.md)) y un log
([10](10-grabar-y-logs.md)).

## Para qué te sirve en Canopilot

- **Cada nodo dice cómo falla.** El README de cada uno tiene «Qué pasa ante fallas»: qué ves y qué hace el nodo
  ([Clima](../Nodos/Clima/README.md#qué-pasa-ante-fallas),
  [Potencia](../Nodos/Potencia/README.md#qué-pasa-ante-fallas), [Riego](../Nodos/Riego/README.md#qué-pasa-ante-fallas)).
- **El master avisa** cuando un equipo queda sin señal, o un sensor pasa 10 minutos sin un valor válido
  ([SISTEMA §5.10](../docs/SISTEMA.md)).
- **La web de cada nodo** (`web.html`) tiene una vista de Problemas.
- **`tools/bringup.ps1 -Nodo <IP>`** revisa un nodo contra el master después de grabarlo
  ([PUESTA-EN-MARCHA §2](../docs/PUESTA-EN-MARCHA.md#2-grabar-los-otros-nodos)).

## Teoría mínima

Diagnosticar es encontrar la causa sin romper otra cosa en el camino. El método:

1. **Describí el síntoma con datos.** Qué esperabas ver, qué ves, desde cuándo y qué cambió antes.
2. **Pensá varias causas,** no una. Si se te ocurre una sola, todavía no miraste bien.
3. **Hacé primero la prueba más chica que las separe.** Medir una tensión antes que desarmar; leer el log antes que
   regrabar.
4. **Escribí qué esperás ver antes de mirar.** Si no sabés qué esperar, la medición no te dice nada.
5. **Cambiá una sola cosa por vez.** Si no era eso, volvé atrás antes de probar otra.
6. **Anotá lo que mediste,** aunque haya salido bien.

**Un orden que suele ahorrar tiempo:** primero la alimentación ([02](02-tension-corriente-gnd.md)), después los
cables y las soldaduras ([05](05-soldar.md)), después la configuración y, por último, el firmware.

**Un ejemplo del repo.** Un Clima marca 1-2 °C más que los otros. Causas posibles:

- el cooler se paró (no hay aviso, y el sensor empieza a medir el calor del ESP32);
- el sensor quedó pegado a la placa;
- el tubo toma sol de las lámparas;
- el sensor está descalibrado.

La prueba más chica es mirar si el cooler gira. Después, compararlo contra los otros Clima
([Clima › Qué pasa ante fallas](../Nodos/Clima/README.md#qué-pasa-ante-fallas),
[PINOUT › Tubo aspirado](../Nodos/Clima/PINOUT.md#tubo-aspirado)). Para la humedad está la prueba de la sal
([Clima](../Nodos/Clima/README.md#calibrar-humedad-prueba-de-la-sal)).

## Práctica: una falla a propósito, con reloj

**Necesitás:** un Clima andando y dado de alta en el master (Equipos → **Registrar las N marcadas**, [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos)), la web del master abierta y un reloj.

**Hacés:**

1. **Antes de tocar nada,** escribí qué esperás ver y en cuánto tiempo, en el nodo y en el master.
2. Desconectá el cable I²C del sensor y largá el reloj.
3. Mirá la web del nodo, Estado en el master y los avisos.
4. A los 12 minutos, reconectalo.

**Tenés que ver** (comparalo con lo que escribiste):

- **A los ~15 s:** el nodo publica `NA` en ese sensor; el resto sigue
  ([Clima](../Nodos/Clima/README.md#qué-pasa-ante-fallas)).
- **A los 180 s:** en el master, la lectura vence: «—» y «Sin lectura»
  ([PUESTA-EN-MARCHA §4](../docs/PUESTA-EN-MARCHA.md#4-primeras-comprobaciones)).
- **A los 10 min:** llega el aviso «Clima 1 · Temperatura sin lectura hace 10 min» ([SISTEMA §5.10](../docs/SISTEMA.md)).
- **Al reconectar,** vuelve la lectura en el mismo lugar de la web y el aviso se cierra solo
  ([Clima](../Nodos/Clima/README.md#qué-pasa-ante-fallas), [SISTEMA §5.10](../docs/SISTEMA.md)).

![A los 15 s el nodo publica NA, a los 180 s el master muestra «—», a los 10 min llega el aviso y al reconectar todo vuelve y el aviso se cierra](img/12-falla-sensor.svg)

Si algo no coincidió con lo que escribiste, ahí hay algo para aprender: o del sistema, o de tu predicción.

## Errores típicos

- **Cambiar tres cosas a la vez.** Si se arregla, no sabés cuál fue.
- **Regrabar «por las dudas».** Borra la evidencia y casi nunca es el firmware.
- **No mirar la alimentación.** Un riel bajo da fallas raras e intermitentes ([02](02-tension-corriente-gnd.md)).
- **Buscar un sensor nuevo con el nodo andando.** El I²C se detecta sólo al arrancar.
- **Reiniciar antes de leer el log.** Lo que pasó se pierde.
- **Confiar en una sola medición.** Repetila; si la falla es intermitente, medí cuando aparece.
- **Resolver una falla de seguridad «para seguir».** Si es la válvula de CO₂ o los 220 V: cerrá la garrafa o bajá la
  térmica, y después diagnosticá ([00](00-seguridad.md)).

## Seguí en

- [Avisos: qué significa cada uno y qué hacer](../guias/avisos.md).
- [Checklist de puesta en marcha (para imprimir)](../guias/checklist-puesta-en-marcha.md).
- [Todas las lecciones](README.md).
