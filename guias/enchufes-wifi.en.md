[Español](enchufes-wifi.md) · **English**

# WiFi plugs: Shelly and Tasmota

A WiFi plug lets you add a humidifier, a fan or a small light without opening anything: it goes in the wall, the
device goes in the plug and the master turns it on and off. You do not need an electrician because there is nothing to
wire.

This guide is only about plugs. A DIN-rail or in-box Shelly is wired inside the panel: an electrician does that
([What to ask the electrician for](que-pedirle-al-electricista.en.md)). Before plugging in any big load:
[00 · Safety](../aprender/00-seguridad.en.md).

## 1. Which plug works

- **A second-generation or newer Shelly** (Gen2, Gen3). The master talks to it over RPC, the local API the Shelly
  serves over HTTP on your network. A first-generation Shelly (Gen1) does not work.
- **Tasmota.** With version 15.5 or newer you also need `SetOption128 1` (you will see it in "Put it on your WiFi").
- **Any other brand** is not added with this guide.

The master drives them directly over your WiFi, without going through the manufacturer's cloud.

## 2. What to plug in and what not to

Check the amps or watts printed on the plug: what you connect cannot go over them.

| Device | Does it go in a plug? | Why |
|---|---|---|
| Humidifier | Yes | **Humidifier** function. It has to start on its own when power reaches it (one with a power button will not turn on) and cut off by itself when it runs out of water. |
| Fan or exhaust fan | Yes | **Fan** and **Exhaust fan** functions. Its current has to fit what the plug can take. |
| Dehumidifier | Yes, if it starts on its own when power returns | It is a compressor: the master waits 3 min between turning it off and turning it on again ("Compressor protection", ticked from the factory). |
| Small light: an LED panel or a lamp that fits the plug | Yes | **Light** function. |
| Grow lamps that, added together, go over what the plug can take | No | They go on the Power node, with a contactor if needed ([Assembling the control panel](armar-el-tablero.en.md)). |
| Heater without its own thermostat or thermal cutoff | No | If the master goes down it stays as it was: if it was left on, nothing cuts it. With its own thermostat and thermal cutoff, and within what the plug can take, yes: the master asks you to tick "I confirm the heater is connected to …". |
| CO₂ valve | No | The function is not offered on a plug: the valve needs the pulse cap and the per-hour cap that the Power node carries ([How do I add CO₂ to my room?](recorrido-co2.en.md)). |
| Air conditioner | No | The "Air conditioner" function only goes on a device that drives it by IR ([How do I control the air conditioner in my room?](recorrido-aire.en.md)). |

## 3. What happens if the master or the WiFi goes down

- **The plug stays as it was:** if it was on it stays on and if it was off it stays off, until the master returns. The
  web says so when you review the outputs: "If the master goes down, the output stays as it is, with no Canopilot timeout."
- **It has no backup.** A Canopilot node carries on with what it did yesterday and the day before; a plug repeats nothing
  ([What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md)).
- **Exception: the irrigation pump and valve, with a time limit.** On a Shelly they turn themselves off when the cap the
  master sent with the ON runs out. On a Tasmota the master leaves that cap in its `PulseTime` (per the code; untested
  on a real device). A manual watering or a rule with no time limit carries no cap.
- **Do not use a Tasmota's `PulseTime` for anything else:** the master overwrites it every time it turns it on and leaves it
  at 0 if the output is not irrigation.
- **If the plug loses the WiFi,** the master cannot send it commands and after 5 min it raises, for example, "Enchufe 1 has no
  signal" ([Alerts](avisos.en.md)).
- **When the master returns,** it takes control again. If it finds the output on and nobody asking for it (for example,
  after a restart), it turns it off.

For a plug, choose only what does no harm on or off for hours.

## 4. Put it on your WiFi

1. **Plug it into the wall with nothing connected,** and leave it on the same WiFi as the master (not the guest one).
   - A new plug raises its own WiFi network. Connect from your phone and, on its page, enter your home WiFi: the
     plug's manual gives the network name and the address of its page.
   - While it has no WiFi saved, a Shelly leaves that network open only 15 min after it is powered on. If you miss
     it, unplug it and plug it back in.
   - A Tasmota has to come with that firmware: loading it onto a plug that does not have it is a Tasmota matter, not a Canopilot one.
2. **Note its IP:** it is in the router's list of connected devices. Ask the router to always give it the same one
   (IP reservation): if it changes, the master loses it.
3. **Tasmota 15.5 or newer only:** on the plug's page, in **Console**, type `SetOption128 1`. Without it, it does not
   accept commands.
4. **Check that it answers.** In your phone's browser, on the same WiFi:
   - Shelly: open `http://<IP>/rpc/Shelly.GetStatus`.
   - Tasmota: open `http://<IP>/cm?cmnd=Status%2011`.
   - **Good if:** it shows text with `"switch:0"` (Shelly) or with `"POWER"` (Tasmota).

## 5. Add it on the master

1. In **More → Devices**, a Shelly may show up by itself as **New** (the master looks for them over mDNS): tap it and
   continue at "Give it its function". A Tasmota does not announce itself: you add it by IP.
2. If it does not show up, open **Add device**:
   - **Type:** **Shelly** or **Tasmota**. ESPHome comes preselected.
   - **IP:** the plug's. **Port:** 80, already filled in.
   - **Name:** one to recognize it by, for example `humidificador1`. If you leave it empty, the master picks one.
   - Tap **Add**.
3. **Good if:** it says "Connected:" followed by the IP and the card appears with the **New** label.

## 6. Give it its function

1. Open the **New** card and tap **Configure outputs**.
2. Under "What do you use this device for?" tap **Plug or relay: light, extractor, dehumidifier…**
3. On **Output 1**, **Function**: pick the device's. A plug offers **Light**, **Dehumidifier**, **Humidifier**,
   **Heater**, **Exhaust fan**, **Fan** and **Other**; also "Manual and rules only" and "Nothing connected (stays
   off)". **Air conditioner** and **CO₂ valve** do not show up.
   - **Other** also asks for a name (required).
   - **Fan** turns on automatic ventilation when you save.
4. Tap **Review and save**. Check that each output says what you picked, and the line about the master being down.
   - On **Heater**, tick "I confirm the heater is connected to …".
5. Tap **Save outputs**. That adds the device: you do not need to tap **Add** first. If a climate already asks for that
   function, the device may turn on right away.
6. **To have it run by itself,** build its climate in Control with that function
   ([How do I control the humidity of my room?](recorrido-humedad.en.md), [How do I control the temperature?](recorrido-temperatura.en.md)).

## 7. Test it

With the device plugged into the plug:

1. On the card, tap **Test output · Humidifier** (it carries the name of the function you picked): it opens the output. Tap **ON**.
   **Good if:** the device turns on. Tap **OFF**: **good if** it turns off. Tap **AUTO** so the climate takes over again.
2. Tap **ON** again, and cut the master as in [What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md#2-check-that-it-works):
   wait 2 min. **Good if:** the device is still on.
3. Plug the master back in and, when its web opens, tap **AUTO** on the output.

## 8. If it does not work

- **"No response at …":** the plug has to be on and on the same WiFi as the master. On your phone, open the address in
  "Put it on your WiFi": if it does not open there either, the problem is the plug.
- **"something answers that is not a Shelly" (or a Tasmota):** the **Type** is wrong, or the Shelly is first generation.
- **A Tasmota does not respond:** check that you ran `SetOption128 1` (in "Put it on your WiFi"). The master's web also reminds you.
- **The plug has a password:** **Add device** has nowhere to put it (untested with a plug that has a password). Add it
  without a password; if you set one afterwards, enter it on its card, **Edit device → Connection**: **User**
  ("admin") and **Password**.
- **Its IP changed:** on its card, **Fix address**. It keeps the name and the functions.

## Keep reading

- [What happens if the power or WiFi goes out?](cortes-de-luz-y-wifi.en.md).
- [What Canopilot does not do](que-no-hace.en.md#when-the-master-is-missing).
- [What to buy and what to avoid](que-comprar.en.md#climate-equipment).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
