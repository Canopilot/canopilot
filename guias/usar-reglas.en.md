[Español](usar-reglas.md) · **English**

# How do I set up a rule?

A rule has three parts: **When** an event happens, **If** its conditions hold, **Do** the actions.

## 1. What you will achieve

Set up a simple rule and see the climate target change in the simulator.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The site simulator, with a sample room and readings | [Simulator](../web/index.html) |
| 1 | A sensor reading and a climate in the master's configuration | [Building the master](armar-el-master.en.md) |

The rule runs on the master. You do not need to buy another node to try it.

## 3. Try it before buying

In the [simulator](../web/index.html), open More → Control → Rules and add one:

1. **When:** every 1 minute.
2. **If:** sensor `clima/temp` is above 20 °C.
3. **Do:** change the temperature climate's target; set 26 °C for day and 20 °C for night.

Save and wait for the next minute: the sample room is above 20 °C, so the climate target changes. Check it in Control →
Climate. Lower the reading with **T −1 °C** until it is below 20 °C; at the next minute the **If** condition is false,
so the target no longer changes.

## 4. Build it

- The rule needs no wiring. To add nodes and readings, follow [Building the master](armar-el-master.en.md) and that device's walkthrough.

## 5. Set it up on the master

In More → Control → Rules, fill in **When**, **If** (optional) and **Do**, then save. A condition is checked when the
event happens; it does not trigger the rule by itself. Try configuration changes in the simulator first.

## 6. Check that it works

Repeat the test with the lights on and check the climate target. Then turn the lights off and check that the rule does
not change it. The master's history records sent actions and their cause.

## 7. If it does not work

- **It does not fire.** Check that the rule is enabled and that the event crosses the threshold for the stated minute.
- **It fires when you did not expect it.** Check **If**: every condition must hold when the event happens.
- **An output does not stay on after using Do.** An on/off action without a duration is one-off; the climate may claim it again.

## Keep reading

- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
