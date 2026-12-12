**Español** · [English](herramientas.en.md)

# Herramientas mínimas

Lo que hace falta para armar y probar los nodos, en el orden en que lo vas a usar. Ni precios ni marcas: en cada caso,
qué mirar al comprar.

## En la mesa (el primer Clima, sin soldar)

| Herramienta | Para qué en Canopilot | Qué mirar |
|---|---|---|
| **Cable USB de datos** | El primer grabado de cada nodo. | Hay cables que sólo cargan y no pasan datos: son la causa más común de que la compu no vea la placa. Si tiene el mismo conector que tu celu, probalo con el celu: si la compu ve sus fotos, pasa datos. |
| **Cables Dupont** | Unir el sensor a la placa sin soldar ([Instalar Canopilot §4](instalar.md#4-conectá-el-sensor-y-dalo-de-alta-en-el-master)). | Un kit de los tres tipos: macho-macho, macho-hembra y hembra-hembra (suelen venir 40 de cada uno). El sensor va directo a la placa con hembra-hembra. |
| **Protoboard** | Sumar el capacitor y las resistencias del [Clima](armar-el-clima.md) sin soldar. | Una común: no queda en la sala. |

Nada más: para empezar en la mesa no hace falta soldar ni medir (las lecciones que miden usan el tester de abajo).

## Para llevarlo a la sala (nodos de 5 V)

Lo que anduvo en la mesa se suelda, o va a un shield de borneras o a conectores tipo Wago
([14 · Unir cables](../aprender/14-unir-cables.md)). Con shield o Wago no hace falta soldador.

| Herramienta | Para qué en Canopilot | Qué mirar |
|---|---|---|
| **Tester (multímetro)** | El único instrumento que hace falta: continuidad, tensión y resistencia ([04 · Multímetro](../aprender/04-multimetro.md)). | **Continuidad que suene.** Si vas a medir 220 V, una categoría (CAT) y una tensión a la altura de donde lo uses; el tablero es CAT III. Puntas sanas. |
| **Soldador con control de temperatura, y su soporte** | Todo lo que va en la caja de los nodos ([05 · Soldar](../aprender/05-soldar.md)). | Que puedas bajarle la temperatura: con más calor sale más humo de flux. Un soporte para dejarlo siempre ahí. Punta fina. |
| **Estaño para electrónica, con flux** | Ídem. | El de estaño y plomo funde a 183 °C; el sin plomo SAC305, a 217-220 °C ([05 · Soldar](../aprender/05-soldar.md)). Fino, de 0,5 a 0,8 mm. |
| **Alicate de corte** | Cortar los cables al largo justo ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#alimentación)). | Que corte al ras. |
| **Pelacables** | Los cables de la fuente y de las cargas. | Que ajuste al calibre del cable. |
| **Termocontraíble** | Aislar empalmes ([14 · Unir cables](../aprender/14-unir-cables.md)). | Varios diámetros. |
| **Anteojos de seguridad** | Al soldar y al cortar alambre: el estaño salta. | — |
| **Cinta de papel y marcador** | Etiquetar cada nodo y sus conectores ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)), y marcar la térmica de la sala. | — |

## Para lo que lleva 220 V (Potencia y Riego)

Antes, [00 · Seguridad](../aprender/00-seguridad.md). Si nunca cableaste 220 V, que lo haga un electricista
([Qué pedirle al electricista](que-pedirle-al-electricista.md)).

| Herramienta | Para qué | Qué mirar |
|---|---|---|
| **Destornilladores chicos** | Las borneras de los módulos de relés y de la fuente. | Para la caja de 220 V, mejor aislados según IEC 60900: llevan el doble triángulo con «1000 V». Igual se trabaja **con las térmicas bajas** ([00 · Seguridad](../aprender/00-seguridad.md)). |
| **Buscapolo** | Encontrar la fase: las fichas argentinas no la fijan ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). | El buscapolo es un destornillador con una lucecita: prende cuando la punta toca la fase. |
| **Cables puente** | Puente de un IN a GND del módulo de relés ([PUESTA §1.0b](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas)). | Con cocodrilos o Dupont. |
| **Velador o lámpara común** | Probar la caja de 220 V antes de conectar el deshumidificador ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)), y encontrar la térmica de la sala. | — |

## Útiles

| Herramienta | Para qué |
|---|---|
| **Frasco con tapa hermética y sal fina** | La [prueba de la sal](../Nodos/Clima/README.md#calibrar-humedad-prueba-de-la-sal), para corregir la humedad del Clima. No hace falta para empezar. |
| **Malla desoldante** | Sacar estaño de más (el puente entre pads de la [lección 5](../aprender/05-soldar.md)). |
| **Tercera mano o lupa** | Sostener la perfboard y mirar las soldaduras. |
| **Crimpadora de faston** | Los faston hembra del switch de la puerta ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)). |
| **Extractor de humo de soldadura** | Sacar el humo del flux donde se genera. Si no tenés, ventilá y mantené la cara fuera del humo. |
| **Taladro y mecha** | Abrir el agujero del prensacables: una mecha del diámetro del prensacables, o una escalonada. |

## Seguí en

- [Aprender](../aprender/README.md): cómo se usa cada herramienta.
- [Checklist de puesta en marcha](checklist-puesta-en-marcha.md).
- [Qué comprar y qué evitar](que-comprar.md).
- [Todas las guías](README.md).
