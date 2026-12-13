[Español](recorrido-fases.md) · **English**

# How do I build the crop plan by phases?

Each phase carries its light schedule, its day and night targets and how long it lasts, and the master moves from one to
the next. What each field does is in [Using the master › Phases](usar-el-master.en.md#phases); here is the order to get
it running. You choose the values.

## 1. What you will achieve

A plan with your phases and your values, a cycle started, and the master changing phase on its own, with a ramp if you
want one, or on the date you choose.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master with a valid time: without it, a cycle does not start and a change cannot be scheduled | [Assembling the master › The clock](armar-el-master.en.md#stage-b--the-clock) |
| 1 | A Climate sensor added and with a reading: without a reading, Status offers **Prepare the plan** instead of **Start cycle today** | [See the temperature and get alerts](recorrido-clima-y-avisos.en.md) |

**Optional:** a CO₂ climate, for each phase's **CO₂ ppm** ([How do I add CO₂ to my room?](recorrido-co2.en.md)), and lights
with DIM, for the **Light level %** ([How do I run the lights?](recorrido-luces.en.md)).

Nothing else to buy: the plan lives in the master.

## 3. Try it before buying

In the [site simulator](../web/index.html), in More → Crop → Phases:

1. Open a phase's card, change **Hours of light** and tap **Save phases**. In Status, the cycle bar follows the new
   schedule.
2. In **Current cycle** › **Phase plan**, tick **Change phase automatically**, and on the active phase set **Lasts
   (days)** and **Following phase**: the plan shows the dates.
3. Try **Activate**, **One-time change** and **New cycle**.

**Export cycle** and **Import cycle** are tried on your master.

## 4. Build it

- The plan needs no wiring. To add nodes and readings, follow [Assembling the master](armar-el-master.en.md) and each
  device's walkthrough.

## 5. Set it up on the master

1. In More → Crop → Phases, open each phase's card ([Adjust a phase](usar-el-master.en.md#adjust-a-phase)):
   - **Lights on at** and **Hours of light**, or **Continuous light (24 hours)** with its **Daily reference**.
   - For day and night, **Temperature °C** and humidity. **Humidity by** picks RH or VPD: when you change it, the value
     is converted, and below it shows the equivalent in the other.
   - **CO₂ ppm** and **Light level %**, if you have what they drive.
   - **Lasts (days)** and **Following phase**. Empty, the phase does not expire.
   - **Climate ramp** (optional): the targets at the end of the phase. The master moves toward them day by day.
2. For one more phase, tap **+** (**Add phase**) and type its **Phase name**. Tap **Save phases**.
3. In **Current cycle** › **Phase plan**, tick **Change phase automatically**: when a phase expires, it moves to the next
   one at the time its lights turn on. **Blend climate and light level** (optional) gradually takes temperature,
   humidity and light level toward those of the next phase; light hours and CO₂ change only at the transition. A
   **Climate ramp** written by hand takes priority.
4. If the crop starts in a phase other than the active one, tap **Activate** → **Activate now** on its card.
5. Start the cycle: in Status, **Start cycle today** → **Start**; or in Phases, **New cycle**. If you started earlier, in
   **Cycle history** › **Correct history dates**, change **Started on** and tap **Save history**.
6. To switch on an exact date, in **One-time change** choose the **Next phase** and the **Transition date** (DD/MM),
   and tap **Schedule transition**. It replaces the next jump; **Cancel transition** undoes it
   ([Schedule a change for a date](usar-el-master.en.md#schedule-a-change-for-a-date)).
7. At harvest, **End cycle**: it archives the cycle and stops the automatic changes; the phase and its settings stay.
   Before that it offers **Final cycle notes (optional)**.
8. To take the plan to another room or pass it to someone, in **Share cycle**, **Export cycle** downloads
   `canopilot-ciclo.json`. On the other master, **Import cycle**, read the summary and tap **Confirm plan
   replacement**. It comes in without dates: then choose the cycle start. What travels and what does not:
   [Sharing a grow plan](../docs/PLANTILLAS-CICLO.en.md).

## 6. Check that it works

- In **Phase plan**, the note says «Uses the plan dates.» and each phase shows **Starts on** with its date.
- In Status, the plan says the phase and which day it is on: «Phase · day …».
- With a scheduled change, **One-time change** says «Scheduled: …».
- On the day the plan shows, at the time the next phase's lights turn on, Status changes phase.

## 7. If it does not work

- **It says «No automatic change. Missing start date» or «… duration».** Start the cycle (step 5) or set **Lasts
  (days)** on the active phase.
- **It says «Sends a reminder when due. Choose the next phase.»** Without a **Following phase**, it sends a reminder when
  due and the phase stays.
- **It says «Waiting for a valid master time.»** Check the clock: [Assembling the master](armar-el-master.en.md#stage-b--the-clock).
- **The humidity climate says «the phase controls by VPD» and does not regulate.** The phase sets humidity the other
  way: change **Humidity by** on the phase, or what the climate **Watches**. The same the other way round, with «the
  phase controls by RH».
- **Activate asks you to save.** There are unsaved changes: tap **Save phases** first.
- **Import cycle rejects the file.** Irrigation in ml needs the flow calibrated on this master; an invalid file does not
  change the plan ([Sharing a grow plan](../docs/PLANTILLAS-CICLO.en.md)).

## Keep reading

- [Control the temperature](recorrido-temperatura.en.md): heater and exhaust fan.
- [Reading the charts and tuning the control](leer-graficos-y-afinar.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
