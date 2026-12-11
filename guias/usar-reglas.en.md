[Español](usar-reglas.md) · **English**

# How do I set up a rule?

A rule has three parts: **When** an event happens, **If** its conditions hold, **Do** the actions.

## 1. What you will achieve

Set up a simple rule on your master and see it fire: it sends you a Telegram alert.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master with a Climate sensor added and Telegram set up | [See the temperature and get alerts](recorrido-clima-y-avisos.en.md) |
| 1 | The site simulator, to look at the form first: it saves the rule but does not fire it | [Simulator](../web/index.html) |

The rule runs on the master. You do not need to buy another node to try it.

## 3. Try it before buying

In the [simulator](../web/index.html) you can open Control → Rules and build the rule from §5 to see the form. The
simulator saves the rule but does not fire it: the test is done on your real master (§6).

## 4. Build it

- The rule needs no wiring. To add nodes and readings, follow [Building the master](armar-el-master.en.md) and that device's walkthrough.

## 5. Set it up on the master

In Control → Rules, tap **Add rule**:

1. **When:** «a sensor crosses a threshold». In **sensor**, your Climate sensor's temperature (for example
   `cp-clima-…/sht3x_44/temp`); «above»; in **value**, 1 °C less than the temperature Status shows; and in
   **sustained min**, 1. With 1 minute sustained it fires even if the temperature is already above; with 0 it waits for
   a crossing.
2. **If:** nothing. A condition is checked when the event happens; it does not trigger the rule by itself.
3. **Do:** «notify by Telegram», with the **message** `prueba de regla`.
4. Tap **Save changes**.

## 6. Check that it works

Within a minute `prueba de regla` arrives on Telegram. Then tap **Remove rule** and **Save changes**, or turn its
switch off (**Enable rule**). The master's history records sent actions and their cause.

## 7. If it does not work

- **It does not fire.** Check that the rule is enabled and that the event crosses the threshold for the stated minute.
- **It fires when you did not expect it.** Check **If**: every condition must hold when the event happens.
- **An output does not stay on after using Do.** An on/off action without a duration is one-off; the climate may claim it again.
- **The target stayed changed.** «change target» lasts until the phase changes, and then the saved one comes back;
  before that it does not go back on its own: set up another rule that puts it back, or change it by hand in Control → Climate.

## Keep reading

- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
