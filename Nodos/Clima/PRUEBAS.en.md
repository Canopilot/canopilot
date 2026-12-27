[Español](PRUEBAS.md) · **English**

# Climate sensor tests

## PC verification

Firmware on ESPHome **2026.11.3**, `esp32dev`, ESP-IDF. The local evidence is in `.build/clima/` and does not include a physical test.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 validar
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\clima.ps1 compilar
powershell -NoProfile -ExecutionPolicy Bypass -File Nodos\Clima\tests\probar.ps1
```

The last command requires g++ (MinGW) on the PATH, or passing `-Cxx` with another path. It expects `failed=0` on every line: `CLIMA_PROBE`, `CO2_PROBE`, `CO2_CALIB`, `CO2_ALARM`, `RIEL_5V` and `CLIMA_CODEGEN`.

The 48 protocol and presence checks cover empty connectors, ACK without identity, SHT3x/SHT4x by protocol and CRC (including an SHT3x that also answers the SHT4x serial-number command), an SHT45 + SHT30 + BH1750 combination, BME280 versus BMP280, BH1750 in darkness, HT21 and CRC, calibrated/busy AHT, foreign addresses, DHT11 and DHT22 with the same reading in their respective formats, negative temperature, bad checksum, stuck line, and recovery/expiry including the `millis()` overflow.

The check of the generated C++ code confirms that only WiFi and the 5 V rail are registered from the outset, there is capacity for the 36 optional channels, each one has a presence filter, and both BH1750 and the chosen pins are included. It is a check of the generation, not a simulation of the sensors' electrical behavior.

Master regression:

```powershell
Set-Location '<carpeta del repo>'
& '<ruta a bash.exe de Git for Windows>' tools/test.sh
```

The `adaptive clima` tests (`test/test_adaptive_clima.cpp`) cover simultaneous sensors, onboarding of a single board, new sensors, failure/recovery, units inferred when SSE does not provide them, respect for manual links and collisions, a bounded catalog, and persistence after the master restarts. The full regression and every recipe, the Climate sensor one included, have to pass without failures.

Compilation produces `firmware.factory.bin` and `firmware.ota.bin` under `.build/esphome/clima/build/cp-clima/build/`. `clima.ps1` checks that they are new and not empty, stores sizes/hashes, and verifies source changes before allowing the flash. The binaries contain the installation's keys: they are private. The repository contains sources, not these binaries.

## First test on a board

Confirmed on the board: detection of SHT31 at 0x44, SHT30 at 0x45 and BH1750 at 0x5C (step 5 with those sensors), onboarding with I²C sensors (step 6), and the OTA update with the same binary (step 9): the serial log shows `Update complete`, a software restart, and the three sensors detected again. Also the DHT readings through the BSS138. The rest is still **pending**. This is the minimum physical test before repeating the node:

1. With no power applied, check the ESP32-WROOM-32 board pinout and assemble according to [PINOUT](PINOUT.en.md). Do not include other nodes' loads. Flash over USB with the external power supply disconnected.
2. With the single firmware image, start with no sensors: WiFi and the web page must respond; there must be no fictitious temperature/humidity/light entities or failed optional drivers.
3. Power off and connect an SHT30 at 0x45 + a DHT22 on GPIO4 through the BSS138, with VCC at 5 V. Power on: two independent pairs must appear. Measure DATA on the ESP32 side: a high level of 3.3 V, never 5 V.
4. Replace it with a DHT11 and test each port, without recompiling. With a DHT11 the first reading may take two cycles while it tries the right start pulse. Test the other catalog models that are actually purchased; there is still no validation of each commercial module.
5. Add an SHT45 at 0x44 and a BH1750 at 0x23, restart without recompiling and check that they are added. Cover the BH1750: zero or very low light is a valid reading, not an absence of the sensor.
6. Onboard it once in Canopilot. Keep the `/events` stream open from before the first DHT reading: verify that the new entity arrives and is incorporated without reconnecting or manually assigning each signal. Confirm that the node web page also shows it; reload it if the page was open before detection.
7. Interrupt a sensor that was already publishing while the node stays powered: after 15 s I²C (30 s for the BMP280) / 30 s DHT (plus up to 1 s of the check) it has no data, without losing the rest. Restore it and check recovery. If the controller ended up in failure during its own startup, restart the node.
8. Restart without one of the known sensors: the node skips that entity; the master keeps the link and its previous reading expires after 180 s. Restart the master and verify that it keeps the automatic links.
9. Test power-up from the 5 V supply and from a phone charger, voltage drop with WiFi active, WiFi reconnection, the rescue AP, and an OTA update with the same binary. Only then repeat the assembly on the other Climate sensor units.

## Known limitations

- The real readings verified on the bench are those of SHT31, SHT30, BH1750 and the DHTs through the BSS138.
- The skip of the setup for absent drivers relies on ESPHome 2026.11.3 code: `disable_loop()` moves to `COMPONENT_STATE_LOOP_DONE`, and `Component::call()` only invokes setup in `COMPONENT_STATE_CONSTRUCTION`. Confirmed on the board: absent drivers do not run their setup. The configuration dump still lists the disabled SHT4x with `Get serial number failed`, and that is not a failure.
- Deferred registration reserves capacity in `CORE` and adds the entity with `App.register_sensor()` when its first reading arrives. The SSE in this version uses names with `/` that the master already parses. This delivery includes tests of the parser/gateway, but arrival with the stream open requires test 6.
- The master keeps its persistent links as the expected inventory. No other NVS inventory or erase button was added to the node. A loss since startup is reflected by the master's expiry, not by a new fictitious entity.
- Names and hostname are those of this version. The migration is explicit in the README; automatic compatibility of old links is not promised.
- This component only tests the **Climate sensor** ports, which have no relays or loads; the buzzer is its only output. Do not install it in the Power/Irrigation nodes to “detect everything”: their GPIOs have a different function. RS485 is not part of this code.
- The C3 SuperMini (`clima-c3.yaml`) was ruled out in the reference installation because of its antenna: in the same spot it got −62 dBm against −33 dBm for a PCB antenna ([HARDWARE §1](comun/docs/HARDWARE.en.md)).
- The I²C measurement drivers are ESPHome's. The probe validates protocol/CRC where available, but it is not claimed that all those drivers validate CRC on every reading, nor that they tell apart the manufacturer of each clone.
