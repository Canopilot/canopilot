[Español](cortes-de-luz-y-wifi.md) · **English**

# What happens if the power or WiFi goes out?

If the master becomes unavailable, Canopilot nodes with outputs repeat recent activity as a backup. Third-party devices stay as they were, except a pump or irrigation valve on a Shelly, which switch themselves off when the time the master sent runs out.

## 1. What you will achieve

Know what keeps working during an outage, what needs a clock, and how the master resumes control.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master and the nodes in your installation | [Nodes](../Nodos/README.en.md) |
| 1 | The master's recipe and local schedule | [Building the master](armar-el-master.en.md) |

After 3 minutes without the master, the backup repeats each output's on/off activity from the last 48 hours, grouped
into the factory 15-minute time slots: in each slot, what it did yesterday and the day before at that hour. A slot with
no complete history on those two days (a freshly flashed node, or one with less than a day on the master) leaves the
output off.

## 3. Try it before buying

In the [site simulator](../web/index.html), watch Status and the readings as the simulated room runs. The simulator does
not represent a real power or WiFi outage; read below for backup behavior.

## 4. Build it

- The master and each node have a guide: [Building the master](armar-el-master.en.md), [the panel](armar-el-tablero.en.md),
  [the Climate sensor](armar-el-clima.en.md), [Irrigation](armar-el-riego.en.md).

## 5. Set it up on the master

There is no emergency mode to enable. When the master is unavailable, nodes with outputs use the backup saved on the
node. While connected to the network they get synchronized time. If they restart without being able to synchronize,
they use the last saved real time plus their uptime since startup: this estimated clock is offset by the length of the outage.

## 6. Check that it works

- **Power and Irrigation:** they approximately repeat the on/off duty from the last 48 hours by time slot. A manual tap
  on the node lasts until the next time slot.
- **Lights:** the Power node finishes the current light period and then follows the schedule by itself, counting with
  its internal clock, until the master returns. If the Power node restarts without the master, the lights stay off.
- **CO₂:** the valve stays closed in backup because the node cannot tell whether lights and exhaust are safe. If the
  master goes down while the valve is open, the node closes it when the maximum pulse ends (30 s by default).
- **Climate sensor:** it measures on the node; without the master it cannot deliver readings to it. The Camera takes no photos
  without master requests; if it loses WiFi, it brings up its recovery access point.
- **Power returns without a network:** the lights stay off until the master returns. With estimated time, irrigation
  follows its profile; CO₂ stays closed and other outputs repeat their average duty. With no time at all, irrigation
  stays off.

When the master returns, it resumes control and the nodes stop repeating. If you use a PC as the master, automatic
startup after power returns depends on the PC's power-loss startup setting.

## 7. If it does not work

- **The PC master does not come back.** Check the PC firmware's startup-after-power-loss setting; the repo says it must be configured.
- **Scheduled actions do not resume.** Check that the master has valid time; the node's estimated time does not replace the master's clock.
- **The Camera does not appear.** Check its WiFi; if it is disconnected, its recovery access point lets you configure it again.

## Keep reading

- [Building the master](armar-el-master.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
