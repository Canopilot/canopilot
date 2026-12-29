[Español](usar-reglas.md) · **English**

# How do I set up a rule?

A rule has three parts: **When** an event happens, **If** its conditions hold, **Do** the actions.

## 1. What you will achieve

Set up two rules on your master and see them fire: one sends you a Telegram alert; the other turns an output on for a
few minutes, only if a condition holds.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master with a Climate sensor added and Telegram set up | [See the temperature and get alerts](recorrido-clima-y-avisos.en.md) |
| 1 | For the second rule, an output added on the master; in the example, an exhaust fan | [How do I control the temperature?](recorrido-temperatura.en.md) |
| 1 | The site simulator, to look at the form first: it saves the rule but does not fire it | [Simulator](../web/index.html) |

The rule runs on the master. You do not need to buy another node to try it.

## 3. Try it before buying

In the [simulator](../web/index.html) you can open Control → Rules and build the rules from §5 to see the form. The
simulator saves the rule but does not fire it: the test is done on your real master (§6).

## 4. Build it

- The rule needs no wiring. To add nodes and readings, see [Devices](usar-el-master.en.md#devices) and that device's walkthrough.

## 5. Set it up on the master

### First rule: an alert

In Control → Rules, tap **Add rule**:

1. **When:** «a sensor crosses a threshold». In **sensor**, your Climate sensor's temperature (for example
   `clima1/sht3x_44/temp`); «above»; in **value**, 1 °C less than the temperature Status shows; and in
   **sustained min**, 1. With 1 minute sustained it fires even if the temperature is already above; with 0 it waits for
   a crossing.
2. **If:** nothing. A condition is checked when the event happens; it does not trigger the rule by itself.
3. **Do:** «notify by Telegram», with the **message** `prueba de regla`.
4. Tap **Save changes**.

### Second rule: a condition and an output with a duration

Ventilate with the exhaust fan when the lights go off, only if the humidity stayed high. First you test it with a time
a few minutes away; then you switch to the light event.

1. **Name:** tap **Add rule** and give it a name, for example `Ventilate at lights-off`. It is the one you will see in
   Status.
2. **When:** «at a time», with the room's **time** (the one shown at the top of the screen) plus 2 minutes.
3. **If:** tap **Add condition** and choose «a sensor». In **sensor**, your Climate sensor's humidity (for example
   `clima1/sht3x_44/rh`); «above»; and in **value**, 5 % less than the humidity Status shows, so that it holds.
4. **Do:** change the action to «turn on/off». In **device**, your exhaust fan; «turn on»; and in **for min**, 2.
5. Tap **Save changes**.

Once you have tested it (§6), set it up for real use:

1. **When:** change it to «light event», with **lights** «off» and 0 in **minutes before (−) or after (+)**.
2. **If:** the humidity **value** from which you want to ventilate, for example 60.
3. **Do:** the ventilation minutes in **for min**, for example 15.
4. Tap **Save changes**.

With minutes, the rule drives that output for that time and then whoever was driving it takes over again. With 0
(«one-off») it is a single command: if a climate drives that output, the climate keeps driving it.

### Another example: the air conditioner fan by light

With an air conditioner added, **Do** offers «change a setting». It takes two rules: «light event», «on», with **value**
`MID`; and «off», with `LOW`. It does not turn the air conditioner on or off.

## 6. Check that it works

- **First rule:** within a minute `prueba de regla` arrives on Telegram. Then tap **Remove rule** and **Save changes**,
  or turn its switch off (**Enable rule**).
- **Second rule:** at the time you set, the exhaust fan turns on. In Status, its row says who is driving it:
  «Rule «Ventilate at lights-off»». After 2 minutes it goes back to what was deciding before.

To see later what each rule did and why:

- **Now:** Status › Devices says who is driving each output.
- **Over time:** in Charts, **Choose devices and sensors** › **Devices** marks when each output turned on and off.
- **With the cause:** the CSV of the day (Charts › **Export** › **CSV of the day**) has every action with the rule or
  climate that sent it.

## 7. If it does not work

- **It does not fire.** Check that the rule is enabled and that the event crosses the threshold for the stated minute.
- **The event happened but it did nothing.** The condition is only checked at that moment: if the humidity was below
  the value at that time, the rule does not go on.
- **It fires when you did not expect it.** Check **If**: every condition must hold when the event happens.
- **An output does not stay on after using Do.** An on/off action without a duration is one-off; the climate may claim it again.
- **The target stayed changed.** «change target» lasts until the phase changes, and then the saved one comes back;
  before that it does not go back on its own: set up another rule that puts it back, or change it by hand in Control → Climate.

## Keep reading

- [How do I stop the outputs when I enter the room?](usar-atajos.en.md): a button in Status that turns off what you choose.
- [Using the master, screen by screen](usar-el-master.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
