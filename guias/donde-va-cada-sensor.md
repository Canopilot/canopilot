**Español** · [English](donde-va-cada-sensor.en.md)

# Dónde va cada sensor

Un sensor bien elegido pero mal ubicado mide mal. Lo que no está en el repo va marcado.

![Corte lateral de la sala: el Clima con su sensor de CO₂ a la altura de las plantas y lejos de la salida del gas y del extractor, el BH1750 arriba a la vista de las lámparas, la alarma de CO₂ a 30-45 cm del piso y el switch de la puerta fijo en el marco](img/sensores-en-la-sala.svg)

## Clima

- **A la altura de las plantas** ([Nodo Clima](../Nodos/Clima/README.md)).
- **Lejos de lo que calienta.** Una fuente de calor cerca del sensor sube la temperatura que lee y baja la humedad.
  Sensirion pide desacoplarlo de toda fuente de calor y protegerlo del aire caliente y de la radiación
  ([Sensirion, SHTxx and STSxx Design Guide, rev. 1.1 de 2019](https://asset.conrad.com/media10/add/160267/c1/-/en/003533330IN01/informacije-3533330-sensirion-senzor-temperature-1-st-sht40-ad1b-r2.pdf)).
  Por eso, en el tubo, el aire pasa primero por el sensor y después por el ESP32.
- **En el tubo aspirado** de la instalación de referencia, el SHT va abajo, primero en el camino del aire, y el
  BH1750 arriba, afuera del tubo ([PINOUT de Clima › Tubo aspirado](../Nodos/Clima/PINOUT.md#tubo-aspirado)).
- **El tubo, blanco** o forrado con cinta de aluminio, para que no lo caliente la luz de las lámparas.
- **Dos sensores para comparar, juntos** en el mismo tubo ([HARDWARE §2](../docs/HARDWARE.md#2-nodos)).
- **Cuántos Clima:** con uno alcanza para controlar. La instalación de referencia lleva tres: el punto de la
  sala promedia los que están sobre las plantas, y uno queda suelto para medir rincones
  ([HARDWARE §2](../docs/HARDWARE.md#2-nodos)).

![El tubo aspirado: SHT abajo, SCD, ESP32, cooler adentro, en la boca de arriba y BH1750 afuera](img/clima-tubo.svg)

## Luz: BH1750

- **Expuesto a la luz,** del lado de las lámparas. Mide lux, no PPFD
  ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#i²c--todos-los-sensores-a-3v3)).
- Si lo usás para la regla de fuga de luz, anotá lo que marca con las luces apagadas y con el dim al 10 %. El umbral
  de la regla «Fuga de luz» (**Control → Reglas**; de fábrica, 1000 lx) tiene que quedar por encima del segundo valor
  y bien por debajo de lo que marca con las lámparas al 100 %
  (PUESTA-EN-MARCHA [§1.7b](../docs/PUESTA-EN-MARCHA.md#paso-1-7b) y [§3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos)).

## CO₂: el sensor que dosifica

- **Dónde y a qué altura:** a la altura de las plantas, que es donde lo consumen, lejos de la salida del gas y del
  extractor. Es un criterio de esta guía: el repo no fija una altura.
- **Ojo cerca de la salida del gas:** un pulso da picos reales, y el guardián del master sólo cuenta los saltos con la
  válvula quieta por eso ([SISTEMA §5.4](../docs/SISTEMA.md)).
- **Calibración:** a aire libre, con el botón **Calibrar CO2**
  ([Armar el Clima, etapa 8](armar-el-clima.md#etapa-8--co₂-y-buzzer-si-van)).
- **El buzzer de evacuación** se prueba con los ventiladores andando: soplá sobre el sensor hasta que la lectura llegue
  a 5000 ppm ([Armar el Clima, etapa 8](armar-el-clima.md#etapa-8--co₂-y-buzzer-si-van)) y tiene que oírse
  ([HARDWARE §4](../docs/HARDWARE.md#4-buzzer-y-alarma-independiente)).

## CO₂: el sensor de la alarma independiente

Si tenés la alarma (es recomendada, no obligatoria):

- **Abajo,** porque el CO₂ es más pesado que el aire: los fabricantes lo piden a unos 30 a 45 cm del piso
  ([La alarma de CO₂ independiente](alarma-co2.md)).
- **Es otro sensor,** no el que dosifica.

## Puerta

- **El switch fijo en el marco;** la hoja aprieta el émbolo al cerrar. Que lo hunda **antes** de su tope: si lo
  aplasta, se rompe ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).

## Riego

- **Flotantes del tanque de solución** ([Riego › Flotantes](../Nodos/Riego/README.md#flotantes-del-tanque-de-solución)):
  - CORTE, 3-5 cm arriba de la toma de la bomba de riego;
  - BAJO, a Δh = consumo diario × días de margen ÷ área del tanque por encima de CORTE. El ejemplo de la receta:
    20 L/día × 2 días ÷ 20 dm² = 2 dm.

## Cámara

- **La altura sale del ángulo de la lente.** Con la lente común de 66°, a una distancia *h* el cuadro cubre
  ≈ 1,04 × *h* de ancho por 0,78 × *h* de alto. La web del nodo lo calcula para otro ángulo
  ([Cámara › Qué hace](../Nodos/Camara/README.md#qué-hace)).

![De costado, la cámara con lente de 66° a una distancia h de las plantas y su cono, que cubre ≈ 1,04 · h de ancho; visto de arriba, el cuadro de ≈ 1,04 · h por ≈ 0,78 · h](img/camara-altura.svg)

## Seguí en

- [Montaje en una sala húmeda](montaje-sala-humeda.md).
- [PINOUT de Clima](../Nodos/Clima/PINOUT.md).
- [11 · Sensores: qué miden de verdad](../aprender/11-sensores.md).
- [Todas las guías](README.md).
