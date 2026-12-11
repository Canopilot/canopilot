**Español** · [English](usar-atajos.en.md)

# ¿Cómo freno todo cuando entro a la sala?

El atajo **Estoy en la sala** apaga la salida de CO₂ durante 15 minutos. De fábrica sólo apaga el CO₂: para frenar
más cosas, sumalas al atajo. No reemplaza la alarma independiente.

## 1. Qué vas a lograr

Arrancar con un toque el atajo de presencia y dejar el CO₂ apagado durante el tiempo configurado.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | Una salida de CO₂ configurada en el master | [Armar el tablero](armar-el-tablero.md) |

El atajo de fábrica se llama **Estoy en la sala**, dura 15 minutos y apaga CO₂. Los atajos no suman equipos.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html), tocá **Estoy en la sala** en Estado: se abre un panel que dice qué hace
(«Actúan: CO₂: …»). Tocá **Lanzar** y el atajo queda activo, con cuenta regresiva. Para cortarlo antes, tocá de nuevo
el atajo.

## 4. Armarlo

- No requiere cableado propio. Para configurar la salida de CO₂, seguí [Armar el tablero](armar-el-tablero.md).

## 5. Configurarlo en el master

En Control → Atajos, editá **Estoy en la sala**: elegí cuánto dura y qué salidas apaga, y tocá **Guardar cambios**.
Puede haber hasta 4 atajos. Un atajo sólo puede apagar CO₂; no puede prenderlo. Se puede guardar aunque todavía no
exista la salida elegida.

## 6. Comprobar que anda

Tocá el atajo en Estado y después **Lanzar**. Confirmá que aparece activo, con cuenta regresiva, y que CO₂ queda
bloqueado mientras dura; al terminar, el master retoma el control normal. Tocar de nuevo el atajo lo termina antes. El
atajo requiere que el master tenga hora válida para iniciarse.

## 7. Si no anda

- **No arranca y dice «falta hora válida».** El atajo necesita hora real; revisá la hora del master.
- **El panel dice «No hacen nada, esta sala no tiene la salida: CO₂».** Falta la salida de CO₂: configurala antes, en
  Más → Equipos → **Configurar salidas**, con **Función** «Válvula de CO₂».
- **No ves el botón.** Revisá la lista en Control → Atajos; una lista vacía no muestra botones.
- **Querés que detenga otras salidas también.** Agregalas al atajo: sólo actúa sobre las salidas que elegiste.

## Seguí en

- [Armar el tablero](armar-el-tablero.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
