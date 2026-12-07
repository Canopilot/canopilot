**Español** · [English](herramientas.en.md)

# Herramientas mínimas

Lo que hace falta para armar y probar los nodos. Ni precios ni marcas: en cada caso, qué mirar al comprar.

## Imprescindibles

| Herramienta | Para qué en Canopilot | Qué mirar |
|---|---|---|
| **Multímetro** | El banco de cada nodo: continuidad, tensión y resistencia ([04 · Multímetro](../aprender/04-multimetro.md)). | **Continuidad que suene.** Si vas a medir 220 V, una categoría (CAT) y una tensión a la altura de donde lo uses; el tablero es CAT III ([Fluke](https://www.fluke.com/en-us/learn/blog/safety/multimeter-guide)). Puntas sanas. |
| **Soldador con control de temperatura, y su soporte** | Todo lo que va en la caja de los nodos ([05 · Soldar](../aprender/05-soldar.md)). | Que puedas bajarle la temperatura: con más calor sale más humo de flux ([HSE](https://www.hse.gov.uk/PUBNS/indg249.pdf)). Un soporte para dejarlo siempre ahí ([Stony Brook EHS](https://www.stonybrook.edu/ehs/safety-information/Safety-Guide-Soldering-Safety.html)). Punta fina. |
| **Estaño para electrónica, con flux** | Ídem. | El de estaño y plomo funde a 183 °C; el sin plomo SAC305, a 217-220 °C ([05 · Soldar](../aprender/05-soldar.md)). Fino, de 0,5 a 0,8 mm. |
| **Alicate de corte** | Cortar los hilos de UTP al largo justo ([PINOUT de Clima](../Nodos/Clima/PINOUT.md#alimentación)). | Que corte al ras. |
| **Pelacables** | Los cables de las cargas y de la fuente. Los hilos de UTP no hace falta pelarlos. | Que ajuste al calibre del cable. |
| **Destornilladores chicos** | Las borneras de los módulos de relés y de la fuente. | Para la caja de 220 V, mejor aislados según IEC 60900: llevan el doble triángulo con «1000 V» ([Boddingtons](https://www.boddingtons-electrical.com/understanding-insulating-tools-to-iec-en-60900-standard.html)). Igual se trabaja **con las térmicas bajas** ([00 · Seguridad](../aprender/00-seguridad.md)). |
| **Buscapolo** | Encontrar la fase: las fichas argentinas no la fijan ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). | El buscapolo es un destornillador con una lucecita: prende cuando la punta toca la fase. |
| **Cable USB de datos** | El primer grabado de cada nodo. | Hay cables que sólo cargan y no pasan datos: son la causa más común de que la PC no vea la placa ([Adafruit](https://learn.adafruit.com/adafruit-metro-m0-express/metro-m0-help)). Usá uno que sepas que pasa datos. |
| **Termocontraíble** | Aislar empalmes ([14 · Unir cables](../aprender/14-unir-cables.md)). | Varios diámetros. |
| **Anteojos de seguridad** | Al soldar y al cortar alambre: el estaño salta ([Stony Brook EHS](https://www.stonybrook.edu/ehs/safety-information/Safety-Guide-Soldering-Safety.html)). | — |
| **Cinta de papel y marcador** | Marcar la térmica del cuarto ([00 · Seguridad](../aprender/00-seguridad.md)) y etiquetar cada nodo y sus conectores ([PINOUT de Clima › Materiales](../Nodos/Clima/PINOUT.md#materiales)). | — |

## Para el banco de la Potencia

| Herramienta | Para qué | Qué mirar |
|---|---|---|
| **Cables puente** | Puente de IN a GND (§1.0b) y de GPIO26 a GND (§1.5). | Con cocodrilos o Dupont. |
| **Velador o lámpara común** | Probar la caja de 220 V antes de conectar el deshumidificador ([HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)), y encontrar la térmica del cuarto. | — |
| **Protoboard** | Armar circuitos de prueba sin soldar. | — |
| **Cables Dupont macho-macho** | Los cables del armado del [Clima](armar-el-clima.md). | — |

## Útiles

| Herramienta | Para qué |
|---|---|
| **Malla desoldante** | Sacar estaño de más (el puente entre pads de la [lección 5](../aprender/05-soldar.md)). |
| **Tercera mano o lupa** | Sostener la perfboard y mirar las soldaduras. |
| **Crimpadora de faston** | Los faston hembra del switch de la puerta ([Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas)). |
| **Extractor de humo de soldadura** | Sacar el humo del flux donde se genera ([HSE](https://www.hse.gov.uk/PUBNS/indg249.pdf)). Si no tenés, ventilá y mantené la cara fuera del humo. |
| **Taladro y mecha** | Abrir el agujero del prensacables: una mecha del diámetro del prensacables, o una escalonada. |

## Seguí en

- [Aprender](../aprender/README.md): cómo se usa cada herramienta.
- [Checklist de puesta en marcha](checklist-puesta-en-marcha.md).
- [Qué comprar y qué evitar](que-comprar.md).
- [Todas las guías](README.md).
