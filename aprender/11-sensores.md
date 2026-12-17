**Español** · [English](11-sensores.en.md)

# 11 · Sensores: qué miden de verdad

Antes, [08 · Buses: I²C, DHT y UART](08-buses.md) y [10 · Grabar y leer logs](10-grabar-y-logs.md): vas a mirar lecturas de un nodo
andando.

## Para qué te sirve en Canopilot

- **El Clima** mide temperatura y humedad con los SHT, AHT, BME280 o DHT que tenga, y luz con el BH1750
  ([Clima › Qué mide](../Nodos/Clima/README.md)).
- **El sensor de CO₂ del Clima** mide CO₂ en ppm, y con eso suena el buzzer de evacuación
  ([Nodo Clima](../Nodos/Clima/README.md)).
- **El master decide con esas lecturas:** si un sensor mide mal, la sala se maneja mal aunque todo lo demás ande.

## Teoría mínima

**Un sensor mide el aire que lo toca, a la temperatura que él tiene.** Si algo lo calienta (el ESP32, la lámpara, el
sol), mide de más. Por eso el Clima va adentro de un tubo blanco o forrado de aluminio, con un cooler que trae aire de la sala
([dónde va cada sensor](../guias/donde-va-cada-sensor.md)).

**La humedad relativa depende de la temperatura.** El mismo aire, un grado más caliente, marca menos humedad: cerca de
25 °C y 60 % HR, unos 3 a 4 puntos menos. Un sensor calentado se equivoca dos veces, y el VPD (sacado de temperatura y humedad; ver [SISTEMA](../docs/SISTEMA.md)) sale corrido. Con luz, el master decide con el VPD de hoja si cargás el «Offset de hoja» de la sala (Control › Ambiente › «Medición»), que viene en 0; la hoja se mide con un termómetro infrarrojo, que es opcional.

![Cerca de 25 °C y 60 % de HR, el mismo aire 1 °C más caliente marca 3 a 4 puntos menos de HR](img/11-hr-y-temperatura.svg)

**Los decimales no son precisión.** Que la pantalla diga 24,37 °C no quiere decir que sea exacto. Entre dos SHT en el
mismo aire, una diferencia de ±0,3 °C es normal ([Clima › Calibrar humedad](../Nodos/Clima/README.md#calibrar-humedad-prueba-de-la-sal)).
Por eso la instalación de referencia lleva dos: si se separan mucho, uno está mal.

**La luz se mide en lux, que no es lo que usa la planta.** El lux pesa la luz como la ve el ojo humano; la planta usa
otra cosa (PPFD), y la relación entre las dos cambia con cada lámpara. El BH1750 sirve para saber si la luz está
prendida o si bajó con la misma lámpara, no para medir la dosis ([qué no hace](../guias/que-no-hace.md)).

**El CO₂ no se calibra solo en una sala de cultivo.** Muchos sensores traen una autocalibración que supone que cada
tanto ven aire de afuera y lo toman como 400 ppm; el de verdad anda hoy por los 430
([NOAA](https://gml.noaa.gov/ccgg/trends/)), menos que el error del sensor. En una sala con CO₂ agregado eso no pasa y la corrección los corre. Por eso
el nodo la apaga en todos los modelos ([Nodo Clima](../Nodos/Clima/README.md)).

## Práctica: hacé reaccionar a cada sensor

**Necesitás:** un Clima grabado y andando, con sus lecturas a la vista en los logs o en la web del master
([10](10-grabar-y-logs.md)). Si el Clima tiene sensor de CO₂, también.

**Hacés:**

1. Anotá la temperatura y la humedad de cada sensor del Clima.
2. Apoyá un dedo sobre un SHT durante 30 segundos y sacalo. Mirá su temperatura.
3. Soplá despacio cerca del mismo sensor. Mirá su humedad.
4. Si tenés dos SHT en el tubo, esperá 10 minutos quieto y compará los dos.
5. Soplá cerca del sensor de CO₂ y mirá los ppm.

**Tenés que ver:**

- **Paso 2:** la temperatura sube mientras está el dedo y vuelve sola en unos minutos.
- **Paso 3:** la humedad salta y vuelve. Los dos pasos muestran que mide lo que lo toca.
- **Paso 4:** los dos dentro de 0,3 °C. Si se separan más, hacé la
  [prueba de la sal](../Nodos/Clima/README.md#calibrar-humedad-prueba-de-la-sal) para saber cuál tiene razón.
- **Paso 5:** los ppm suben mucho y bajan en unos minutos. Si pasan de 5000 suena el buzzer de evacuación: en el banco
  es esperable, y prueba que el buzzer anda.

## Errores típicos

- **El sensor pegado al ESP32 o a su regulador.** Mide el calor de la placa.
- **El sensor bajo la lámpara, sin tubo.** La luz lo calienta.
- **El cooler parado.** No hay aviso: se ve como «la sala subió 1 o 2 °C»
  ([Clima › Fallas](../Nodos/Clima/README.md)).
- **Comparar sensores en aires distintos.** Uno bajo la copa de las plantas y otro en el tubo pueden diferir y estar bien los dos.
- **Creer en los decimales.** Un sensor solo no dice cuánto se equivoca; dos en el mismo aire, sí.
- **Calibrar el CO₂ adentro de la sala.** La única referencia es el aire de afuera.
- **Leer lux como si fuera la luz que recibe la planta.** Sirve para comparar, no para dosificar.

## Seguí en

- [Qué comprar › Sensores de clima](../guias/que-comprar.md#sensores-de-clima).
- [12 · Diagnosticar](12-diagnosticar.md).
- [Todas las lecciones](README.md).
