[Español](cortes-de-luz-y-wifi.md) · **English**

# What happens if the power or WiFi goes out?

If the master becomes unavailable, Canopilot nodes with outputs repeat recent activity as a backup, except the
lights, CO₂ and heaters. Third-party devices stay as they were, except a pump or irrigation valve on a Shelly or a Tasmota,
which switch themselves off when the limit the master sent with the ON runs out
([WiFi plugs](enchufes-wifi.en.md#3-what-happens-if-the-master-or-the-wifi-goes-down)). There is nothing to turn on:
it comes that way.

## 1. What each thing does

![Without the master, Power and Irrigation repeat yesterday and the day before, the lights keep their schedule, the CO₂ valve closes, the Climate sensor measures without delivering, the Camera brings up its recovery network and the WiFi plug stays as it was](img/sin-master.en.svg)

- **Power and Irrigation:** after 3 minutes without the master, they repeat each output's on/off from the last 48
  hours, in 15-minute time slots: in each slot, what it did yesterday and the day before at that time. From the third
  day without the master they repeat the last recorded day, with no limit of days. If the master returns for a few
  minutes and goes down again, that partial slot does not erase what was recorded. A slot with nothing recorded (a
  freshly flashed node, or one with less than a day on the master) leaves the output off. A manual tap on the node
  lasts until the next time slot.
- **Lights:** the Power node finishes the current light period and then follows the schedule by itself, counting with
  its internal clock, until the master returns. If the Power node restarts without the master, the lights stay off.
  If you turn «Lámparas» (Lamps) off on the node's web page during light hours, it stays off until the master returns
  or you turn it on there. When it returns, check Status: if the outage was all in daytime, the master does not turn it
  on by itself. If it warns that the light is in maintenance, press “Resume power”; if after 10 min it warns that it has
  not turned on, turn it on from the node's web page.
- **Heater:** it stays off. Only if that output has the Heater Function on the master, and from the first heartbeat with
  both the master and the node updated: until then it is repeated like the others.
- **CO₂:** the valve stays closed in backup because the node cannot tell whether lights and exhaust are safe. If the
  master goes down while the valve is open, the node closes it when the maximum pulse ends (30 s by default).
- **Climate sensor:** it keeps measuring, but without the master it cannot deliver the readings to it. The Camera
  takes no photos without master requests; if it loses WiFi, it brings up its recovery access point.
- **Power returns without a network:** the node goes on with the time it estimates (the last one saved plus how long
  it has been on), off by as long as the outage lasted. The lights stay off until the master returns. Irrigation
  follows its profile; CO₂ stays closed and the other outputs repeat their average duty. With no time at all,
  irrigation stays off.

When the master returns, it resumes control and the nodes stop repeating.

## 2. Check that it works

With a Climate sensor running and the master on for at least 10 minutes:

1. Write down the Climate sensor's IP: **More → Devices**, on its card, **Connection**.
2. Unplug the master PC from the wall. On a laptop, which keeps going on its battery: shut it down with Start → Shut
   down and unplug it.
3. Wait 5 minutes. On your phone, on the home WiFi, open `http://<climate-sensor-ip>/`. **Good if:** the Climate
   sensor's web opens and still shows temperature and humidity.
4. Plug the PC back in without touching anything else. **Good if:** it turns on by itself and, after 2 minutes, the
   master's web opens at the same address and Status comes back with readings.

## 3. If it does not work

- **The PC did not turn on by itself.** Enter the BIOS: as it starts, press F2, F10 or Del several times (it depends
  on the brand). Look for the option to turn on when power returns, «Restore on AC power loss» or similar, and set it
  to **Power On**. If your PC doesn't have it (many laptops don't), after an outage that drains the battery the master
  doesn't come back until you turn it on yourself.
- **Scheduled actions do not resume.** Check whether the master's web says «Clock not set»: without internet, it takes
  the time from your phone when you open the web. The node's estimated time does not replace the master's clock.
  Without a clock, an on light completes its slot according to elapsed time and stays off until the clock returns;
  time rules and scheduled phase changes stay paused.
- **The Camera does not appear.** Check its WiFi. Its recovery access point has no page to enter another network: if
  the WiFi changed, reflash it over USB ([Camera](../Nodos/Camara/README.en.md#what-happens-on-failure)).

## Keep reading

- [Assembling the master](armar-el-master.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
