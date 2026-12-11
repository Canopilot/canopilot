**Español** · [English](usar-reglas.en.md)

# ¿Cómo armo una regla?

Una regla tiene tres partes: **Cuando** ocurre un evento, **Si** se cumplen las condiciones y **Hacer** ejecuta las acciones.

## 1. Qué vas a lograr

Armar una regla sencilla en tu master y ver que se dispara: te manda un aviso por Telegram.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master con un Clima dado de alta y Telegram configurado | [Ver la temperatura y recibir avisos](recorrido-clima-y-avisos.md) |
| 1 | El simulador del sitio, para mirar el formulario antes: guarda la regla pero no la dispara | [Simulador](../web/index.html) |

La regla se ejecuta en el master. No necesitás comprar otro nodo para probarla.

## 3. Probalo antes de comprar

En el [simulador](../web/index.html) podés abrir Control → Reglas y armar la regla del §5 para ver el formulario. El
simulador guarda la regla pero no la dispara: la prueba se hace en tu master real (§6).

## 4. Armarlo

- La regla no requiere cableado. Para sumar nodos y lecturas, seguí [Armar el master](armar-el-master.md) y el recorrido de ese equipo.

## 5. Configurarlo en el master

En Control → Reglas, tocá **Agregar regla**:

1. **Cuando:** «un sensor cruza un umbral». En **sensor**, la temperatura de tu Clima (por ejemplo
   `cp-clima-…/sht3x_44/temp`); «por encima de»; en **valor**, 1 °C menos que la temperatura que marca Estado; y en
   **sostenido min**, 1. Con 1 minuto sostenido dispara aunque la temperatura ya esté arriba; con 0 espera a que cruce.
2. **Si:** nada. Una condición se revisa cuando ocurre el evento; no dispara la regla por sí sola.
3. **Hacer:** «avisar por Telegram», con el **mensaje** `prueba de regla`.
4. Tocá **Guardar cambios**.

## 6. Comprobar que anda

Al minuto llega `prueba de regla` a Telegram. Después tocá **Quitar regla** y **Guardar cambios**, o apagá su
interruptor (**Habilitar regla**). El historial del master registra las acciones enviadas y la causa.

## 7. Si no anda

- **No se dispara.** Revisá que la regla esté activa y que el evento cruce el umbral durante el minuto indicado.
- **Se dispara aunque no esperabas.** Revisá **Si**: todas las condiciones deben cumplirse en el momento del evento.
- **La salida no queda encendida al usar Hacer.** Una acción de prender/apagar sin duración es puntual; el ambiente puede volver a reclamarla.
- **El objetivo quedó cambiado.** «cambiar objetivo» dura hasta que cambia la fase, y ahí vuelve el guardado;
  antes no vuelve solo: armá otra regla que lo devuelva, o cambialo a mano en Control → Ambiente.

## Seguí en

- [Todos los recorridos](README.md#qué-querés-lograr).
