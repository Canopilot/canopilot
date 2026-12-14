**Español** · [English](00-seguridad.en.md)

# 00 · Seguridad

Va antes que cualquier otra lección. Si algo de esta página no lo podés cumplir, no armes la Potencia ni conectes la
garrafa.

## Para qué te sirve en Canopilot

- Los bornes de los relés (los tornillos donde van los cables de cada aparato; un relé es un interruptor que maneja el ESP32, ver [07](07-reles.md)) de la **Potencia** (CH1-CH12) llevan **220 V**: lámparas, deshumidificador, extracción,
  ventilación, calefacción y humidificación ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)). En
  **Riego**, la bomba y las válvulas pueden ser de 220 V ([Nodo Riego](../Nodos/Riego/README.md)).
- La **válvula de CO₂** deja pasar gas de una garrafa a una sala donde entra gente.
- Canopilot **no es un dispositivo de seguridad**: un ESP32 se cuelga, un relé se pega, un sensor se traba
  ([Portada](https://canopilot.com/#seguridad)).

## Teoría mínima

En una sala con Canopilot hay dos cosas que te pueden matar: la red de 220 V y el CO₂.

**220 V.** Lo que lastima es la corriente que pasa por tu cuerpo, y la red la puede hacer pasar. La fase es el cable
con tensión; el neutro, el de vuelta. Hay dos protecciones y ninguna reemplaza a la otra:

- La **térmica** (termomagnética) protege los cables de sobrecargas y cortocircuitos
  ([UNMdP, Electroconciencia N.º 7](https://electrica.fi.mdp.edu.ar/electroconciencia/electroconciencia-hojita-n7-protecciones-electricas-domiciliarias.pdf)).
  A vos no te protege.
- El **diferencial** protege a las personas: corta cuando parte de la corriente se va a tierra, por ejemplo por tu
  cuerpo. Para eso su corriente de operación no puede pasar de **30 mA**
  ([apunte de la UNR sobre la AEA 90364-7-771, ed. 2006](https://www.fceia.unr.edu.ar/de-sire/Apunte_ProyectoInstalacionesElectricas.pdf)).
  No corta si tocás la fase y el neutro a la vez: esa corriente vuelve por el neutro y no se va a tierra. Tampoco
  protege lo que está conectado antes de él.
- El ESP32 no corta una sobrecorriente. La corta la térmica ([README](../README.md#seguridad)).

![La térmica corta fase y neutro y protege los cables; si parte de la corriente se va a tierra, por una carcasa con falla o por el cuerpo, el diferencial de 30 mA corta](img/00-termica-diferencial.svg)

**La tierra de protección (PE).** Es el tercer cable: une las partes metálicas de un equipo con la tierra de la casa. Si una carcasa se energiza por una falla, esa corriente se va por la tierra en vez de por tu cuerpo, y así el diferencial la detecta y corta. En Canopilot el relé corta sólo la fase; la tierra va directa de la bornera a cada carga, y con todo apagado el tester tiene que dar continuidad hasta cada carga y cada parte metálica de las cajas ([Armar el tablero, etapa 4](../guias/armar-el-tablero.md#etapa-4--220-v-al-final-con-las-térmicas-bajas)).

Las fichas argentinas no fijan cuál es la fase y cuál el neutro: para saberlo, buscapolo
([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). El buscapolo es un destornillador con una lucecita: prende cuando la punta toca la fase. Se cablea siempre con las térmicas
bajas, y bajar una no alcanza: tenés que comprobar que bajaste la que corresponde: con el tester en alterna, sin tensión en lo que vas a
tocar, probado antes y después en un enchufe con tensión. Un buscapolo apagado no prueba que no haya tensión.

**CO₂.** Es más pesado que el aire (densidad relativa 1,53) y se junta abajo. NIOSH fija 5000 ppm (ppm: partes por millón, cuánto CO₂ hay en el aire) como promedio en
8 h, 30.000 ppm como tope por 15 min y 40.000 ppm como peligro inmediato para la vida
([NIOSH](https://www.cdc.gov/niosh/npg/npgd0103.html)). El buzzer del Clima, con su sensor de CO₂, suena con 5000 ppm
([Nodo Clima](../Nodos/Clima/README.md)).

La válvula de CO₂ es normal cerrada, pero puede quedar trabada abierta. El software no la cierra, sólo avisa
([SISTEMA §5.4](../docs/SISTEMA.md)). Por eso, antes de conectar la garrafa hacen falta dos cosas: la **llave manual** al alcance
y el **caudal medido** en el caudalímetro del regulador, con el tope por hora cargado en el master
([cómo, en la 15](15-garrafa-regulador-caudal.md#práctica-leer-el-caudal-y-calcular-tu-tope)). Se recomienda una tercera, la **alarma de CO₂
independiente**: es lo único que corta la válvula si falla el software o se pega el relé
([guía de la alarma](../guias/alarma-co2.md)).

## Práctica: encontrá la térmica de la sala y probá el diferencial

**Necesitás:** un velador que sepas que anda, cinta de papel y un marcador.

**Hacés:**

1. Enchufá el velador en un tomacorriente de la sala y prendelo.
2. En el tablero eléctrico de la casa (donde están las térmicas), apretá el botón de prueba del diferencial (suele decir **T** o **Test**; mirá cuál es en el tuyo).
   Después volvé a subirlo.
3. Bajá las térmicas de a una hasta que el velador se apague. Pegale una cinta a esa que diga «Sala de cultivo» y
   volvé a subirla.
4. Repetí el paso 3 con cada tomacorriente que vaya a alimentar la Potencia o el Riego.

**Tenés que ver:**

- En el paso 2, el diferencial salta y **el velador se apaga**. Si no salta, si el velador sigue prendido o si el
  tablero de tu casa no tiene diferencial, no cablees nada: eso lo resuelve un electricista matriculado, antes que Canopilot.
- En el paso 3, **una** térmica apaga el velador. Si la sala toma de más de un circuito, anotá todas: se bajan
  todas antes de abrir la caja de la Potencia.

## Errores típicos

- **Bajar la térmica de al lado.** El velador del paso 3 es la prueba de que bajaste la correcta.
- **Cortar el neutro en vez de la fase.** El relé tiene que cortar la fase
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). Si corta el neutro, la carga
  queda con tensión aunque esté apagada.
- **Abrir la caja de la Potencia con el ESP32 apagado y creer que no hay 220 V.** Con las térmicas arriba, los
  bornes tienen tensión aunque la placa esté desenchufada.
- **Usar el sensor de CO₂ del Clima como alarma.** Es el mismo que dosifica: no cuenta
  ([PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.md#paso-1-8)).
- **Tener la garrafa conectada mientras probás.** Va desconectada hasta cumplir §1.8.
- **Dejar pelos de cable sueltos.** El DIM (el cable que les baja la intensidad a las lámparas) y la puerta son baja tensión, pero en la bornera quedan al lado
  de los bornes de 220 V ([PUESTA-EN-MARCHA §1.7](../docs/PUESTA-EN-MARCHA.md#paso-1-7)).
- **Dejar la caja abierta o sin prensacables en una sala húmeda.** Caja cerrada, prensacables, continuidad de tierra
  y fusible (recomendado) antes de energizar ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)). Más sobre el prensacables, en el [glosario](glosario.md); cómo se monta, en [Montaje en una sala húmeda](../guias/montaje-sala-humeda.md).

## Seguí en

- [README › Seguridad](../README.md#seguridad) y [SECURITY.md](../SECURITY.md): qué cubre el software y qué no.
- [PUESTA-EN-MARCHA §1.7 y §1.8](../docs/PUESTA-EN-MARCHA.md#paso-1-7): cablear las cargas y lo que tiene que estar antes de
  la garrafa.
- [HARDWARE §5 y §6](../docs/HARDWARE.md): trampas y lo que decide quien lo instala.
- [La alarma de CO₂ independiente](../guias/alarma-co2.md).
- [07 · Relés](07-reles.md).
- [Montaje en una sala húmeda](../guias/montaje-sala-humeda.md): la caja de 220 V.
- [Todas las lecciones](README.md).
