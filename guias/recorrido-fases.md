**Español** · [English](recorrido-fases.en.md)

# ¿Cómo armo el plan de cultivo por fases?

Cada fase trae su horario de luz, sus objetivos de día y de noche y cuánto dura, y el master pasa de una a la otra. Qué
hace cada campo está en [Usar el master › Fases](usar-el-master.md#fases); acá va el orden para dejarlo andando. Los
valores los elegís vos.

## 1. Qué vas a lograr

Un plan con tus fases y tus valores, un ciclo empezado, y que el master cambie de fase solo, con rampa si la querés, o
en la fecha que elijas.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master con hora válida: sin hora no empieza un ciclo ni programa un cambio | [Armar el master › La hora](armar-el-master.md#etapa-b--la-hora) |
| 1 | Un Clima dado de alta y con lectura: sin lectura, Estado ofrece **Preparar el plan** en lugar de **Empezar ciclo hoy** | [Ver la temperatura y recibir avisos](recorrido-clima-y-avisos.md) |

**Opcional:** un ambiente de CO₂, para el **CO₂ ppm** de cada fase ([¿Cómo sumo CO₂ a mi sala?](recorrido-co2.md)), y luces
con DIM, para el **Nivel de luces %** ([¿Cómo manejo las luces?](recorrido-luces.md)).

No hace falta comprar nada más: el plan vive en el master.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html), en Más → Cultivo → Fases:

1. Abrí la tarjeta de una fase, cambiá **Horas de luz** y tocá **Guardar fases**. En Estado, la barra del ciclo sigue al
   horario nuevo.
2. En **Ciclo actual** › **Plan de fases**, tildá **Cambiar de fase automáticamente**, y en la fase activa poné **Dura
   (días)** y **Siguiente fase**: el plan muestra las fechas.
3. Probá **Activar**, **Cambio puntual** y **Ciclo nuevo**.

**Exportar ciclo** e **Importar ciclo** se prueban en tu master.

## 4. Armarlo

- El plan no requiere cableado. Para sumar nodos y lecturas, seguí [Armar el master](armar-el-master.md) y el recorrido
  de cada equipo.

## 5. Configurarlo en el master

1. En Más → Cultivo → Fases, abrí la tarjeta de cada fase ([Ajustar una fase](usar-el-master.md#ajustar-una-fase)):
   - **Prenden a las** y **Horas de luz**, o **Luz continua (24 horas)** con su **Referencia diaria**.
   - De día y de noche, **Temperatura °C** y la humedad. **Humedad por** elige HR o VPD: al cambiarlo, el valor se
     convierte, y abajo se ve el equivalente en la otra.
   - **CO₂ ppm** y **Nivel de luces %**, si tenés con qué.
   - **Dura (días)** y **Siguiente fase**. Vacíos, la fase no vence.
   - **Rampa de clima** (opcional): los objetivos al final de la fase. El master va hacia ellos día a día.
2. Para una fase más, tocá **+** (**Agregar fase**) y escribí su **Nombre de la fase**. Tocá **Guardar fases**.
3. En **Ciclo actual** › **Plan de fases**, tildá **Cambiar de fase automáticamente**: al vencer, pasa a la siguiente
   a la hora en que prenden sus luces. **Degradé de clima y luz** (opcional) lleva de a poco la temperatura, la humedad
   y el nivel de luz hacia los de la fase siguiente; las horas de luz y el CO₂ cambian recién al pasar. Una **Rampa de
   clima** escrita a mano le gana.
4. Si el cultivo arranca en otra fase que la activa, en su tarjeta tocá **Activar** → **Activar ahora**.
5. Empezá el ciclo: en Estado, **Empezar ciclo hoy** → **Empezar**; o en Fases, **Ciclo nuevo**. Si empezaste antes, en
   **Historial del ciclo** › **Corregir fechas del historial**, cambiá **Empezó el** y tocá **Guardar historial**.
6. Para pasar en una fecha justa, en **Cambio puntual** elegí la **Próxima fase** y la **Fecha de transición** (DD/MM),
   y tocá **Programar transición**. Reemplaza el próximo salto; **Cancelar transición** lo deshace
   ([Programar un cambio para una fecha](usar-el-master.md#programar-un-cambio-para-una-fecha)).
7. Al cosechar, **Terminar ciclo**: archiva el ciclo y frena los cambios automáticos; la fase y sus ajustes quedan.
   Antes ofrece **Notas finales del ciclo (opcional)**.
8. Para llevar el plan a otra sala o pasárselo a alguien, en **Compartir ciclo**, **Exportar ciclo** baja
   `canopilot-ciclo.json`. En el otro master, **Importar ciclo**, leé el resumen y tocá **Confirmar reemplazo del
   plan**. Entra sin fechas: después elegí el inicio del ciclo. Qué viaja y qué no:
   [Compartir un plan de cultivo](../docs/PLANTILLAS-CICLO.md).

## 6. Comprobar que anda

- En **Plan de fases**, la nota dice «Usa las fechas del plan.» y cada fase muestra **Empieza el** con su fecha.
- En Estado, el plan dice la fase y en qué día va: «Fase · día …».
- Con un cambio programado, **Cambio puntual** dice «Programada: …».
- El día que marca el plan, a la hora en que prenden las luces de la fase siguiente, Estado cambia de fase.

## 7. Si no anda

- **Dice «Sin cambio automático. Falta fecha de inicio» o «… duración».** Empezá el ciclo (paso 5) o poné **Dura
  (días)** en la fase activa.
- **Dice «Avisa al vencer. Falta elegir la siguiente fase.»** Sin **Siguiente fase**, al vencer avisa y la fase sigue.
- **Dice «En espera de hora válida en el master.»** Revisá la hora: [Armar el master](armar-el-master.md#etapa-b--la-hora).
- **El ambiente de humedad dice «la fase controla por VPD» y no regula.** La fase fija la humedad de la otra forma:
  cambiá **Humedad por** en la fase, o lo que **Mira** el ambiente. Lo mismo al revés, con «la fase controla por HR».
- **Activar pide guardar.** Hay cambios sin guardar: tocá **Guardar fases** primero.
- **Importar ciclo rechaza el archivo.** Un riego en ml necesita el caudal calibrado en este master; un archivo que no
  vale no cambia el plan ([Compartir un plan de cultivo](../docs/PLANTILLAS-CICLO.md)).

## Seguí en

- [Controlar la temperatura](recorrido-temperatura.md): calefactor y extractor.
- [Leer los gráficos y afinar el control](leer-graficos-y-afinar.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
