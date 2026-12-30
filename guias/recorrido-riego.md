**Español** · [English](recorrido-riego.en.md)

# ¿Cómo riego una zona?

El nodo de riego con una bomba y una válvula por zona, manejado desde la pantalla Riego del master. Los números de
ejemplo son para aprender a usarlo, no una recomendación de cultivo.

## 1. Qué vas a lograr

Que el master riegue una zona cuando se lo pidas o con un programa, y que pare solo.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | Nodo de riego: una placa Waveshare ESP32-S3-Relay-6CH, que trae el ESP32 y 6 relés ([Armar el Riego §5](armar-el-riego.md#5-con-una-placa-waveshare)); o un devkit ESP32-WROOM-32 con un módulo de relés de 4 u 8 canales, del mismo tipo que el de la Potencia | [Placas](que-comprar.md#placas) |
| 1 | Con la placa Waveshare: fuente de 12 o 24 V y 1 A o más, por su bornera | [Fuentes](que-comprar.md#fuentes) |
| 1 | Bomba | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |
| 1 por zona | Válvula que cierre sola sin tensión: solenoide normal cerrada o motorizada con retorno | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |

El resto de los materiales del nodo está en su [PINOUT › Materiales](../Nodos/Riego/PINOUT.md#materiales).

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Con el devkit: fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Con el devkit: cable de cobre de dos polos de 1 mm² hasta la fuente central de 5 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Con el devkit: capacitor de 1000 µF en la entrada del nodo | [Fuentes](que-comprar.md#fuentes) |
| 1 por carga | Recomendado: un fusible antes del COM de su relé. Con una carga de continua, un diodo en paralelo con la carga, con la banda (el cátodo) del lado del + | [PINOUT › Materiales](../Nodos/Riego/PINOUT.md#materiales) |
| 1 | Si las válvulas o la bomba son de continua: una fuente de la tensión de su etiqueta, aparte de la de 5 V del nodo y con corriente de sobra para lo que prenda a la vez | La etiqueta de la válvula o la bomba |
| — | Conectores de palanca tipo Wago 221 para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |
| 1 | Caja IP65 con prensacables para el nodo, con lo de 220 V que pide el electricista | [Cajas](que-comprar.md#cajas), [Qué pedirle al electricista](que-pedirle-al-electricista.md) |

**Opcional:** dos flotantes reed en el tanque de solución, para que no riegue con el tanque vacío; con el devkit o la Relay-6CH, cada uno lleva una
resistencia de 10 kΩ, una de 1 kΩ y un capacitor de 100 nF; con la 8DI-8RO, ninguna pieza más.

**Quizás ya tenés:** la bomba, las mangueras y los goteros, y el tester.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html):

1. En Riego, elegí la zona, «segundos» y una cantidad, y tocá **Regar**. Mirá la secuencia: abre la zona, prende la
   bomba, riega y para sola.
2. En la tarjeta de la zona, **Editar programa**: un bloque dice cuántos riegos, desde cuántas horas después de prender
   la luz y cada cuántas horas. Arriba dice cuántos riegos por día quedan.
3. Volvé a regar y, en el medio, tocá **Parar riego**: corta la zona y la bomba antes de terminar.

## 4. Armarlo

- El nodo: [Armar el Riego](armar-el-riego.md). Lo de 220 V: [Qué pedirle al electricista](que-pedirle-al-electricista.md).
- Grabá el Riego desde su tarjeta en el sitio. Probalo en la mesa con cables
  Dupont; para la sala, soldá o usá un shield de borneras o conectores tipo Wago
  ([Instalar §6](instalar.md#6-llevalo-a-la-sala)).

## 5. Configurarlo en el master

1. En Más → Equipos, el nodo de riego aparece como **Riego 1** (el segundo, **Riego 2**), marcado **Nuevo**. Dalo de alta con
   [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#alta-potencia-riego): la bomba con **Función** «Bomba» y cada zona cableada con la suya, de «Zona 1» en adelante.
2. Si pusiste los flotantes: en **Editar equipo** › **Avanzado** del nodo tildá «Flotantes instalados», y en **Editar equipo** las tres
   señales que salen de los dos flotantes («Tanque de riego bajo», «Riego trabado por tanque vacío» y «Flotantes
   incoherentes») van con **Función** «Falla»; tocá **Guardar equipo**.
3. En Más → Riego, pestaña **Instalación**, poné en «Zona max abierta» del nodo un valor un poco más largo que el riego más largo que programes, cebado
   incluido (por ejemplo, 120 s si regás 1 min). En **Editar equipo** › **Avanzado** esa línea sólo se lee, con **Cambiar máximo** para ir al campo. En 0, que es el valor de fábrica, ninguna zona abre: la pantalla
   Riego lo avisa con «subir el máximo, está en 0 s» y el enlace **Cambiar máximo**
   ([Riego › Protecciones](../Nodos/Riego/README.md#protecciones-valores-de-fábrica)).
4. En Más → Riego, pestaña **Instalación**, en **Calibración y cebado**, cada zona:
   - **Cebado (s)**, de fábrica 0: el tiempo desde que se abre la zona y prende la bomba hasta que sale agua por los
     goteros. Se suma a cada riego. Cargalo primero.
   - **Caudal (ml/min por gotero)**: poné un vaso medidor bajo un gotero, tocá **Regar 1 min** y anotá los ml.
     Repetí 2 o 3 veces y cargá el promedio.
5. Si otra zona riega igual, no lo cargues de nuevo: en su programa elegí la zona de origen y tocá **Copiar programa de…**.
   Copia los horarios como borrador, que se manda al guardar; el cebado y el caudal son de cada zona y no se copian.

## 6. Comprobar que anda

Con agua en el tanque, en Riego elegí la zona y un minuto, y tocá **Regar**. Riega la zona correcta, se ve la secuencia
en la pantalla y para sola.

## 7. Si no anda

- **No abre ninguna zona.** «Zona max abierta» sigue en 0 ([Riego › Protecciones](../Nodos/Riego/README.md#protecciones-valores-de-fábrica)).
- **Con los flotantes instalados no deja regar.** El tanque de solución está vacío o un flotante está al revés: probalo
  con el tester ([Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta)).

## Seguí en

- [¿Cómo sumo CO₂ a mi sala?](recorrido-co2.md).
- [Dónde va cada sensor › Riego](donde-va-cada-sensor.md#riego): las alturas de los flotantes.
- [Todos los recorridos](README.md#qué-querés-lograr).
