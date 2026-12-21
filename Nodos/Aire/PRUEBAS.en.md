[Español](PRUEBAS.md) · **English**

# Air node tests

## Checks on the PC

Firmware on ESPHome **2026.11.3**. From the repo folder, in PowerShell:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/compile_all.ps1 Nodos/Aire/aire.yaml Nodos/Aire/aire-c3.yaml
powershell -NoProfile -ExecutionPolicy Bypass -File test/aire-outlet-recipe.ps1
```

The first one compiles the devkit and the C3; the second checks that the optional DS18B20 is detected at boot, on
GPIO26, with no made-up reading and without stepping on the IR's GPIO25. The master regression (`tools/test.sh`) adds
the `test/test_aire_*.cpp` tests. The factory binary of each board is compiled by `tools/fabrica.py`.

None of these tests sends IR to a unit: they do not tell whether a protocol works for your split.

## First test on a board

Tested on a board: one real split, with its protocol. The rest is **not measured**: the other candidates in the
catalog, the C3 and the factory binary flashed from the site. The minimum physical test, in the order of
[Assembling the Air node](https://canopilot.com/guias/armar-el-aire.en.html):

1. Flash the node alone, with no LED or sensor. On the master, **More → Devices** shows `cp-aire` as **New**, with its
   IP, and `http://<IP>/` shows **Prender**, **Apagar** and **Buscar**.
2. With the node off, build the LED and the transistor following the [PINOUT](PINOUT.en.md#ir-led-with-transistor-factory).
   Powered and idle, the multimeter in DC across the 100 Ω resistor reads close to **0 V**.
3. Aim the LED at the phone camera and tap **Buscar**: one flash every 8 s. Tap **Cancelar**.
4. With the DS18B20, «Salida del aire» updates every 30 s. With the DATA wire off and restarted, it has no data.
5. With the LED 1-3 cm from the receiver window, pick the [protocol](README.en.md#protocol) or search for it, and try
   **Prender**, **Apagar**, **Mínima** and **Máxima** watching the unit's display.
6. Add it to the master and check that it works, as in
   [Control the air conditioner](https://canopilot.com/guias/recorrido-aire.en.html).
7. With the C3, the same with `aire-c3.yaml`: IR on GPIO4 and the DS18B20 on GPIO5.

## Known limits

- The node sends commands without confirming they arrive: `switch/Aire` is the last command sent, not the state of the
  unit. The original remote can leave it out of step.
- A brand name does not guarantee a protocol: of the 82 candidates, only the one for the author's split was tested.
- The master handles a single air conditioner.
