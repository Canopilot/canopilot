[Español](recorrido-camara.md) · **English**

# How do I see the room with a camera?

The Camera provides a JPEG photo when you request one from the master's web app or on the schedule you set. It does not
stream video or save a time-lapse.

## 1. What you will achieve

See a live photo of the room and schedule up to 48 photos a day.

**You need the master on a PC or Raspberry Pi.** The Camera route remains available on ESP32 to explain that this master cannot capture photos; it does not offer an add form it cannot execute.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master on an always-on Windows PC or Raspberry Pi | [Boards](que-comprar.en.md#boards) |
| 1 | A camera board from the Camera table; with the AI-Thinker, also the ESP32-CAM-MB base | [Camera](que-comprar.en.md#camera) |
| 1 | 1000 µF capacitor, 10 V or more, at the node's input | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Two-conductor copper cable, 0.5 mm² per conductor, up to 10 m | [Power supplies](que-comprar.en.md#power-supplies) |
| 1 | A box for the room, with the lens clear | [Boxes](que-comprar.en.md#boxes) |

**What gets forgotten**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | Central 5 V, 5 A power supply, adjustable to 5.1-5.2 V | [Power supplies](que-comprar.en.md#power-supplies) |
| — | Wago 221 type lever connectors, to join the power supply wires | [Power supplies](que-comprar.en.md#power-supplies) |

The Camera has no `cp_node`: the master requests photos over WiFi.

## 3. Try it before buying

The [site simulator](../web/index.html) has no cameras: this recipe is tried on your real master, with the Camera
plugged in (§6).

## 4. Build it

- The board, power supply, height and adding it to the master: [Building the Camera](armar-la-camara.en.md).
- The Camera is not flashed from the browser: it goes with ESPHome ([No browser](instalar.en.md#no-browser-flashing-with-esphome)).
- To frame the room, see [Where each sensor goes › Camera](donde-va-cada-sensor.en.md#camera).

## 5. Set it up on the master

1. In More → Operate → Camera → **Add camera**, type the **Name** and, in **IP or network name**, your Camera's IP
   followed by `:8080`. Without a port, it uses 8080.
2. Tap **Add camera**: before saving, it checks that this address returns a JPEG photo over HTTP. If it times out or it
   is not JPEG, correct the address and tap it again. A settings page, a video or RTSP will not work; if you paste a
   URL, only the IP and the port are used.
3. To choose how many photos it takes on its own per day, open **Configure** on the card, change **Photos per day
   (0-48)** (4 from the factory) and tap **Save**. Scheduled photos are taken during daylight hours and show up in the
   gallery.

«Live» is a photo that refreshes every few seconds (**Live interval**, in **Configure**), not video. **Take photo**
requests a photo and saves it.

## 6. Check that it works

Tap **Take photo** and check that you can see the room. Then choose a photo frequency and check that the card shows the
schedule. The real board has not yet been tested with this recipe.

## 7. If it does not work

- **The card says offline.** Check that the Camera and master are on the same WiFi and that the IP and port belong to the node.
- **The test receives no JPEG or times out.** Open the snapshot endpoint, not the settings page. Check that the PC master can reach it and retry before adding.
- **The master says Camera is unavailable.** The ESP32 master does not implement photo transport; use the PC master for this feature.
- **No new photo appears.** The board only takes a photo when the master requests one; there is no video or time-lapse.
- **The Camera has no WiFi.** It brings up its own recovery network, with the `fallback_password` key from `secrets.yaml`, but that
  network has no page to enter the WiFi (the recipe does not include the captive portal). Fix `wifi_ssid` and `wifi_password` in
  `secrets.yaml` and flash it again over USB ([Installing › No-browser flashing](instalar.en.md#no-browser-flashing-with-esphome)).

## Keep reading

- [Building the Camera](armar-la-camara.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
