**Español** · [English](leer-graficos-y-afinar.en.md)

# Leer los gráficos y afinar el control

Tres dibujos que se repiten en Gráficos: un equipo que prende y apaga de más, uno que no da abasto y un objetivo mal
puesto. Qué mirar en cada uno y qué tocar.

## 1. Armar el gráfico

1. En Gráficos, elegí **6 h** para ver los arranques de cerca, o **24 h** para el día entero.
2. En **Qué ver**: en **Mediciones**, el punto que mira el ambiente; en **Eventos de salidas**, la salida que maneja.
   Tocá **Ver gráfico**.
3. Tocá el carril de la salida, fuera de una franja: sus franjas se marcan sobre la curva. Tocá una franja: dice de
   qué hora a qué hora estuvo prendida y por qué.

**Tenés que ver:**

- La curva sobre el fondo de día y de noche, y abajo un carril por salida, con el total prendido en el rango.
- La banda del ambiente, sombreada: prende en un borde y apaga en el otro. Tocala y dice en qué valor prende y en cuál
  apaga. Aparece con un solo ambiente activo de esa variable, si mira un solo punto y ese punto está en el gráfico.

La banda es el ancho total, centrado en el objetivo: con 60 % de HR y banda 5, el deshumidificador prende con 62,5 % y
apaga con 57,5 % ([SISTEMA §5.4](../docs/SISTEMA.md#54-controladores-de-clima-y-co₂)).

## 2. Un equipo que prende y apaga de más

**Cómo se ve:** en su carril, muchas franjas cortas, una atrás de la otra. La curva va y viene de un borde de la banda
al otro en pocos minutos.

**Qué ajustar**, de lo más simple a lo más fino:

1. **La banda.** En Control → Ambiente, **Editar**, subí la **Banda total**: más ancha, más tiempo entre arranques. No
   baja de 2 °C, 5 puntos de HR, 0,2 kPa ni 100 ppm; más angosta, el equipo prendería y apagaría con el ruido del
   sensor.
2. **Promediar la medición.** En **Avanzado**, tildala y elegí los minutos, de 2 a 30. Atrasa la reacción cerca de la
   mitad de la ventana. Si el vaivén tiene un período fijo, como un deshumidificador contra el ciclo del split, usá una
   ventana igual a ese período. En la válvula de CO₂, no: se pasa de dosis.
   Ahí mismo, **Ciclo fijo** es para lo contrario: tandas largas que se pasan de la banda por los dos lados. Empareja la
   curva, pero suma arranques, hasta uno por ciclo.
3. **Mínimo prendido y Mínimo apagado.** En un nodo con salidas propias, como la Potencia, cada salida tiene los suyos
   ([Tope de marcha](usar-el-master.md#tope-de-marcha-duty-máximo)). La salida queda prendida o apagada al menos ese
   tiempo, aunque el ambiente pida lo contrario; a cambio, la curva se puede pasar un poco del borde.
4. **Protección del compresor.** En un deshumidificador o un aire viene tildada: el compresor no vuelve a arrancar hasta
   3 min después de apagarse. Dejala, salvo que el equipo ya se proteja solo
   ([Protección del compresor](usar-el-master.md#protección-del-compresor)). De fábrica, esa salida queda 5 min
   prendida y 5 min apagada como mínimo, y la web no deja bajar el apagado de 3 min (180 s). Si el manual del equipo
   pide más, subí **Mínimo apagado**.

**Tenés que ver:** en el mismo rango, menos franjas y más largas.

## 3. Un equipo que no da abasto

**Cómo se ve:** el carril queda prendido casi todo el rango, y el total se acerca a las horas del rango. La curva se
queda afuera de la banda, del lado que el equipo tiene que corregir, y no vuelve. En **Estadísticas día/noche**, **En
banda** da bajo y el **Promedio** queda lejos del **Objetivo**. Suelen llegar `Ayer el deshumidificador estuvo prendido
94 % del tiempo…` (de fábrica, desde 90 % del día) y `Humedad sobre el objetivo` ([Avisos](avisos.md)).

**Qué ajustar:**

1. La banda no lo arregla: el equipo ya está prendido.
2. Revisá el equipo: puede estar apagado, con el tanque lleno o con una falla.
3. Si la salida tiene **Tope de marcha**, lo empeora: al llegar al tope, descansa aunque el ambiente la siga pidiendo.
   Ponelo sólo si el manual del equipo pide descansos; 0 es sin tope.
4. Si el equipo anda y no alcanza, sumá otro en otra salida, en el mismo ambiente, con **Agregar salida**.

**Tenés que ver:** el carril vuelve a cortar, con huecos entre franjas, y la curva vuelve a la banda.

## 4. Un objetivo mal puesto

**Cómo se ve:** el equipo prende y apaga bien y la curva queda adentro de la banda, pero la banda está en otro valor
del que querés. O no hay banda y el carril dice «sin cambios en el rango».

**Qué revisar:**

1. Tocá la banda: dice en qué valor prende y apaga, y si es la de día o la de noche.
2. En **Estadísticas día/noche**, **Objetivo** es el de la fase. Si la banda no está centrada ahí, el objetivo sale de
   otro lado: paso 3.
3. En Control → Ambiente, la tarjeta dice el objetivo y de dónde sale, «fijo» o «de la fase»:
   - **Fijo:** en **Editar**, el **Objetivo** vale para la fase activa y la franja de ahora, día o noche; vacío, sigue a
     la fase. Los de las otras fases, en **Avanzado** › **Objetivo por fase**.
   - **De la fase:** corregilo en Más → Cultivo → Fases ([Ajustar una fase](usar-el-master.md#ajustar-una-fase)). Con
     **Rampa de clima** o **Degradé de clima y luz**, cambia día a día.
4. **Sin banda y la salida quieta:** si el ambiente de humedad dice «la fase controla por VPD» o «la fase controla por
   HR», no regula: cambiá **Humedad por** en la fase, o lo que **Mira** el ambiente.
5. **De día con el objetivo de noche:** si el master no sabe si hay luz, por ejemplo tras arrancar sin hora, rige el
   de noche. Revisá la hora ([Armar el master](armar-el-master.md#etapa-b--la-hora)).

**Tenés que ver:** la banda en el valor que elegiste y la curva adentro.

## Seguí en

- [Usar el master › Gráficos](usar-el-master.md#gráficos).
- [¿Cómo armo el plan de cultivo por fases?](recorrido-fases.md).
- [Avisos: qué significa cada uno y qué hacer](avisos.md).
