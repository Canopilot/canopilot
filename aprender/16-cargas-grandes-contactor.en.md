[Español](16-cargas-grandes-contactor.md) · **English**

# 16 · Big loads: the contactor

Read first: [00 · Safety](00-seguridad.en.md) and [07 · Relays](07-reles.en.md). This practice is done **without
220 V**: calculations from the labels and, if you already have the contactor, the multimeter on the loose contactor.

## What it's for in Canopilot

- **Each output is a relay with a limit.** On the Waveshare boards, 10 A
  ([Power node PINOUT](../Nodos/Potencia/PINOUT.en.md#waveshare-boards)); on the modules, whatever the case says,
  typically 10 A at 250 V ([07](07-reles.en.md#core-theory)).
- **For heavy loads or loads with a power supply, better not to use the relay.** A big heater heats the relay for hours, and a
  motor or a device with a power supply (like the lamp drivers) starts with a peak that wears or welds the contact.
  Better a contactor or an SSR (solid-state relay), and the channel's relay only switches them on.
- **What does not fit, always with a contactor or SSR:** a heater over ~1500 W, or an exhaust fan, a lamp or a pump
  bigger than its relay; with a motor, an AC-3 contactor ([What to buy](../guias/que-comprar.en.md#heater)).
- **It is 220 V.** It is wired with the breakers down and checked with the multimeter ([00](00-seguridad.en.md#minimum-theory)).
  If you have never done it, a licensed electrician does it ([What to ask the electrician for](../guias/que-pedirle-al-electricista.en.md)).

## Core theory

**From watts to amperes.** Power is voltage times current, P = V × I ([02](02-tension-corriente-gnd.en.md#minimum-theory)).
The other way round, I = P ÷ V: the watts on the label divided by the mains 220 V. 2000 W is ~9 A and 500 W, ~2.3 A
([HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)). If the label gives the amperes, use that number. With a
motor or a compressor, always use the A on the label. If it only gives W, the W ÷ 220 calculation comes out too low:
do not use it to decide.

**When the module's relay is not enough.** It depends on the load:

- **A heater** draws what the calculation gives, non-stop: it is a continuous load and the relay sits in a closed
  box. That is why the relay is used up to 80 %: 8 A on a 10 A one, which at 220 V is 1760 W. With ~1500 W there is a margin
  of ~15 % for when the mains runs high. Check it against your relay's datasheet: its 10 A hold for the voltage and the
  load type given there. Above that, a contactor or SSR ([07](07-reles.en.md#common-mistakes)).
- **A motor or a compressor** (exhaust fan, fan, dehumidifier, pump) starts at 5 to 10 times its normal current
  ([07](07-reles.en.md#core-theory)). The relay is chosen by what its datasheet says for motors, not by the 10 A on
  the case ([HARDWARE §2.1](../docs/HARDWARE.en.md#21-power-channel-map)). If the datasheet says nothing about motors,
  it goes with an AC-3 contactor, the motor one.
- **The lamps**, better each with a contactor or an SSR, switched by its relay
  ([What to buy › Lamps](../guias/que-comprar.en.md#lamps)). In the reference installation, the 4 add up to ~18 A
  ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)): ~4.5 A each. Straight on
  the relay they go one per relay, if their current fits and so does the peak the driver draws when it switches on:
  look up the inrush current in the driver's datasheet, multiply it by the drivers on that relay and compare it with
  what the relay accepts. If it does not fit, or if the relay's datasheet does not give the inrush current, a
  contactor or SSR.
- **Two devices on the same relay** add up their currents. Better two outputs with the same Function, which switch on
  together ([What to buy › Climate equipment](../guias/que-comprar.en.md#climate-equipment)).

If you go over, the contact can **weld** and stay closed even when the relay switches off ([07](07-reles.en.md#core-theory)).

**The contactor** is a big relay, for heavy loads: a coil that moves contacts that carry much more current. The coil
has two terminals, **A1** and **A2**, and its voltage is printed on the coil, sometimes as a code
([Schneider](https://www.se.com/us/en/faqs/FA110040/), [Schneider](https://www.se.com/us/en/faqs/FA103983/)). It
does not go to a GPIO: the channel's relay switches it on.

**The SSR** (solid-state relay) switches without a contact that wears out. Its input is almost always low-voltage DC,
for example 3-32 V DC: the channel's relay passes the + of the board's supply (5, 12 or 24 V) to its input + terminal,
and that supply's − goes to its −. **Never 220 V on a DC input: it destroys it.** If its label says AC input (for
example 80-250 V AC), it is wired like the contactor coil. For 220 V AC, the output has to be AC, with the heatsink its
datasheet asks for, because it heats up with the current.

**Its limit depends on the load.** The manufacturer gives one per type: **AC-1** for resistive loads, like a heater,
and **AC-3** for motors. A Schneider LC1D18, for example, handles 18 A with a motor and 32 A with a heater
([Schneider](https://www.se.com/uk/en/faqs/FA23926/)). Modular ones (the width of a circuit breaker) use other
types: **AC-7a** for almost resistive loads and **AC-7b** for household motors.

**How its coil connects to a channel.** The channel's relay stops switching the load and switches the coil instead;
the load moves to the contactor's contacts.

![The live goes through a small fuse to the relay COM and from NO to A1 of the contactor; A2 goes to neutral. The load takes the live through its fuse, in at 1/L1 and out at 2/T1; neutral and earth go direct](img/16-contactor.en.svg)

- **The coil, 220 V AC:** the live, with a small fuse before it (recommended), to the relay's COM; the NO (or the NC: the one the
  load would have used) to **A1**; **A2** to the neutral of the same circuit as the live on the COM. That fuse is
  separate from the load's: the one the contactor's datasheet gives.
- **An AC coil goes without a diode:** there, a diode makes a short. To protect the relay's contact, the RC suppressor
  or the varistor the manufacturer sells for that coil goes on A1-A2.
- **The load, on the contactor's big contacts:** they cut the live. It goes in at **1/L1** and out at **2/T1**;
  **13-14** is an auxiliary contact, not for the load. Before 1/L1, the load's fuse: that fuse and the cable of that
  branch are sized for the load's current. The neutral and the earth go straight to the load
  ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite),
  [What to ask the electrician for §2](../guias/que-pedirle-al-electricista.en.md#2-what-you-ask-for)).
- **Over 10 A, no 10 A plug or socket:** a 20 A one, or the load wired straight to terminal blocks rated for that
  current.
- **Nothing changes in the web app.** The contactor copies what the relay does. In **Devices**, **Configure CHN** →
  **Normally open (NO)** or **closed (NC)** still says how you wired the relay
  ([Power node](../Nodos/Potencia/README.en.md#configurable-outputs)), and a compressor's minimums stay the same.

## What to ask the electrician for

Add it to your list of loads ([What to ask the electrician for §1](../guias/que-pedirle-al-electricista.en.md#1-before-you-call-them)),
with the contactor at the end: «Output N · heater · NO · 220 V · 3000 W · with contactor». And ask for:

- the contactor in the box, with a 220 or 230 V, 50 Hz (or 50/60) coil, and rated for your load's current in its
  type: AC-1 for a heater, AC-3 for a motor (on a modular one, AC-7a and AC-7b);
- the coil on the channel and the load on the contactor, as above;
- the fuse on the contactor's branch, with its cable, for the load's current; and, recommended, a separate small one
  for the coil, the one the contactor's datasheet gives;
- with a motor that has no thermal protection of its own, a motor protection breaker or a thermal overload relay set
  to the current on its label;
- the room's cable and breaker sized for the sum of all the loads
  ([§2](../guias/que-pedirle-al-electricista.en.md#2-what-you-ask-for)).

## Practice: does it fit the relay?

**You need:** the labels of the devices that go on the Power node or the Irrigation node, and your phone's
calculator. If you already have the contactor: loose, with no wires, and the multimeter ([04 · Multimeter](04-multimetro.en.md)).

**Do this:**

1. For each device, write down the A on the label (or the W, if it does not give the A) and whether it has a motor
   or a compressor.
2. If you only have the W, divide them by 220. With a motor or a compressor, that calculation comes out too low: do
   not use it to decide.
3. Compare each result with the limit of its channel's relay.
4. On the contactor, read the coil voltage: it is printed on the coil, sometimes as a code.
5. With the multimeter on resistance, measure between A1 and A2. If the coil says AC/DC or a wide range, this measurement
   does not apply.

**You should see:**

- **Step 2:** 2000 W gives ~9 A; 500 W, ~2.3 A.
- **Step 3:** a heater, up to ~1500 W on a 10 A relay; above that, a contactor or SSR: the 2000 W one already goes
  with a contactor. With a motor, what the device's datasheet and the relay's say for motors decides; if the relay's
  says nothing about motors, an AC-3 contactor.
- **Step 4:** 220 or 230 V and 50 Hz (or 50/60), or a range that includes 220. Ui, Ue, 400 or 690 V belong to the
  contacts, not to the coil. If it says another voltage, that coil does not go on the live: ask the electrician.
- **Step 5:** a value, neither 0 nor what the multimeter shows with the probes in the air. 0 would be a short; the
  probes-in-the-air reading, a broken coil.

## Common mistakes

- **Looking only at a motor's watts.** It starts at 5 to 10 times its current ([07](07-reles.en.md#core-theory)).
- **Choosing the contactor by its biggest number.** With a motor, the AC-3 one counts, not the AC-1 one (on a
  modular one, the AC-7b one) ([Schneider](https://www.se.com/uk/en/faqs/FA23926/)).
- **A coil of another voltage.** With the room's live, it has to say 220 or 230 V and 50 Hz (or 50/60). Ui, Ue, 400
  or 690 V belong to the contacts, not to the coil.
- **The contactor on the neutral.** Like the relay, it cuts the live ([00](00-seguridad.en.md#common-mistakes)).
- **Two devices on the same relay.** They add up their currents: they go on two outputs.
- **Believing the contactor protects.** Overcurrent is cut by the breaker ([00 · Safety](00-seguridad.en.md#minimum-theory)),
  and the room's breaker and cable have to handle everything together
  ([HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite)).
- **Trusting the heater to the contactor or the SSR alone.** Both can stick: the heater has to have its own
  thermostat or thermal cut-off ([What to buy › Heater](../guias/que-comprar.en.md#heater)).
- **A motor with no thermal protection of its own, guarded only by the breaker.** The room's breaker protects the
  cable, not the motor: it takes a motor protection breaker or a thermal overload relay set to the current on its label.
- **Changing the contact in the web app because you added a contactor.** It is still the relay's.

## Where to go next

- [What to ask the electrician for](../guias/que-pedirle-al-electricista.en.md).
- [Assembling the control panel › 220 V side](../guias/armar-el-tablero.en.md#220-v-side).
- [What to buy › Climate equipment](../guias/que-comprar.en.md#climate-equipment).
- [HARDWARE §5](../docs/HARDWARE.en.md#5-pitfalls-that-have-already-bitten-or-may-bite): the 220 V pitfalls.
- [All lessons](README.en.md).
