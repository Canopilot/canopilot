**Español** · [English](usar-reglas.en.md)

# ¿Cómo armo una regla?

Una regla tiene tres partes: **Cuando** ocurre un evento, **Si** se cumplen las condiciones y **Hacer** ejecuta las acciones.

## 1. Qué vas a lograr

Armar una regla sencilla y ver en el simulador cómo cambia el objetivo del ambiente.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El simulador del sitio, que trae un cuarto y sus lecturas de ejemplo | [Simulador](../web/index.html) |
| 1 | Una lectura de sensor y un ambiente en la configuración del master | [Armar el master](armar-el-master.md) |

La regla se ejecuta en el master. No necesitás comprar otro nodo para probarla.

## 3. Probalo antes de comprar

En el [simulador](../web/index.html), abrí Más → Control → Reglas y agregá una:

1. **Cuando:** cada 1 minuto.
2. **Si:** el sensor `clima/temp` está por encima de 20 °C.
3. **Hacer:** cambiar el objetivo del ambiente de temperatura; poné 26 °C de día y 20 °C de noche.

Guardá y esperá el siguiente minuto: como el cuarto de ejemplo supera 20 °C, el objetivo del ambiente cambia. Miralo en
Control → Ambiente. Bajá la lectura con **T −1 °C** hasta dejarla debajo de 20 °C; en el siguiente minuto la condición
**Si** no se cumple y el objetivo ya no cambia.

## 4. Armarlo

- La regla no requiere cableado. Para sumar nodos y lecturas, seguí [Armar el master](armar-el-master.md) y el recorrido de ese equipo.

## 5. Configurarlo en el master

En Más → Control → Reglas, completá **Cuando**, **Si** (opcional) y **Hacer**, y guardá. Una condición se revisa cuando
ocurre el evento; no dispara la regla por sí sola. Para probar cambios de configuración, usá primero el simulador.

## 6. Comprobar que anda

Repetí la prueba con las luces prendidas y mirá el objetivo del ambiente. Después apagá las luces y verificá que la regla
no lo cambie. El historial del master registra las acciones enviadas y la causa.

## 7. Si no anda

- **No se dispara.** Revisá que la regla esté activa y que el evento cruce el umbral durante el minuto indicado.
- **Se dispara aunque no esperabas.** Revisá **Si**: todas las condiciones deben cumplirse en el momento del evento.
- **La salida no queda encendida al usar Hacer.** Una acción de prender/apagar sin duración es puntual; el ambiente puede volver a reclamarla.

## Seguí en

- [Todos los recorridos](README.md#qué-querés-lograr).
