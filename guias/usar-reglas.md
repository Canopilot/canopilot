**Español** · [English](usar-reglas.en.md)

# ¿Cómo armo una regla?

Una regla tiene tres partes: **Cuando** ocurre un evento, **Si** se cumplen las condiciones y **Hacer** ejecuta las acciones.

## 1. Qué vas a lograr

Armar dos reglas en tu master y ver que se disparan: una te manda un aviso por Telegram; la otra prende una salida
durante unos minutos, sólo si se cumple una condición.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master con un Clima dado de alta y Telegram configurado | [Ver la temperatura y recibir avisos](recorrido-clima-y-avisos.md) |
| 1 | Para la segunda regla, una salida dada de alta; en el ejemplo, un extractor | [¿Cómo controlo la temperatura?](recorrido-temperatura.md) |
| 1 | El simulador del sitio, para mirar el formulario antes: guarda la regla pero no la dispara | [Simulador](../web/index.html) |

La regla se ejecuta en el master. No necesitás comprar otro nodo para probarla.

## 3. Probalo antes de comprar

En el [simulador](../web/index.html) podés abrir Control → Reglas y armar las reglas del §5 para ver el formulario. El
simulador guarda la regla pero no la dispara: la prueba se hace en tu master real (§6).

## 4. Armarlo

- La regla no requiere cableado. Para sumar nodos y lecturas, mirá [Equipos](usar-el-master.md#equipos) y el recorrido de ese equipo.

## 5. Configurarlo en el master

### Primera regla: un aviso

En Control → Reglas, tocá **Agregar regla**:

1. **Cuando:** «un sensor cruza un umbral». En **sensor**, la temperatura de tu Clima (por ejemplo
   `clima1/sht3x_44/temp`); «por encima de»; en **valor**, 1 °C menos que la temperatura que marca Estado; y en
   **sostenido min**, 1. Con 1 minuto sostenido dispara aunque la temperatura ya esté arriba; con 0 espera a que cruce.
2. **Si:** nada. Una condición se revisa cuando ocurre el evento; no dispara la regla por sí sola.
3. **Hacer:** «avisar por Telegram», con el **mensaje** `prueba de regla`.
4. Tocá **Guardar cambios**.

### Segunda regla: una condición y una salida con duración

Ventilar con el extractor cuando se apagan las luces, sólo si la humedad quedó alta. Primero se prueba con una hora
cercana; después se pasa al evento de luz.

1. **Nombre:** tocá **Agregar regla** y ponele un nombre, por ejemplo `Ventilar al apagar`. Es el que vas a ver en
   Estado.
2. **Cuando:** «a una hora», con la **hora** de la sala (la que figura arriba en la pantalla) más 2 minutos.
3. **Si:** tocá **Agregar condición** y elegí «un sensor». En **sensor**, la humedad de tu Clima (por ejemplo
   `clima1/sht3x_44/rh`); «por encima de»; y en **valor**, 5 % menos que la humedad que marca Estado, así se cumple.
4. **Hacer:** cambiá la acción a «prender/apagar». En **equipo**, tu extractor; «prender»; y en **por min**, 2.
5. Tocá **Guardar cambios**.

Cuando la probaste (§6), dejala para el uso real:

1. **Cuando:** cambialo a «evento de luz», con **luces** «se apagan» y 0 en **minutos antes (−) o después (+)**.
2. **Si:** el **valor** de humedad desde el que querés ventilar, por ejemplo 60.
3. **Hacer:** los minutos de ventilación en **por min**, por ejemplo 15.
4. Tocá **Guardar cambios**.

Con minutos, la regla manda sobre esa salida durante ese tiempo y después vuelve a mandar quien la manejaba. Con 0
(«puntual») es una sola orden: si un ambiente maneja esa salida, el ambiente sigue mandando.

### Otro ejemplo: el ventilador del aire según la luz

Con un aire dado de alta, **Hacer** ofrece «cambiar un ajuste». Son dos reglas: «evento de luz», «se prenden», con
**valor** `MID`; y «se apagan», con `LOW`. No prende ni apaga el aire.

## 6. Comprobar que anda

- **Primera regla:** al minuto llega `prueba de regla` a Telegram. Después tocá **Quitar regla** y **Guardar cambios**,
  o apagá su interruptor (**Habilitar regla**).
- **Segunda regla:** a la hora que pusiste, el extractor prende. En Estado, su fila dice quién lo maneja:
  Regla «Ventilar al apagar». A los 2 minutos vuelve a lo que decidía antes.

Para ver después qué hizo cada regla y por qué:

- **Ahora:** Estado › Equipos dice quién maneja cada salida.
- **En el tiempo:** en Gráficos, **Elegir equipos y sensores** › **Equipos** marca cuándo prendió y apagó cada salida.
- **Con la causa:** el CSV del día (Gráficos › **Exportar** › **CSV del día**) trae cada acción con la regla o el
  ambiente que la mandó.

## 7. Si no anda

- **No se dispara.** Revisá que la regla esté activa y que el evento cruce el umbral durante el minuto indicado.
- **El evento pasó pero no hizo nada.** La condición se mira sólo en ese momento: si la humedad estaba por debajo del
  valor a esa hora, la regla no sigue.
- **Se dispara aunque no esperabas.** Revisá **Si**: todas las condiciones deben cumplirse en el momento del evento.
- **La salida no queda encendida al usar Hacer.** Una acción de prender/apagar sin duración es puntual; el ambiente puede volver a reclamarla.
- **El objetivo quedó cambiado.** «cambiar objetivo» dura hasta que cambia la fase, y ahí vuelve el guardado;
  antes no vuelve solo: armá otra regla que lo devuelva, o cambialo a mano en Control → Ambiente.

## Seguí en

- [¿Cómo freno las salidas cuando entro a la sala?](usar-atajos.md): un botón en Estado que apaga lo que elijas.
- [Usar el master, pantalla por pantalla](usar-el-master.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
