[Español](README.md) · **English**

# PCA9554 with hot start

Copy of the three files of the component installed in `esphome/components/pca9554` in ESPHome 2026.8.2, with hot start added. The `pca9554` domain and namespace are kept; the local source points to this folder, which contains `pca9554/`.

In 8-bit mode, a CONFIG other than 0xFF means hot start: it adopts CONFIG and OUTPUT without writing registers during setup. On a cold start it preloads OUTPUT=0 while the pins are still inputs. A read error aborts without inferring a cold start. Writes through the mask keep the rest of the channels. A read error in setup is retried 3 times before it is marked as failed. A write error leaves a warning and keeps the previous cache: the next write retries the whole register (the recipe reconciles the CO2 valve every second). A `pin_mode` that fails in setup leaves that pin as an input until restart: the relay does not turn on (it fails toward off). This does not prove the physical state after an I2C error.

The recipe does not use the adopted state to keep the lamps: `cp_relay` preloads OFF in its setup and boot runs `lamparas.turn_off()`, on cold and on hot start. After an OTA or a restart they stay off and come back staggered when the master asks for them; `lamparas_guardada` never enables an ON.

The criterion does not distinguish an expander previously configured by other firmware from a real restart. It also keeps no state if the TCA loses power. Pending: compile ESPHome and measure transients during a cold start, RST and OTA.
