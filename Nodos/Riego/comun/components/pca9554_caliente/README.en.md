[Español](README.md) · **English**

# PCA9554 with hot start

Copy of the three files of the component installed in `esphome/components/pca9554` in ESPHome 2026.8.2, with hot start added; compared with 2026.11.3, it compiles and is still needed. The `pca9554` domain and namespace are kept; the local source points to this folder, which contains `pca9554/`.

In 8-bit mode, a CONFIG other than 0xFF means hot start: it adopts CONFIG and OUTPUT without writing registers during setup. On a cold start it preloads OUTPUT=0 while the pins are still inputs. A read error never infers a cold start. Writes through the mask keep the rest of the channels. If CONFIG or OUTPUT cannot be read in 3 attempts during setup, nothing is written and every write returns unconfirmed; it is retried once per second and, when the chip answers, its state is adopted and the pending OFF goes out. INPUT decides nothing: it says nothing about the relays. A write error leaves a warning and keeps the previous cache, but the relay may have changed anyway: the next write, from any channel, sends the whole register with the last value asked for each one, even if it matches the cache, and `cp_relay` rewrites every second the output that was left unconfirmed. A `pin_mode` that fails leaves that pin as an input until the next write from the recipe, which repeats it. This does not prove the physical state after an I²C error.

The recipe does not use the adopted state to keep the lamps: `cp_relay` preloads OFF in its setup and boot runs `lamparas.turn_off()`, on cold and on hot start. After an OTA or a restart they stay off and come back staggered when the master asks for them; `lamparas_guardada` never enables an ON.

The criterion does not distinguish an expander previously configured by other firmware from a real restart. It also keeps no state if the TCA loses power. Pending: compile ESPHome and measure transients during a cold start, RST and OTA.
