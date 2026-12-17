**Español** · [English](que-pedirle-al-electricista.en.md)

# Qué pedirle al electricista

Si nunca cableaste 220 V, esa parte de la Potencia y del Riego la hace un electricista matriculado
([Armar el tablero](armar-el-tablero.md), [Armar el Riego](armar-el-riego.md)). Esta guía dice qué le pedís,
qué le mostrás y qué tiene que medir. Quién puede firmar y con qué matrícula depende de tu municipio o tu provincia.
Si sólo sumás un humidificador o un ventilador, no hace falta electricista: va en un enchufe WiFi
([Enchufes WiFi: Shelly y Tasmota](enchufes-wifi.md)).

Antes: [00 · Seguridad](../aprender/00-seguridad.md). La práctica de esa lección ya te deja la térmica de la sala
rotulada y el diferencial probado.

## 1. Antes de llamarlo

- **La baja tensión, armada y probada.** La Potencia pasa su banco sin cargas, etapas 1 a 3 de
  [Armar el tablero](armar-el-tablero.md#3-etapas-de-armado): con una placa Waveshare, el banco de su §5; con el devkit
  ESP32-WROOM-32, el de su §6, con el alta y la carga máxima de §6.4. El Riego,
  [Armar el Riego](armar-el-riego.md), etapas 1 a 3. El electricista conecta 220 V a algo que ya anda.
- **Lo que no le pedís:** el dim, las reglas de fuga de luz y la prueba antes de la garrafa
  ([Armar el tablero, etapa 4](armar-el-tablero.md#etapa-4--220-v-al-final-con-las-térmicas-bajas)), ni el alta y el
  primer riego (etapa 5 del riego). Eso lo hacés vos.
- **Una lista de las cargas.** Por cada una: el canal, el nombre que tiene en Equipos, el contacto (NA, normal abierto, en la placa dice NO; o NC), si es de
  220 V o de continua, y la potencia que dice su etiqueta. Por ejemplo, «Salida N · deshumidificador · NA ·
  220 V · 500 W».

## 2. Qué le pedís

**Para toda la sala:**

- **Un circuito para la sala**, que salga del tablero eléctrico de la casa con su térmica bipolar y un diferencial de 30 mA
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). Que el cable y la térmica banquen
  todo junto: con el DIM abierto, las lámparas van al 100 %. Sumá la corriente de las etiquetas de las tuyas (en la
  instalación de referencia, unos 18 A las 4), más el deshumidificador y el aire (HARDWARE §5).
- **La tierra hasta cada carga** y hasta cada parte metálica de las cajas.

**En la caja de la Potencia** ([Armar el tablero, etapa 4](armar-el-tablero.md#etapa-4--220-v-al-final-con-las-térmicas-bajas)):

- las protecciones (térmicas bipolares), la entrada de la fuente central (con una placa Waveshare, también la de su fuente de 12 o 24 V) y
  la tierra;
- cada carga en su relé: **el relé corta la fase**, con un fusible antes (recomendado; sin térmica por salida)
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder));
- las lámparas, mejor por un contactor o un SSR que prende su relé; directo al relé, sólo si el pico de arranque
  (inrush) de sus drivers entra ([16 · Cargas grandes](../aprender/16-cargas-grandes-contactor.md#teoría-mínima));
- un equipo que viene con ficha, con un tomacorriente por salida o con la ficha cortada, como prefiera
  ([Armar el tablero › Lado de 220 V](armar-el-tablero.md#lado-de-220-v)). Con más de 10 A, ni ficha ni tomacorriente
  de 10 A: uno de 20 A, o la carga cableada directo a borneras de esa corriente;
- una carga con contactor, con el fusible de la rama del contactor, con su cable, para la corriente de la carga;
  y, recomendado, uno chico aparte para la bobina, el que diga la hoja del contactor
  ([16 · El contactor](../aprender/16-cargas-grandes-contactor.md#qué-pedirle-al-electricista));
- un motor sin protección térmica propia, con guardamotor o relé térmico regulado a la corriente de su etiqueta;
- la caja cerrada, con prensacables ([Montaje en una sala húmeda](montaje-sala-humeda.md)).

**En la caja del Riego** ([Armar el Riego, etapa 4](armar-el-riego.md#etapa-4--las-cargas-al-final-con-las-térmicas-bajas)):

- por cada carga, la fase (o el +, si es de continua) al COM de su relé, con un fusible antes (recomendado), y el NA a la carga;
- con válvulas de 24 VAC, uno de los cables del secundario de su transformador al COM, en lugar de la fase, y el otro
  directo a la carga, sin diodo; el transformador queda siempre alimentado;
- el neutro (o el −) y la tierra, directos a la carga; si es de continua, el diodo en paralelo, con la banda del lado del +
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

**Un informe por escrito** con lo que midió, los valores y la fecha.

## 3. Qué le mostrás

| Qué | Dónde |
|---|---|
| Qué carga va en cada canal, con qué contacto y qué hace sin 5 V | [Potencia › Qué hace cada salida](../Nodos/Potencia/README.md#salidas-configurables) |
| Qué cable va a qué borne | [PINOUT de la Potencia](../Nodos/Potencia/PINOUT.md) y [PINOUT del Riego](../Nodos/Riego/PINOUT.md) |
| Por qué cada canal está como está | [HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales) |
| Las trampas de 220 V que ya mordieron | [HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder) |
| El contacto de la alarma de CO₂, si la armaste, en serie con la válvula | [La alarma de CO₂ independiente](alarma-co2.md) |
| Tu lista de cargas | la del punto 1 |

**Lo que no se cambia,** aunque le parezca raro. Son decisiones de diseño:

- **La salida de la válvula con el contacto de la alarma de CO₂ en serie, si hay alarma.** Con la alarma
  sin alimentar, la válvula no recibe tensión; sin alarma, esa salida alimenta la válvula directo. La alarma es recomendada porque es lo único que corta la
  válvula si falla el software o se pega el relé ([HARDWARE §4](../docs/HARDWARE.md#4-buzzer-y-alarma-independiente)).
- **La baja tensión, lejos de 220 V.** El DIM y la puerta llegan a borneras al lado de 220 V: sin pelos
  sueltos ([Armar el tablero](armar-el-tablero.md)).
- **La sobrecorriente la corta la térmica,** nunca un ESP32 ([00 · Seguridad](../aprender/00-seguridad.md#teoría-mínima)).

## 4. Qué tiene que medir

| Qué | Cuándo | Qué tiene que dar | De dónde sale |
|---|---|---|---|
| Que bajó la térmica que corresponde | antes de tocar nada | sin tensión, medido con el tester en alterna, probado antes y después en un enchufe con tensión | [00 · Seguridad](../aprender/00-seguridad.md) |
| Dónde está la fase | antes de cablear cada carga | la fase va al COM del relé; con contactor, la fase de la carga va a 1/L1 | [HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder) |
| Continuidad de la tierra | con todo apagado | continuidad hasta cada carga y cada parte metálica | [Armar el tablero, etapa 4](armar-el-tablero.md#etapa-4--220-v-al-final-con-las-térmicas-bajas); también la pide la [Res. SRT 900/2015](https://argentina.gob.ar/sites/default/files/res_srt_900_15-guia-practica_0.pdf), que es para lugares de trabajo |
| Valor de la puesta a tierra de la casa | una vez | el que pide la reglamentación (AEA 90364); que lo anote en el informe | [Res. SRT 900/2015](https://argentina.gob.ar/sites/default/files/res_srt_900_15-guia-practica_0.pdf) |
| Aislación del circuito nuevo | antes de energizar | la que pide la reglamentación (AEA 90364, parte 6); que la anote en el informe | [AEA 90364, parte 6](https://editores-srl.com.ar/sites/default/files/aea_20240923_todo_sobre_instalaciones_electricas_todo_sobre_aea_90364.pdf) |
| El diferencial | al energizar | salta con su botón de prueba; si tiene instrumento, que anote el disparo | [00 · Seguridad](../aprender/00-seguridad.md) |
| Una lámpara común en lugar del deshumidificador | antes de conectar el deshumidificador | prende y apaga con su canal | [HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar) |
| Un canal con contactor | al energizar, antes de conectar la carga | con el canal en OFF, tester en alterna entre 2/T1 y neutro: 0 V; en ON, ~220 V. Con el nodo sin 5 V, el contactor suelta si el canal es NA y queda cerrado si es NC | [16 · El contactor](../aprender/16-cargas-grandes-contactor.md) |
| La fuente central | al energizar | 5,1-5,2 V en sus bornes; si no, se ajusta | [HARDWARE §3](../docs/HARDWARE.md#3-alimentación) |

Después, cada paso de [PUESTA §1.7](../docs/PUESTA-EN-MARCHA.md#paso-1-7) con las cargas, uno por uno, mirando que dé lo que
dice «Bien».

## 5. Fotos de control

Las de la etapa 4 de [Armar el tablero](armar-el-tablero.md#4-fotos-de-control) y las de la etapa 4 de
[Armar el Riego](armar-el-riego.md#4-fotos-de-control): cada bornera rotulada, el contacto de la
alarma, si la hay, en serie con la salida de la válvula, las protecciones con el calibre a la vista, la tierra, los prensacables y la caja cerrada.
Sumales una foto del informe firmado.

## Seguí en

- [Armar el tablero](armar-el-tablero.md) y [Armar el Riego](armar-el-riego.md).
- [La alarma de CO₂ independiente](alarma-co2.md).
- PUESTA-EN-MARCHA [§1.7](../docs/PUESTA-EN-MARCHA.md#paso-1-7) y [§1.8](../docs/PUESTA-EN-MARCHA.md#paso-1-8): las cargas y la garrafa.
- [Todas las guías](README.md).
