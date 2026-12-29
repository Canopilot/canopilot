**Español** · [English](usar-el-master.en.md)

# Usar el master, pantalla por pantalla

Para qué sirve cada pantalla de la web del master, cuándo tocarla y cómo hacer lo más usado. Lo que ya tiene su guía
va enlazado. La contraseña, actualizar y el respaldo están en [Mantener el master](mantener-el-master.md); qué
significa cada aviso, en [Avisos](avisos.md).

## Dónde está cada pantalla

En el celular, abajo están **Estado**, **Control**, **Gráficos** y **Más**; **Más** abre las demás, en una lista: **Riego**, **Cámara**, **Fases**, **Luces**, **Aire**, **Equipos** y **Ajustes**. En la compu todo
está en la columna de la izquierda. **Cámara** aparece sólo si tenés una cámara.

| Pantalla | Dónde | Qué se hace ahí | Guía |
|---|---|---|---|
| Estado | abajo | ver la sala, prender o apagar a mano, atajos, notas | [Estado](#estado) |
| Control › Ambiente | abajo, en Control | objetivos y equipos de temperatura, humedad y CO₂ | [Humedad](recorrido-humedad.md) · [Temperatura](recorrido-temperatura.md) · [CO₂](recorrido-co2.md) |
| Control › Reglas | abajo, en Control | Cuando, Si y Hacer | [Reglas](usar-reglas.md) |
| Control › Atajos | abajo, en Control | botones que frenan salidas unos minutos | [Atajos](usar-atajos.md) |
| Control › Tareas | abajo, en Control | órdenes guardadas para repetir | [Tareas](#tareas) |
| Gráficos | abajo | curvas, eventos y exportar | [Gráficos](#gráficos) |
| Riego | Más | regar ahora, programas e instalación | [Riego](recorrido-riego.md) |
| Cámara | Más | fotos | [Cámara](recorrido-camara.md) |
| Fases | Más | el plan del cultivo y el ciclo | [Fases](#fases) |
| Luces | Más | horario, nivel y corte | [Luces](recorrido-luces.md) |
| Aire | Más | el aire acondicionado | [Aire](recorrido-aire.md) |
| Equipos | Más | alta, salidas y protecciones | [Equipos](#equipos) |
| Ajustes | Más | sala, avisos, acceso, respaldo y apariencia | [Ajustes](#ajustes) |

## Estado

**Para qué sirve:** es la portada de la sala. Arriba la fase y la luz; después las mediciones con su objetivo, las
salidas con quién las maneja, los atajos, los avisos, el riego y las notas.

**Cuándo tocarla:** todos los días; es lo primero que se abre.

### Prender o apagar algo a mano

1. **Buscá la salida** en **Equipos**. Arriba quedan las que están en manual, las que tienen un problema y las que
   elegiste ver; las demás, plegadas en **Ver N más** (o **Ver los N**, si no hay ninguna arriba).
2. **Tocá ON u OFF.** Así nomás queda sin vencimiento: hasta que toques **AUTO**, aunque el master se
   reinicie. OFF también frena al automático.
3. **Para que vuelva sola:** abrí **Cambiar duración**, destildá **Sin vencimiento**, poné los **Minutos** (de 1 a
   10080) y recién ahí tocá **ON** u **OFF**. En un aire es **Cambiar duración y modo**, con **Temperatura °C** y
   **Modo**.
4. **AUTO** la devuelve a lo automático.

Casos especiales:

- **CO₂:** **ON** pide segundos (hasta 5 min); **OFF** no tiene plazo y queda hasta **AUTO**.
- **Luz regulable:** **Sin vencimiento** viene destildado, así un ON a mano no la deja prendida de noche.
- **Bomba y válvulas de riego:** las maneja la secuencia de riego; el botón **Regar a mano en Riego** te lleva.
- **Algo quedó en manual más de 12 h:** sale el aviso «… está en manual hace más de 12 h». Tocá **AUTO** si fue un
  olvido.

Cada fila que no está en manual tiene **Dejar siempre a la vista** o **Pasar a «Ver más»**, para elegir qué queda
arriba.

### Cortar las luces por mantenimiento

Hace falta que en **Luces** esté elegida la **Alimentación**: la salida que le da corriente a las lámparas. Con eso,
su fila en Estado trae:

1. **Apagar por 30 min:** corta y vuelve sola al horario.
2. **Cortar alimentación (mantenimiento)** y después **Confirmar corte:** queda cortada hasta que vuelvas. Estado
   dice «Alimentación cortada (mantenimiento) · Tocar Reanudar».
3. **Reanudar:** vuelve al horario. En **Luces** es **Reanudar alimentación**.

### Mediciones y nombres de los puntos

**Más mediciones** despliega todas las lecturas, agrupadas por punto. El lápiz (**Renombrar**) cambia cómo se ve un
punto: escribí el **Nombre visible** y tocá **Guardar nombre**. Vacío vuelve al nombre automático. No cambia las
claves ni el historial.

### Notas

La tarjeta **Notas** es un cuaderno de la sala: escribí (por ejemplo «Cambié el agua») y tocá **Guardar nota**. Entra
hasta 512 bytes; la cuenta lo dice. Se ven las últimas 50, y todas salen en el CSV del día ([Gráficos](#gráficos)).

### Empezar el ciclo

Si la fase no tiene fecha de inicio, Estado ofrece **Empezar ciclo hoy**: muestra la fecha, el próximo cambio y la
luz, y arranca al tocar **Empezar**. Necesita que el master tenga hora válida. Sin ninguna lectura todavía, ofrece
**Preparar el plan**, que te lleva a [Fases](#fases).

### Pendientes y avisos

- **Pendientes de configuración:** lista las reglas y los atajos que usan una salida o una señal que no existe, con
  **Revisar reglas** y **Revisar atajos**.
- **Limpiar aviso:** saca ese aviso de la lista. Si el problema se resuelve y vuelve, aparece de nuevo.
- **Historial (N):** los últimos avisos, con su fecha. Qué significa cada uno: [Avisos](avisos.md).

## Fases

**Para qué sirve:** es el plan del cultivo. Cada fase (vege, flora, secado y las que sumes) trae su horario de luz,
los objetivos de día y de noche, el CO₂, cuánto dura y cuál sigue. La tarjeta del ciclo lleva la cuenta de los días.

**Cuándo tocarla:** al empezar un cultivo, al pasar de fase y al terminarlo.

### Ajustar una fase

1. **Abrí la tarjeta** de la fase.
2. **Luz:** **Prenden a las** y **Horas de luz**, o **Luz continua (24 horas)**, con una **Referencia diaria** para
   las reglas que cuentan desde el inicio del día.
3. **Día y noche:** **Temperatura °C** y la humedad, en **HR (%)** o en VPD según **Humedad por**. Con un ambiente de
   CO₂, **CO₂ ppm**. Con luz regulable, **Nivel de luces %**.
4. **Duración:** **Dura (días)** y **Siguiente fase**. Vacíos, la fase no vence y no tiene siguiente.
5. **Rampa de clima** (opcional): los objetivos al final de la fase. El master va de los del inicio a esos, día por
   día, a lo largo de la duración.
6. Tocá **Guardar fases**.

**Agregar fase**, con su **Nombre de la fase**, suma una. **Renombrar** cambia el nombre en todo lo que la usa, y las
flechas ↑ ↓ la mueven en la lista.

### Pasar de fase a mano

1. En la tarjeta de la fase a la que vas, tocá **Activar**. Muestra qué se aplica: horario, objetivos, CO₂ y riego.
2. Tocá **Activar ahora**.
3. Si esa fase ya estuvo en este ciclo, pregunta: **Ciclo nuevo** archiva el actual y arranca de cero; **Mismo
   ciclo** sigue contando.

Con cambios sin guardar, **Activar** espera: guardá primero.

### Que cambie sola

1. Debajo de la tarjeta del ciclo, tildá **Cambio automático por fecha**.
2. Cada fase con **Dura (días)** y **Siguiente fase** pasa a la siguiente al vencer, a la hora de encendido de la
   siguiente (con luz continua, su **Referencia diaria**). Sin siguiente fase, avisa al vencer y se queda.
3. **Degradé entre fases** (opcional): durante la fase lleva la temperatura y la humedad, de a poco, hacia los
   objetivos de la siguiente; el nivel de luz también, si las dos fases lo fijan. Las horas de luz y el CO₂ cambian
   recién al pasar. Una **Rampa de clima** cargada a mano tiene prioridad.

### Programar un cambio para una fecha

Con el cambio automático tildado aparece **Programar para una fecha**:

1. Elegí la **Próxima fase**.
2. Poné la **Fecha de transición** como día y mes (DD/MM): se usa la primera fecha futura con ese día y mes.
3. Leé debajo cómo cambia el horario de luz.
4. Tocá **Programar transición**. Para deshacerlo, **Cancelar transición**.

Reemplaza el próximo salto de la cadena. Necesita que el master tenga hora válida.

### Empezar, terminar o arrancar un ciclo nuevo

- **Ciclo nuevo:** arranca hoy con la fase activa y archiva el ciclo actual.
- **Terminar ciclo:** archiva el ciclo, apaga el cambio automático y cancela la transición programada. La fase y sus
  ajustes quedan como estaban. Necesita hora válida.
- Antes de cerrar, ofrece **Notas finales del ciclo (opcional)**: **Guardar nota y continuar** o **Continuar sin
  nota**.

### Corregir fechas y bajar datos

- **Historial del ciclo** › **Corregir fechas del historial:** cada fase con su fecha de inicio. **Agregar fase
  anterior** suma una de antes, por ejemplo si el cultivo arrancó antes que el master. Tocá **Guardar historial**.
- **Ciclos anteriores:** por cada ciclo archivado, **Resumen (JSON)** y **Datos (CSV)**, que junta los CSV de todos
  sus días.
- **Compartir ciclo:** **Exportar ciclo** e **Importar ciclo** pasan el plan de fases a otra sala o a otra persona
  ([Plantillas de ciclo](../docs/PLANTILLAS-CICLO.md)).

## Gráficos

**Para qué sirve:** ver cómo anduvo la sala: las curvas de las mediciones, cuándo prendió cada salida, el día y la
noche por separado, y bajar los datos.

**Cuándo tocarla:** para ver si un equipo da abasto, comparar sensores o revisar qué pasó a la noche.

### Ver un gráfico

1. **Rango:** **6 h**, **24 h** o **7 d**.
2. **Elegir equipos y sensores:** en **Mediciones**, tildá punto y variable (hasta 4 fuentes a la vez); en **Equipos**, las
   salidas cuyos prendidos querés ver como tramos. El gráfico se actualiza solo.

Debajo, **Día y noche** es una tabla con el promedio de cada medición, de día y de noche, con el rango de cada uno
y el objetivo. **Resumen del rango**, plegado, suma el mínimo, el máximo y el tiempo con datos.

### Ver fechas puntuales

1. Abrí **Fechas** y completá **Desde** y **Hasta**, en hora de la sala, hasta 7 días.
2. Tocá **Aplicar**. **Volver a vivo** vuelve al rango relativo.

Para sensores que ya no están en la sala, **Consultar sensores históricos**.

### Guardar una vista

En **Vistas**, escribí el **Nombre de vista** y tocá **Guardar vista**: queda en el master, hasta
10, y se ve desde cualquier dispositivo. Para usarla, elegila en **Vistas guardadas** y tocá **Cargar vista**;
**Quitar vista** la borra.

### Bajar los datos

En **Exportar**:

- **CSV del día:** elegí el **Día** y tocá **Descargar CSV**. Trae las mediciones, el estado de cada salida, cada
  acción con su causa y las notas.
- **JSON del rango:** **Descargar JSON del rango** baja lo que muestra el gráfico.

Sin disco ni tarjeta SD no hay historial: los datos quedan sólo en el gráfico corto. Cuando pasa, el gráfico
muestra el enlace **Ver el historial**.

## Tareas

**Para qué sirve:** guardar una orden que repetís, como regar una zona unos segundos o prender el extractor 10
minutos, para mandarla con un toque.

**Cuándo tocarla:** para lo que hacés a mano seguido.

### Guardar una tarea

1. En **Control › Tareas**, tocá **Nueva tarea**.
2. Completá **Nombre de tarea** y elegí el **Tipo**: **Salida manual** o **Regar zona**.
3. **Salida manual:** **Salida**, **Estado** (prender o apagar) y **Minutos** (de 1 a 10080); en un aire, también
   **Temperatura °C**. **Regar zona:** **Zona**, **Medida** (**Segundos** o **Mililitros**) y **Cantidad**.
4. Tocá **Guardar tarea**. Guardar no manda ninguna orden.

### Usarla

- **Ejecutar una vez** manda la orden. Para cambiar los minutos sólo esta vez, escribilos en el campo de al lado;
  vacío, usa los guardados (**Usar duración guardada**).
- Después de ejecutarla, **Deshacer** devuelve el control anterior.
- **Editar**, **Duplicar** y **Quitar tarea** hacen lo que dicen; ninguno manda órdenes.
- Si cambió la función de su salida, la tarea pide **Revisar**: editala y guardala antes de volver a usarla.
- Una tarea de más de un día pregunta antes; **Ejecutar igual** la manda.

## Equipos

**Para qué sirve:** una tarjeta por equipo, con su alta, sus señales, sus salidas, su conexión y sus protecciones.

**Cuándo tocarla:** al sumar, cambiar o sacar un equipo, y para ajustar protecciones. El alta paso a paso está en
[PUESTA-EN-MARCHA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos).

### Cambiar la dirección de un equipo

- **Equipo Nuevo o sin señal:** en su tarjeta, **Corregir dirección**. Se abre el alta con su IP, su puerto y su tipo:
  corregí la IP. El master lo muda sólo si la dirección nueva responde, y conserva su ID y sus enlaces. Un equipo
  Zigbee no cambia de dirección.
- **Equipo ya dado de alta:** en **Editar equipo** › **Conexión**, corregí la IP o el puerto y tocá **Guardar
  equipo**. Antes de guardar prueba la dirección nueva; si no contesta, queda la anterior.

### Reemplazar un equipo

1. En la tarjeta del viejo, tocá **Quitar equipo**. Antes de confirmar muestra qué lo usa: señales, salidas,
   ambientes, reglas, tareas, atajos y sensores virtuales. Confirmá con **Confirmar: quitar …**.
2. Conectá el nuevo en la misma dirección (la misma IP).
3. Aparece como **Nuevo** y dice «Hay un equipo quitado en esta dirección…». Elegí **Trasladar …** con el nombre
   del viejo y dalo de alta: se pueden trasladar las señales que coinciden en las reglas, los ambientes y los sensores
   virtuales. Los gráficos y el historial conservan las claves anteriores.

### Quitar un equipo y Dados de baja

- **Quitar equipo** lo saca de la sala. El historial y lo que lo nombra se conservan; sus puntos quedan ausentes hasta
  corregirlos o volver a agregarlo.
- Un equipo quitado pasa a **Dados de baja**: si vuelve a anunciarse, no entra solo. **Volver a agregar** lo trae.
- Después de cambiar el firmware de un equipo, **Cambios de señales del equipo** muestra las que aparecieron y las
  ausentes; **Limpiar señales ausentes** saca sólo los enlaces ausentes.

### Sensores virtuales

Una cuenta entre sensores que ya tenés; se usa como un sensor más en reglas, ambientes, gráficos y Estado.

1. En **Sensores virtuales**, tocá **Agregar sensor virtual** (la primera vez, **Combinar lecturas**).
2. Completá el **ID** (con él lo nombran las reglas y los ambientes), el **Nombre visible** y la **Cuenta**: Promedio,
   Principal con respaldo, Mínimo, Máximo o Diferencia A−B.
3. Elegí los **Puntos** (en una diferencia, el primero que marques menos el segundo). En **Principal con respaldo**
   se eligen **Principal** y **Respaldo**; si miden el mismo aire, tildá **Miden el mismo aire: avisar si no
   coinciden**.
4. Tocá **Guardar cambios**.

### Protección del compresor

En **Configurar salidas**, una salida con función Deshumidificador o Aire trae **Protección del compresor**, tildada de
fábrica: el compresor no vuelve a arrancar hasta 3 min después de apagarse. Sacala sólo si el equipo ya se protege
solo.

### Tope de marcha (duty máximo)

En un nodo con salidas propias, como la Potencia, cada salida tiene sus protecciones, con cualquier función menos Lámpara,
Válvula de CO₂ y «Nada conectado»: **Configurar salidas** › **Configurar CH1**, **CH2**… El tope en porcentaje está en
**Editar equipo** › **Avanzado** › **Protecciones** › la salida › **Avanzado**.

1. **Mínimo prendido** y **Mínimo apagado:** el tiempo más corto que queda en cada estado.
2. **Tope de marcha:** **Tiempo máximo** fija la **Marcha acumulada** y el **Descanso**; **Duty máximo (%)** los saca
   de un porcentaje y una **Ventana (min)**. Por ejemplo, 90 % y 60 min dan 54 min de marcha y 6 min de descanso.

   ![Con duty máximo 90 % y ventana de 60 min, la salida marcha 54 min y descansa 6](img/tope-de-marcha.svg)
3. Tocá **Guardar**.

Si el equipo no trae estos ajustes, dice «El equipo no informa ajustes de protección.».

## Ajustes

**Para qué sirve:** lo de la sala y lo del master.

**Cuándo tocarla:** al instalar, y cuando cambia algo de la sala, del acceso o de la red.

- **Sala:** el **Nombre** de la sala.
- **Avisos:** los umbrales y Telegram. Ver [Avisos](avisos.md).
- **Acceso** y **Respaldo:** ver [Mantener el master](mantener-el-master.md).
- **WiFi del master:** sólo con el master en un ESP32. **Red** y **Clave**; al guardar, el master se reinicia en la red
  nueva. Si no conecta, levanta la red «cp-master rescate» para cargar otra.
- **Integraciones:** Zigbee2MQTT ([ZIGBEE](../docs/ZIGBEE.md)).

### Apariencia y Portada

- **Tema** (Oscuro, Sistema o Claro), **Idioma** y **Color de acento** quedan guardados en este dispositivo.
- **Portada** elige y ordena las tarjetas de Estado: tildá las que querés ver, ordenalas con ↑ ↓ y tocá **Guardar
  portada**. Se guarda en el master para todos los dispositivos.
- **Para volver a ver una tarjeta que ocultaste:** en **Portada**, tildala de nuevo y tocá **Guardar portada**.

### Arranque escalonado

Aparece cuando tenés dos o más salidas con la misma función. Para cada función elegí la espera: **Apagado**, 30 s,
1 min, 2 min o 5 min. Si dos salidas de esa función piden prender, la segunda espera; apagar no espera. Luz,
CO₂ y riego no entran. Tocá **Guardar cambios**.

### Diagnóstico

**Copiar diagnóstico** copia la versión, los equipos y su conexión, los sensores y los avisos activos, para pegarlo
[donde pidas ayuda](../FAQ.md#dónde-pido-ayuda). No lleva claves, tokens, chats ni datos de tu red, y no es el respaldo. Si no se pudo copiar, abrí
**Lo que se copió** y copialo a mano.

### Historial

Dice dónde se guardan los datos (en el disco del master o en la tarjeta SD) y si anda. «No hay dónde guardar el
historial» quiere decir que los datos quedan sólo en el gráfico corto; «No se pudo guardar el historial» trae el
motivo.

## Seguí en

- [Mantener el master](mantener-el-master.md): contraseña, actualizar, mover, desinstalar y respaldo.
- [Avisos](avisos.md): qué significa cada uno y qué hacer.
- [Reglas](usar-reglas.md) y [Atajos](usar-atajos.md).
- [13 · La web del master, primeros pasos](../aprender/13-web-del-master.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
