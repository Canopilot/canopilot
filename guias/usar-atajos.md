**Español** · [English](usar-atajos.en.md)

# ¿Cómo freno las salidas cuando entro a la sala?

Con un atajo: un botón en Estado que, durante los minutos que elijas, deja apagadas las salidas que le cargaste. De
fábrica vienen dos, y se editan: **Estoy en la sala** apaga sólo el CO₂; para frenar todo al entrar, sumale las otras
salidas. Un atajo no reemplaza la alarma independiente de CO₂.

## 1. Qué vas a lograr

Que un toque en Estado frene el CO₂ y lo que sumes mientras estás adentro, y que al terminar la sala vuelva sola a lo
automático.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | Al menos una salida dada de alta en el master, por ejemplo la de CO₂ | [Armar el tablero](armar-el-tablero.md) |

Los dos atajos de fábrica:

| Atajo | Dura | Apaga |
|---|---|---|
| **Estoy en la sala** | 15 min | CO₂ |
| **Fumigar** | 30 min | CO₂, extractor, ventilador y luz |

Puede haber hasta 4 atajos, de 1 a 1440 minutos cada uno. Un atajo no suma equipos: actúa sobre las salidas que ya
tenés. Los de fábrica aparecen en Estado cuando la sala tiene todas las salidas que usan; si los editás, se ven siempre.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html), tocá **Estoy en la sala** en Estado: se abre un panel que dice qué hace
(«Actúan: CO₂: …»). Tocá **Lanzar** y el atajo queda activo, con cuenta regresiva. Para cortarlo antes, tocá de nuevo
el atajo.

## 4. Armarlo

- No requiere cableado propio. Para dar de alta las salidas, seguí [Armar el tablero](armar-el-tablero.md).

## 5. Configurarlo en el master

En **Control → Atajos** hay una tarjeta por atajo.

1. **Elegí el atajo.** Editá uno de los que hay, o tocá **Agregar atajo** para uno nuevo.
2. **Nombre y tiempo.** Completá **Nombre** y **Minutos** (de 1 a 1440). **Ícono** es opcional: es el dibujo del botón.
3. **Acciones.** Cada acción es una fila con dos listas:
   - la salida, entre las que tu sala tiene («En la sala»): CO₂, Riego, Luz, Extractor, Ventilador, Deshumidificador,
     Humidificador o Calefactor;
   - qué hace: **Apagar**, o **Prender** en extractor, ventilador, deshumidificador, humidificador y calefactor. CO₂ y
     riego sólo se apagan. La luz se apaga, y con una luz regulable también se puede llevar a un porcentaje
     (**Luz al X %**, que no prende una luz apagada) o prender a un porcentaje (**Prender al X %**, también de noche;
     al terminar vuelve al horario).
4. **Sumar o sacar.** **Agregar acción** suma una fila; **Quitar acción** la saca. Para frenar todo al entrar, agregá
   a **Estoy en la sala** una fila por cada salida que quieras apagada mientras estás adentro.
5. **Guardar.** Tocá **Guardar cambios**.

Una acción sobre una salida que tu sala todavía no tiene (por ejemplo, el extractor de **Fumigar**) queda guardada,
dice «Sin salidas todavía» y no hace nada hasta que la des de alta. **Quitar atajo** borra el atajo entero.

## 6. Comprobar que anda

1. Tocá el atajo en Estado. El panel lista qué salidas actúan y qué les pasa.
2. Tocá **Lanzar**. El botón queda marcado, con la cuenta regresiva.
3. Mirá las salidas en Estado: cada una dice que la maneja el atajo, y la que apaga queda apagada aunque el automático
   la pida.
4. Al terminar el tiempo, el master vuelve a lo automático. Tocar de nuevo el atajo lo termina antes, y tocar otro lo
   reemplaza.

El atajo necesita que el master tenga hora válida para arrancar. Si la pierde con uno activo, el atajo sigue hasta que toques Parar.

## 7. Si no anda

- **No arranca y dice «falta hora válida».** El atajo necesita hora real; revisá la hora del master.
- **El panel dice «No hacen nada, esta sala no tiene la salida: CO₂».** Falta esa salida: dala de alta en
  Más → Equipos → **Configurar salidas**, con **Función** «Válvula de CO₂». **Lanzar igual** arranca el atajo con las
  salidas que sí hay.
- **Editaste el atajo mientras corría y sigue haciendo lo de antes.** El atajo activo conserva sus acciones hasta que
  lo pares o arranques otro.
- **No ves el botón.** Revisá la lista en Control → Atajos; una lista vacía no muestra botones.
- **Querés que detenga otras salidas también.** Agregalas al atajo: sólo actúa sobre las salidas que elegiste.

## Seguí en

- [Usar el master, pantalla por pantalla](usar-el-master.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
