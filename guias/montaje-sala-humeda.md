**Español** · [English](montaje-sala-humeda.en.md)

# Montaje en una sala húmeda

Una sala de cultivo tiene humedad alta, agua de riego, condensado y fumigaciones. La electrónica va **seca**: es la
regla del repo ([PINOUT de Clima › Tubo aspirado](../Nodos/Clima/PINOUT.md#tubo-aspirado)). Antes, [00 ·
Seguridad](../aprender/00-seguridad.md).

## La caja de 220 V

- **Caja IP65 cerrada, con prensacables,** fusible cerámico (recomendado) y diferencial de 30 mA a la entrada del tablero
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).
- **Qué quiere decir IP65:** el 6, hermética al polvo; el 5, aguanta chorros de agua a baja presión desde cualquier
  dirección. No es para sumergir ([RS](https://uk.rs-online.com/web/content/discovery/ideas-and-advice/ip-ratings)).
  El IP es el de la caja armada como dice el fabricante: cada agujero que le hacés sin su prensacables lo pierde.
  Seguí las instrucciones de montaje del fabricante de tu caja.
- **Antes de energizar,** lo que mide el electricista: [Qué pedirle al electricista › Qué tiene que medir](que-pedirle-al-electricista.md#4-qué-tiene-que-medir).
- **El relé corta la fase,** y la tierra va directa a la carga ([PINOUT de Riego › Alimentación](../Nodos/Riego/PINOUT.md#alimentación)).

## Cables

- **Un prensacables por cable,** del diámetro del cable: la hoja de cada prensacables dice qué rango sella.
- **Las entradas, por abajo o de costado,** y el cable haciendo una curva hacia abajo antes de entrar, para que el agua
  que corre por el cable gotee antes de llegar al prensacables (*drip loop*).
- **Alivio de tracción:** el tirón lo soporta la caja, no la soldadura ni la bornera
  ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)).
- **Baja tensión lejos de 220 V:** el DIM, la puerta y los flotantes llegan a borneras con 220 V al lado: sin pelos
  sueltos ([por qué](que-pedirle-al-electricista.md#3-qué-le-mostrás)). Con el devkit, si el cable de la puerta pasa
  al lado de los de 220 V, sumá 100 nF de GPIO35 a GND
  ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)).

![La curva del cable antes del prensacables: el agua gotea en lo más bajo](img/curva-cable.svg)

## Condensación

Cuando una caja se enfría, chupa aire húmedo de afuera, y la humedad y el condensado corroen los componentes
([AutomationDirect](https://www.automationdirect.com/adc/overview/catalog/enclosure_thermal_management_-a-_lights/breathers_-a-_drains)).

**Opcional.** Respiraderos, drenajes y barniz hacen falta sólo si la caja queda en la sala y se enfría y se calienta
con las luces. Si dudás, no barnices: un barniz mal puesto deja inservible el sensor.

- **Respiraderos (*breathers*):** igualan la presión de adentro con la de afuera sin perder el IP de la caja
  (AutomationDirect).
- **Drenajes:** dejan salir el agua que se junta adentro (AutomationDirect). Van en el punto más bajo de la caja,
  que es donde se junta.
- **No montes la caja donde le caiga el condensado** del deshumidificador o del aire, ni debajo de la línea de riego.

## Barniz protector

Con agua condensada o gases corrosivos, Sensirion sugiere proteger la placa con un barniz (*conformal coating*), pero
la abertura del sensor de humedad **nunca** se barniza: lo deja inservible
([Sensirion, instrucciones de manejo, rev. 4 de 2014](https://www.sos.sk/docs/1/1872/Sensirion_Humidity_Sensors_Handling_Instructions_V4.pdf)).

**Qué no se barniza** ([PCBWay](https://www.pcbway.com/blog/PCB_Design_Layout/PCB_Conformal_Coating_Which_Components_Need_Masking_8826be3b.html)):

- los contactos de los conectores: el USB, las borneras y las fichas de los sensores;
- los botones, como BOOT y EN;
- las ventanas ópticas, como la del BH1750;
- los relés, que se evalúan caso por caso porque sus contactos son mecánicos;
- los sensores: el SHT, el SCD y el MH-Z19.

Barnizá **después** de probar el nodo en el banco, y tapá antes lo que no va.

## Los nodos en la sala

- **Clima:** adentro del tubo aspirado, con la electrónica seca y el sensor lejos del regulador. Tubo blanco, o gris
  forrado con cinta de aluminio, para que no lo caliente la luz
  ([PINOUT de Clima › Tubo aspirado](../Nodos/Clima/PINOUT.md#tubo-aspirado)).
- **Cámara:** en su caja, con la lente libre, a la altura que da la cuenta de
  [Dónde va cada sensor](donde-va-cada-sensor.md#cámara).
- **Aire:** el LED afuera del split, a 1-3 cm de la ventana del receptor, sin tapar las ventilaciones. Ningún cable
  entra al equipo ([Armar el Aire](armar-el-aire.md)).
- **Riego:** si lleva 220 V, una caja con las dos zonas, como el tablero; el tanque de solución, a pocos metros, porque
  los flotantes se leen por cable ([Armar el Riego](armar-el-riego.md)).
- **Antena lejos del metal,** y acceso al USB y a BOOT/EN sin desarmar
  ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)).
- **Etiqueta en cada nodo** con su nombre en Canopilot, la fecha y los puertos ocupados (ídem).

## Seguí en

- [HARDWARE §5 y §6](../docs/HARDWARE.md).
- [Dónde va cada sensor](donde-va-cada-sensor.md).
- [Qué comprar y qué evitar](que-comprar.md).
- [Todas las guías](README.md).
