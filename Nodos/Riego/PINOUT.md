**Español** · [English](PINOUT.en.md)

# Nodo Riego — pinout y conexiones

Placa: devkit ESP32-WROOM-32 de 38 o 30 pines; el dibujo es el de 30 (tipo DOIT DevKit V1). **El orden de los pines cambia entre clones:
guiate por la serigrafía de tu placa, no por el dibujo.**

```text
                      antena
                ┌──────────────────┐
             EN ┤                  ├── D23 → zona 5
        VP (36) ┤                  ├── D22 → zona 4
        VN (39) ┤                  ├── TX0
            D34 ┤                  ├── RX0
            D35 ┤                  ├── D21 → zona 3
SOL CORTE ← D32 ┤                  ├── D19 (libre)
    D33 (libre) ┤                  ├── D18  → IN3  zona 2
    D25 (libre) ┤                  ├── D5
    D26 (libre) ┤                  ├── TX2 (17) → IN2  zona 1
 SOL BAJO ← D27 ┤                  ├── RX2 (16) → IN1  bomba de riego
    D14 (libre) ┤                  ├── D4 (libre)
            D12 ┤                  ├── D2
   D13 (zona 6) ┤                  ├── D15
            GND ┤                  ├── GND  → GND del módulo, flotantes
      5 V → VIN ┤                  ├── 3V3  → VCC del módulo de relés, pull-up de flotantes
                └───────┬──┬───────┘
                         USB
```

Ningún GPIO de riego es strap (0, 2, 5, 12, 15) ni de flash (6-11). Los libres, en [Pines libres](#pines-libres).

![Esquema del Riego: bomba y seis zonas en un módulo de 8 relés; flotante BAJO en GPIO27 y CORTE en GPIO32](diagramas/esquema.png)

## Alimentación

| Desde | A | Nota |
|---|---|---|
| +5 V y GND de la fuente | VIN y GND | |
| — | VIN–GND | 1000 µF en el nodo |
| Un cable de la alimentación de cada carga: la fase si es de 220 V, el + si es de continua, un cable del secundario del transformador si es una válvula de 24 VAC | COM de su relé; el NA, a la carga | fusible antes, recomendado |
| El otro cable: neutro, − o el otro del secundario | la carga, directo | con 220 V, la tierra también directa; si es de continua, diodo en paralelo con la carga, con la banda (el cátodo) del lado del +; la de 24 VAC va sin diodo |

Para grabar por USB, desconectar la fuente de 5 V del nodo.

**Consejo:** para los puentes y las conexiones cortas (sensores y eso) sirven los hilos sueltos de un cable UTP: son
rígidos y se sueldan fácil. Se cortan al largo justo y, al acercarles el soldador con estaño, la cubierta se retrae
sola: no hace falta pelarlos. Usar sólo los hilos que hacen falta: para llevar 5 V y GND a un sensor alcanzan dos.

## Módulo de relés (4 u 8 canales)

Cualquier canal sirve: cada función tiene su GPIO. Así quedan como en la guía y el esquema. Con uno de 4 entran la bomba
y las zonas 1 a 3.

| Módulo | ESP32 / fuente |
|---|---|
| IN1 | GPIO16 (bomba de riego) |
| IN2 | GPIO17 (zona 1) |
| IN3 | GPIO18 (zona 2) |
| IN4 | GPIO21 (zona 3) |
| IN5 | GPIO22 (zona 4) |
| IN6 | GPIO23 (zona 5) |
| IN7 | GPIO13 (zona 6) |
| IN8 | libre |
| VCC | 3V3 |
| GND | GND |
| JD-VCC | +5 V de la fuente, **con el jumper JD-VCC sacado** |

Mismo módulo que la Potencia: dispara en bajo (`reles_invertidos: "true"`). Si el tuyo dispara en alto, `"false"`.
Con el valor equivocado el relé queda prendido desde el arranque y el nodo no lo sabe: probar en banco que cada canal
suelte (PUESTA-EN-MARCHA §1.0b).

Las cargas van en **NA** (COM–NO, lo recomendado): sin 5 V,
durante un reinicio o con el nodo colgado en el arranque, el relé suelta y todo queda apagado; la válvula cierra sola
con su capacitor.

Si una carga es de 220 V y el resto de baja tensión, conviene dejar un canal libre entre unas y otras en el módulo.

## Flotantes del tanque de solución

Montados para que **con agua cierren a GND**. Compra, montaje y alturas:
[README › Flotantes](README.md#flotantes-del-tanque-de-solución).

| Flotante | Va a | Qué hace |
|---|---|---|
| BAJO | GPIO27 | aviso «Tanque de riego bajo»; no corta |
| CORTE | GPIO32 | traba: con CORTE seco la bomba de riego no arranca |

Por cada flotante, en la placa del nodo (por si el cable pasa cerca de 220 V):

- 10 kΩ del GPIO a 3V3 (además del pull-up interno);
- 100 nF del GPIO a GND;
- 1 kΩ en serie entre el GPIO y el cable del flotante;
- el otro cable del flotante, a GND.

Con «Flotantes instalados» destildado (de fábrica) no hay traba ni aviso: tildalo en la web del master, en Equipos ›
el equipo de riego › Avanzado, cuando estén instalados.

## Pines libres

| Placa | Libres |
|---|---|
| Devkit (38 o 30) | GPIO4, 14, 19, 25, 26 y 33 |
| C3 SuperMini | GPIO0, 1, 3 y 7 |

La receta no los usa: quedan para lo que agregues vos.

## Materiales

Con una placa Waveshare cambian la placa, los relés y la fuente: [Placas Waveshare](#placas-waveshare).

- Devkit ESP32-WROOM-32, de 38 o 30 pines.
- Módulo de relés de 4 u 8 canales, disparo en bajo, con jumper JD-VCC: el mismo tipo que el de la Potencia.
- Capacitor electrolítico de 1000 µF, de 10 V o más, entre VIN y GND.
- Por zona, una válvula solenoide normal cerrada o esférica motorizada con capacitor de retorno, que cierre sola sin tensión. Mirá la tensión
  en la etiqueta y la rosca: NPT o BSP.
- La bomba de riego.
- Por carga, un fusible antes del COM de su relé, recomendado. Por carga de continua, además, un diodo en paralelo con la carga, con la banda (el cátodo) del lado del +, y
  su fuente ([`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.md) §3).
- 2 flotantes reed con rosca M16, 0,5 A máx., y por cada uno una resistencia de 10 kΩ, una de 1 kΩ y un capacitor
  de 100 nF.
- Cable de 5 V y GND hasta la fuente central, más grueso que en los otros nodos por las bobinas
  ([Qué comprar › Fuentes](https://canopilot.com/guias/que-comprar.html#fuentes)).

## Otras placas

- **DevKitC de 38 pines:** el mismo firmware y la misma receta (`riego.yaml`); sólo cambia dónde está cada pin en la placa.
- **ESP32-C3 SuperMini:** `riego-c3.yaml`, el mismo firmware con otros pines. El orden de los pines cambia entre
  fabricantes: guiate por la serigrafía. Quedan sin usar 2, 8 y 9 (strap) y 18 y 19 (USB).
- **Waveshare ESP32-S3-ETH-8DI-8RO y ESP32-S3-Relay-6CH:** traen los relés; [Placas Waveshare](#placas-waveshare).

| Función | Devkit (38 o 30) | C3 SuperMini |
|---|---|---|
| Bomba | 16 | 4 |
| Zona 1 y 2 | 17 y 18 | 5 y 6 |
| Zonas 3 a 6 | 21, 22, 23 y 13 | la receta del C3 no las tiene |
| Flotantes BAJO / CORTE | 27 / 32 | 10 / 20 |

En el C3, comprobar en banco que ningún relé haga clic al enchufar ni al reiniciar: sus pines quedan sueltos
hasta que arranca ESPHome.

## Placas Waveshare

Traen relés (COM/NO/NC, 10 A) y fuente de 7 a 36 V por bornera: no llevan módulo de relés, capacitor de 1000 µF
ni el cable de 5 V. El firmware es el mismo; cambia la receta.

| | ESP32-S3-ETH-8DI-8RO (o ESP32-S3-POE-ETH-8DI-8RO) | ESP32-S3-Relay-6CH |
|---|---|---|
| Receta | `riego-s3.yaml` | `riego-s3-6ch.yaml` |
| Red | WiFi, con su antena, o cable de red (W5500) | WiFi, con su antena |
| Bomba | CH1 | CH1 |
| Zonas | 1 a 6 en CH2-CH7 | 1 a 5 en CH2-CH6 |
| Flotante BAJO | entre **DI1** y **DGND**, sin resistencias | entre **GPIO4** del conector H1 y GND |
| Flotante CORTE | entre **DI2** y **DGND**, sin resistencias | entre **GPIO5** del conector H1 y GND |

- 8DI-8RO, red: va por WiFi o, si querés, por cable de red. Por WiFi, la antena es obligatoria: enroscala en el conector SMA antes de encenderla; el módulo ESP32-S3-WROOM-1U no trae antena propia. Con el cable puesto la WiFi se apaga, así que se carga con el cable de red desenchufado. Por WiFi no se ve la señal en Equipos.
- Relay-6CH, red: enroscá la antena en el conector SMA antes de encenderla: el módulo ESP32-S3-WROOM-1U no trae antena propia.
- Bomba y válvulas, en COM y NO de su relé: sin tensión quedan apagadas.
- 8DI-8RO: las entradas están aisladas por optoacoplador. Con agua el flotante cierra y la placa lee mojado; abierto
  o con el cable cortado lee seco y traba la bomba. Quedan libres CH8, DI3-DI8 y GPIO1, 2 y 21 del conector 2×14.
- Relay-6CH: por cada flotante, las mismas piezas que en el devkit (10 kΩ a 3V3, 100 nF a GND y 1 kΩ en serie,
  [Flotantes](#flotantes-del-tanque-de-solución)). No usar GPIO21 (buzzer) ni GPIO38 (LED).
- Antes de dejarla: con «Flotantes instalados» tildado y el tanque lleno, «Riego trabado por tanque vacío» está
  apagado; al desenchufar el cable de CORTE se prende a los pocos segundos.

![Esquema del Riego en la 8DI-8RO: la bomba en CH1, las zonas 1 a 6 en CH2-CH7 y los flotantes BAJO y CORTE entre DI1, DI2 y DGND](diagramas/esquema-s3w.png)

![Esquema del Riego en la Relay-6CH: la bomba en CH1, las zonas 1 a 5 en CH2-CH6 y los flotantes BAJO y CORTE en IO4 e IO5 del conector H1, con sus resistencias](diagramas/esquema-s3w6.png)
