**Español** · [English](usar-atajos.en.md)

# ¿Cómo freno todo cuando entro al cuarto?

El atajo **Estoy en el cuarto** apaga la salida de CO₂ durante 15 minutos. No reemplaza la alarma independiente.

## 1. Qué vas a lograr

Arrancar con un toque el atajo de presencia y dejar el CO₂ apagado durante el tiempo configurado.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | Una salida de CO₂ configurada en el master | [Armar el tablero](armar-el-tablero.md) |

El atajo de fábrica se llama **Estoy en el cuarto**, dura 15 minutos y apaga CO₂. Los atajos no suman equipos.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html), tocá **Estoy en el cuarto** en Estado. Vas a ver el atajo activo con cuenta
regresiva. Tocá **Stop** para terminarlo antes.

## 4. Armarlo

- No requiere cableado propio. Para configurar la salida de CO₂, seguí [Armar el tablero](armar-el-tablero.md).

## 5. Configurarlo en el master

En Más → Operar → Atajos, editá **Estoy en el cuarto**: elegí cuánto dura y qué salidas apaga. Un atajo sólo puede apagar
CO₂; no puede prenderlo. Se puede guardar aunque todavía no exista la salida elegida.

## 6. Comprobar que anda

Iniciá el atajo desde Estado. Confirmá que aparece activo y que CO₂ queda bloqueado mientras dura; al terminar, el master
retoma el control normal. **Stop** lo termina antes. El atajo requiere que el master tenga hora válida para iniciarse.

## 7. Si no anda

- **No arranca.** El atajo necesita hora real válida; revisá la hora del master.
- **No ves el botón.** Revisá la lista en Más → Operar → Atajos; una lista vacía no muestra botones.
- **Querés que detenga otras salidas también.** Agregalas al atajo: sólo actúa sobre las salidas que elegiste.

## Seguí en

- [Armar el tablero](armar-el-tablero.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
