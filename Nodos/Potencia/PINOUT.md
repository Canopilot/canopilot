**Español** · [English](PINOUT.en.md)

# Nodo Potencia — pinout y conexiones

El grupo «Lámparas» son cuatro en el ESP32-WROOM-32 (CH1-CH4) y dos en las Waveshare (CH1 y CH2; CH3 y CH4 se suman en la configuración). Para otra función, desmarcá **Salida N en Lámparas** antes de usar el canal individual; CO₂ lo retira automáticamente del grupo. En S3, CH1-CH8 son bits 0-7 del PCA9554. Al arrancar se restaura el contacto antes de habilitar los pines y se precarga OFF lógico; «Lámparas» queda apagada hasta que el master la pide, y entonces vuelve escalonada. El firmware no sostiene el pin durante reset; sin alimentación del relé, las cargas NC quedan conectadas. Las lámparas, mejor por un contactor o un SSR que prende su canal; directo al relé, sólo si el pico de arranque (inrush) de sus drivers entra ([16 · Cargas grandes](https://canopilot.com/aprender/16-cargas-grandes-contactor.html)). Ver [README](README.md#salidas-configurables).


Placa: devkit ESP32-WROOM-32 de 38 o 30 pines; el dibujo es el de 30 (tipo DOIT DevKit V1). **El orden de los pines cambia entre clones:
guiate por la serigrafía de tu placa, no por el dibujo.**

```text
                      antena
                ┌──────────────────┐
             EN ┤                  ├── D23  → CH7
        VP (36) ┤                  ├── D22  → CH6
        VN (39) ┤                  ├── TX0
            D34 ┤                  ├── RX0
   puerta → D35 ┤                  ├── D21  → CH5
  dim PWM ← D32 ┤                  ├── D19  → IN4  lámpara 4 (CH4)
     CH10 ← D33 ┤                  ├── D18  → IN3  lámpara 3 (CH3)
      CH8 ← D25 ┤     ESP32        ├── D5
                ┤    WROOM-32      ├── TX2 (17) → IN2  lámpara 2 (CH2)
     CH12 ← D27 ┤                  ├── RX2 (16) → IN1  lámpara 1 (CH1)
            D14 ┤                  ├── D4   → CH11
            D12 ┤                  ├── D2
      CH9 ← D13 ┤                  ├── D15
            GND ┤                  ├── GND
      5 V → VIN ┤                  ├── 3V3  → VCC de los módulos de relés, pull-up de la puerta
                └───────┬──┬───────┘
                         USB
```

![Esquema de la Potencia: 12 GPIO a los módulos de 8 y 4 relés; VCC a 3V3 y JD-VCC a +5 V](diagramas/esquema-reles.png)

![Esquema del dim y la puerta: GPIO32 a un 2N2222 que lleva DIM a masa; GPIO35 con 1 kΩ a 3V3 y el switch de microondas a GND](diagramas/esquema-dim-puerta.png)

Con el módulo de 4 y el de 8, el de 4 lleva CH1-CH4 y el de 8, CH5-CH12 (tablas de abajo; el dibujo marca el IN sólo de las lámparas, que es IN1-IN4 en cualquier caso); todos los canales tienen Función configurable. Libres de strap (0, 2, 5, 12,
15) y de flash (6-11). GPIO16/17 sirven en WROOM-32; en un WROVER son de la PSRAM. Quedan libres GPIO14 (oscila al
arrancar: no para un relé) y las entradas puras 34, 36 y 39. La puerta va en GPIO35, que es sólo entrada y no tiene
pull-up interno: el 1 kΩ a 3V3 es obligatorio.

## Alimentación

| Desde | A | Nota |
|---|---|---|
| +5 V y GND de la fuente | VIN y GND | la Potencia lleva las bobinas: ~1 A con los 12 relés prendidos |
| — | VIN–GND | 1000 µF en el nodo |

Para grabar por USB, desconectar la fuente de 5 V del nodo.

**Consejo:** para los puentes y las conexiones cortas (sensores y eso) sirven los hilos sueltos de un cable UTP: son
rígidos y se sueldan fácil. Se cortan al largo justo y, al acercarles el soldador con estaño, la cubierta se retrae
sola: no hace falta pelarlos. Usar sólo los hilos que hacen falta: para llevar 5 V y GND a un sensor alcanzan dos.

## Módulo de 8 relés (disparo en bajo)

El canal (CH) fija el GPIO; lo que cambia es en qué módulo y en qué IN lo conectás. **Con los dos módulos (8 + 4):** el de 4 lleva las lámparas (CH1-CH4) y el de 8, CH5-CH12. **Con un solo módulo:** el de 8 va en CH1-CH8 y el de 4 solo, en CH1-CH4. Si empezás con uno de 8 y después sumás el de 4, los cables del de 8 se corren a CH5-CH12.

| Módulo de 8 | Con el de 4 (CH5-CH12) | Solo (CH1-CH8) |
|---|---|---|
| IN1 | GPIO21 (CH5) | GPIO16 (CH1) |
| IN2 | GPIO22 (CH6) | GPIO17 (CH2) |
| IN3 | GPIO23 (CH7) | GPIO18 (CH3) |
| IN4 | GPIO25 (CH8) | GPIO19 (CH4) |
| IN5 | GPIO13 (CH9) | GPIO21 (CH5) |
| IN6 | GPIO33 (CH10) | GPIO22 (CH6) |
| IN7 | GPIO4 (CH11) | GPIO23 (CH7) |
| IN8 | GPIO27 (CH12) | GPIO25 (CH8) |

| Módulo | ESP32 / fuente |
|---|---|
| VCC (tira de IN) | 3V3 |
| GND (tira de IN) | GND |
| JD-VCC | +5 V de la fuente (**jumper JD-VCC sacado**) |
| GND junto a JD-VCC | GND de la fuente |

Sin el jumper, el alto de 3,3 V suelta el relé de verdad. Si el módulo dispara en alto (PUESTA-EN-MARCHA 1.0b),
`reles_invertidos: "false"` en la receta.

Bornes de carga (220 V, con las térmicas bajas): el mapa canal–GPIO es fijo; la Función de la carga es configurable. **Salida N NC** debe coincidir con COM–NA (destildado) o COM–NC (tildado). Qué hace cada CH y si va en NA o NC se elige en el master al agregar el equipo. Si tenés la alarma independiente de CO₂ (recomendada), su contacto va en serie con la válvula, en su puerto; sin alarma, el puerto va directo a la válvula.

## Módulo de 4 relés (disparo en bajo)

Mismo tipo y mismo cableado que el de 8, y siempre en CH1-CH4 (las lámparas): IN1 a GPIO16, IN2 a GPIO17, IN3 a GPIO18, IN4 a GPIO19, VCC a 3V3, JD-VCC a
los +5 V de la fuente con el jumper sacado. Va solo o junto al de 8 (que entonces se corre a CH5-CH12). Bornes: CH1-CH4 COM–NA. Con los 12 relés prendidos las bobinas suman ~1 A: la fuente tiene que darlos con
margen.

## Dim por PWM (2N2222)

Alternativa: módulo MOSFET doble «15 A 400 W» (2× D4184), que hace lo mismo y sirve si aparece: los MOSO
absorben como mucho 6,4 mA con los 16 drivers y abren con hasta 10,3 V, de sobra para un NPN chico.

| 2N2222 | Va a |
|---|---|
| base | 1 kΩ → GPIO32; 10 kΩ de base a emisor (cortado mientras arranca el ESP32) |
| colector | `DIM+` de los drivers MOSO |
| emisor | `DIM−` de los drivers MOSO y GND del ESP32 |

Transistor saturado = DIM a masa = luces en el mínimo; la polaridad es la misma que con el módulo, la receta no
cambia. Saturado con ~2,6 mA de base cae ~0,1 V (MOSO lee «bajo» debajo de 0,3 V). El DIM es baja tensión pero en la
bornera queda al lado de 220 V: sin pelos sueltos. *(Sin probar en banco: PUESTA-EN-MARCHA 1.7b.)*

## Puerta (switch de microondas)

| Switch | Va a |
|---|---|
| COM | GND del ESP32 |
| NO (cierra con el émbolo apretado) | GPIO35 |
| — | 1 kΩ de GPIO35 a 3V3, en la caja del nodo: **obligatorio** (GPIO35 no tiene pull-up interno) |
| — | opcional: 100 nF de GPIO35 a GND |

Por qué NO, por qué 1 kΩ y cómo montarlo: [README.md](README.md#la-puerta-switch-de-microondas).

## Otras placas

- **DevKitC de 38 pines:** el mismo firmware y la misma receta (`potencia.yaml`); sólo cambia dónde está cada pin en la placa.
- **ESP32-C3 SuperMini:** no entra. Usa 14 GPIO y al C3 le quedan 10 sin strap ni USB. Para una placa
  más nueva, las Waveshare de abajo.

## Placas Waveshare

Traen relés (COM/NO/NC, 10 A) y fuente de 7 a 36 V por bornera: no llevan módulo de relés ni la fuente de 5 V del tablero.
El dim usa el mismo transistor que en el WROOM ([esquema](diagramas/esquema-dim-puerta.png)); sólo cambia el GPIO.

| | ESP32-S3-ETH-8DI-8RO (o ESP32-S3-POE-ETH-8DI-8RO) | ESP32-S3-Relay-6CH |
|---|---|---|
| Receta | `potencia-s3.yaml` | `potencia-s3-6ch.yaml` |
| Red | WiFi, con su antena, o cable de red (W5500) | WiFi, con su antena |
| Relés | CH1-CH8 | CH1-CH6 |
| Lámparas | CH1 y CH2 (CH3 y CH4 se suman en la configuración) | CH1 y CH2 (CH3 y CH4 se suman en la configuración) |
| Puerta (switch NO) | entre **DI1** y **DGND**, sin resistencia | entre **GPIO4** del conector H1 y GND; pull-up interno (1 kΩ a 3V3 si el cable es largo) |
| Dim (base del transistor) | **GPIO1**, pin 23 del conector 2×14 | **GPIO5** del conector H1 |
| GND del dim | GND del conector 2×14 | GND del conector H1 |

- 8DI-8RO, red: va por WiFi o, si querés, por cable de red. Por WiFi, la antena es obligatoria: enroscala en el conector SMA antes de encenderla; el módulo ESP32-S3-WROOM-1U no trae antena propia. Con el cable puesto la WiFi se apaga, así que se carga con el cable de red desenchufado. Por WiFi no se ve la señal en Equipos.
- Relay-6CH, red: enroscá la antena en el conector SMA antes de encenderla: el módulo ESP32-S3-WROOM-1U no trae antena propia.
- 8DI-8RO: las entradas DI1-DI8 están aisladas por optoacoplador y aceptan contacto seco o 5-36 V; la placa
  lee **cerrado** con el contacto cerrado. Antes de dejarla, probarlo: con la puerta cerrada,
  el estado «Puerta» de la web del nodo tiene que decir cerrada, y abierta al abrirla.
- 8DI-8RO: GPIO2 y GPIO21 quedan libres en el conector para otro dim; 45, 47 y 48 son de la tarjeta TF.
- Relay-6CH: no usar GPIO21 (buzzer) ni GPIO38 (LED).

![Esquema de la Potencia en la 8DI-8RO: lámparas en CH1 y CH2, dim desde GPIO1 con un 2N2222 y switch de la puerta entre DI1 y DGND](diagramas/esquema-s3w.png)

![Esquema de la Potencia en la Relay-6CH: lámparas en CH1 y CH2, dim desde IO5 del conector H1 con un 2N2222 y switch de la puerta entre IO4 y GND](diagramas/esquema-s3w6.png)
