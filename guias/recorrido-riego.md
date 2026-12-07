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
| 1 | Nodo de riego: un devkit ESP32-WROOM-32 y un módulo de relés de 4 u 8 canales, del mismo tipo que el de la Potencia | [Relés](que-comprar.md#relés) |
| 1 | Bomba | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |
| 1 por zona | Válvula que cierre sola sin tensión: solenoide normal cerrada o motorizada con retorno | [Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta) |

El resto de los materiales del nodo está en su [PINOUT › Materiales](../Nodos/Riego/PINOUT.md#materiales).

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Cable de cobre de dos polos de 1 mm² hasta la fuente central de 5 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Capacitor de 1000 µF en la entrada del nodo | [Fuentes](que-comprar.md#fuentes) |
| — | Conectores de palanca tipo Wago 221 para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |
| 1 | Caja IP65 con prensacables para el nodo, con lo de 220 V que pide el electricista | [Cajas](que-comprar.md#cajas), [Qué pedirle al electricista](que-pedirle-al-electricista.md) |

**Opcional:** flotantes reed en el tanque de solución, para que no riegue con el tanque vacío.

**Quizás ya tenés:** la bomba, las mangueras y los goteros, y el tester.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html):

1. En Riego, elegí la zona, «segundos» y una cantidad, y tocá **Regar**. Mirá la secuencia: abre la zona, prende la
   bomba, riega y para sola.
2. En la tarjeta de la zona, **Editar programa**: un bloque dice cuántos riegos, desde cuántas horas después de prender
   la luz y cada cuántas horas. Arriba dice cuántos riegos por día quedan.
3. Volvé a regar y, en el medio, tocá **Parar riego**: corta la zona y la bomba antes de terminar.

## 4. Armarlo

- El nodo: [Armar el nodo de riego](armar-el-riego.md). Lo de 220 V: [Qué pedirle al electricista](que-pedirle-al-electricista.md).

## 5. Configurarlo en el master

1. En Más → Configurar → Equipos, en el nodo de riego: la bomba con **Rol** «Bomba» y cada zona cableada con su rol, de
   «Zona 1» en adelante. Los flotantes, si los pusiste, con rol «Falla». **Guardar equipo**.
2. En el **Avanzado** del nodo, poné «Zona max abierta»: en 0, que es el valor de fábrica, ninguna zona abre
   ([Riego › Protecciones](../Nodos/Riego/README.md#protecciones-valores-de-fábrica)).
3. Medí el caudal de cada zona a mano: poné un vaso medidor bajo un gotero durante un tiempo fijo, repetí 2 o 3 veces y promediá antes de cargar **Caudal (ml/min por gotero)**. Cuanto más largo el tiempo medido, menor el error. **Cebado (s)** es otro ajuste.

## 6. Comprobar que anda

Con agua en el tanque, en Riego elegí la zona y un minuto, y tocá **Regar**. Riega la zona correcta, se ve la secuencia
en la pantalla y para sola.

## 7. Si no anda

- **No abre ninguna zona.** «Zona max abierta» sigue en 0 ([Riego › Protecciones](../Nodos/Riego/README.md#protecciones-valores-de-fábrica)).
- **Con los flotantes instalados no deja regar.** El tanque de solución está vacío o un flotante está al revés: probalo
  con el tester ([Gas, riego y puerta](que-comprar.md#gas-riego-y-puerta)).

## Seguí en

- [Armar el nodo de riego](armar-el-riego.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
