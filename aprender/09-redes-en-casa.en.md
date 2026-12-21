[Español](09-redes-en-casa.md) · **English**

# 09 · Home networks

No hardware needed: a Windows PC and access to your router's settings are enough. If you have already flashed a node,
the practice looks for it too.

## What it's for in Canopilot

- **Everything is local, no cloud.** The internet is used for the Telegram alerts and to check whether a node has a
  newer version ([Frequently asked questions](../FAQ.en.md)).
- **The nodes use the 2.4 GHz WiFi:** they cannot see the 5 GHz one ([Installing › Before you start](../guias/instalar.en.md#before-you-start)).
  The Power and Irrigation nodes with the Waveshare 8DI-8RO use WiFi or, if you prefer, a network cable
  ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)): the 2.4 GHz part applies to them only without
  a cable; the rest always does.
- **The master's web app lives at an IP:** `http://<master-ip>:8080/cp/` (on the ESP32-S3, without `:8080`). If the IP changes, the address changes, and
  the nodes, which ask the master for the time, look for it at `pool.ntp.org`
  ([PUESTA §0](../docs/PUESTA-EN-MARCHA.en.md#0-once-before-you-start)).
- **Flashing over WiFi (OTA) and opening a node's web page** go to its IP ([10 · Flashing and reading logs](10-grabar-y-logs.en.md)).

## Core theory

**The home network** is your router's network: whatever connects to it, over WiFi or by cable, can see each other.
The master, the nodes and your phone go on the same network, not on the guest one
([Installing §4](../guias/instalar.en.md#4-connect-the-sensor-and-add-it-on-the-master)).

**2.4 and 5 GHz.** A router can set up two WiFi networks, one on each band. The ESP32's radio is 2.4 GHz only
([Espressif](https://documentation.espressif.com/esp32_datasheet_en.pdf)): the 5 GHz one does not even show up in its
list. If your router has two networks, the nodes go on the 2.4 one.

**IP.** It is each device's address on the network: four numbers from 0 to 255 separated by dots. With the
`255.255.255.0` mask, the first three are your network's, the same on every device, and the last one is each
device's own. The router is the **gateway**, and its IP almost always ends in 1 ([Installing §2](../guias/instalar.en.md#2-install-the-master-on-the-pc)).

**DHCP.** It is what hands out the IPs: when a device connects, the router gives it a free one from its range, which
you can see in its DHCP section. The nodes and the master get theirs this way, and nothing guarantees the router will
always give them the same one.

**MAC.** It is the unique number of each device's network card: six pairs of letters and numbers, like
`A1-B2-C3-D4-E5-F6`. With it, the router knows who is who.

**IP reservation.** It tells the router: «for this MAC, always this IP».

- **The master needs it.** With the PC, as in [Installing §2](../guias/instalar.en.md#2-install-the-master-on-the-pc);
  if your router has no reservation, that same section says how to fix it in Windows. With the Pi or the ESP32-S3,
  its MAC and its IP are in the router's list of connected devices ([Assembling the master › Stage A](../guias/armar-el-master.en.md#stage-a--a-fixed-ip)).
- **A WiFi plug needs it too:** if its IP changes, the master loses it ([WiFi plugs §4](../guias/enchufes-wifi.en.md#4-put-it-on-your-wifi)).
- **A node, if you want.** The master finds it on its own by its name (mDNS) and, if the router gives it another IP,
  follows it: it does not treat it as new ([13 · The master's web app](13-web-del-master.en.md#core-theory)).
  Reserving it lets you flash it over OTA or open its web page always at the same address.

![The router hands out IPs and is the gateway; the master with a reserved IP, the nodes on 2.4 GHz WiFi, the 8DI-8RO Power node over WiFi or by cable and the phone, also on 5 GHz, on the same network; the guest network stays out](img/09-red-de-casa.en.svg)

## Where to see a node's IP

- **On the master:** **More → Devices**, on its card, **Edit device** › **Connection** (on a **New** one, **Details
  and connection** › **Connection**). It says `ESPHome · <IP>:80`.
- **On the router:** in the list of connected devices, with its MAC. If it shows names, the nodes are called `cp-`
  plus their type, like `cp-potencia`; the Climate sensor and the Irrigation node flashed from the browser also carry
  the end of their MAC, like `cp-clima-a1b2c3` ([ESPHome](https://esphome.io/components/esphome/)).
- **In the log**, when you flash it over USB ([10](10-grabar-y-logs.en.md#practice-flash-a-node-and-read-its-ip)).

## Practice: find your PC on the router

**You need:** a Windows PC connected to your network (better the master's) and the router's user and password,
usually on a label on the router. If you have a flashed node that is on, that too.

**Do this:**

1. On the PC, open PowerShell (Start → type `powershell`) and type `ipconfig /all`. In the block that has a «Default
   Gateway», write down the **Physical Address** (the MAC), the **IPv4 Address**, the **Subnet Mask** and the
   **Default Gateway**.
2. In the browser, open the gateway and sign in with the router's user and password.
3. Find the list of connected devices and, in it, your PC's MAC.
4. Find the DHCP section and write down the range it hands out.
5. If you have a node, find it in the same list and compare its IP with the one in **More → Devices**, on its card,
   **Edit device** › **Connection**.

**You should see:**

- **Step 1:** with the `255.255.255.0` mask, the IPv4 and the gateway start with the same three numbers.
- **Step 3:** next to that MAC, the same IPv4 that `ipconfig` gave.
- **Step 4:** if you never fixed its IP, the PC's falls inside that range.
- **Step 5:** the same IP on both sides.

To keep the master's from changing, reserve it: [Installing §2](../guias/instalar.en.md#2-install-the-master-on-the-pc).

## Common mistakes

- **A node on the 5 GHz one.** It cannot see it: it goes on the 2.4 GHz one.
- **The guest network.** The master and the nodes, on the same network.
- **Not reserving the master's IP.** When it changes, the web app opens at another address and the nodes look for the
  time outside ([PUESTA §0](../docs/PUESTA-EN-MARCHA.en.md#0-once-before-you-start)).
- **Reserving with the wrong MAC.** A PC's WiFi and cable each have their own: use the one from the block that has a
  gateway ([Installing §2](../guias/instalar.en.md#2-install-the-master-on-the-pc)).
- **Changing the master's PC without moving the reservation.** On the router, swap the reservation's MAC for the new
  PC's ([Move the master to another PC](../guias/mantener-el-master.en.md#move-the-master-to-another-pc)).
- **A mistyped WiFi password.** After 10 min, the node starts its own network, `cp-…`: connect from your phone and
  pick your WiFi ([Installing §3](../guias/instalar.en.md#3-flash-the-first-climate-sensor-node-from-the-browser)).
- **A node far from the router.** Its card in Devices says «signal … dBm (weak)» below −75 dBm; the 8DI-8RO over WiFi does not show it ([PINOUT](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)).

## Where to go next

- [Installing §2](../guias/instalar.en.md#2-install-the-master-on-the-pc): reserving the PC's IP, step by step.
- [Assembling the master › Stage A](../guias/armar-el-master.en.md#stage-a--a-fixed-ip): the fixed IP with the Pi or the
  ESP32-S3.
- [What happens if the power or WiFi goes out?](../guias/cortes-de-luz-y-wifi.en.md).
- [Getting in from outside home](../guias/entrar-desde-afuera.en.md): the master's web app away from home.
- [All lessons](README.en.md).
