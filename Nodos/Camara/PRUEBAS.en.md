[Español](PRUEBAS.md) · **English**

# Camera tests

## Checks on the PC

Recipe on ESPHome **2026.11.3**. From the repo folder:

```bash
bash tools/validar_recetas.sh Nodos/Camara/camara.yaml
```

It validates `camara.yaml` with `esphome config`, without compiling: with the default board (`modelos/ai-thinker.yaml`)
and with each of the other files in [`modelos/`](modelos/). Expect one `ok` line per board and `recetas: 0 con fallas`.
The CI runs the same validation with every recipe.

It has not been compiled for any board.

## First test on a board

**Not tested** with a real camera. The minimum physical test:

1. Flash it over USB as in [Flashing](README.en.md#flashing) and write down the IP from the log.
2. `http://<IP>:8080/` returns a JPEG.
3. Power it as it will stay, through 5V and GND or over USB with a charger: it boots, connects and takes photos without
   dropping out.
4. Flash it with a wrong WiFi password: it brings up its own network.
5. On the master, add it with its IP and port 8080, and ask for a photo.

## Known limits

- The pins of each board come from the examples in the ESPHome documentation. The pin order in the AI-Thinker drawing
  comes from its published diagrams, and clones change it.
- No video, timelapse or card. The recipe uses neither the flash nor the LEDs.
- The ESP32-S3 master does not take cameras.
