[Español](usar-el-master.md) · **English**

# Using the master, screen by screen

What each screen of the master's web app is for, when to use it and how to do the most common things. Whatever
already has its own guide is linked. The password, updating and the backup are in [Maintaining the
master](mantener-el-master.en.md); what each alert means, in [Alerts](avisos.en.md).

## Where each screen is

On a phone, at the bottom there are **Status**, **Control**, **Charts** and **More**; **More** opens the rest, as a list:
**Irrigation**, **Camera**, **Phases**, **Lights**, **Air conditioner**, **Devices** and **Settings**. On a computer everything is in the left-hand column. **Camera** only shows up if you have a camera.

| Screen | Where | What you do there | Guide |
|---|---|---|---|
| Status | bottom | see the room, switch things on or off by hand, shortcuts, notes | [Status](#status) |
| Control › Climate | bottom, in Control | targets and devices for temperature, humidity and CO₂ | [Humidity](recorrido-humedad.en.md) · [Temperature](recorrido-temperatura.en.md) · [CO₂](recorrido-co2.en.md) |
| Control › Rules | bottom, in Control | When, If and Do | [Rules](usar-reglas.en.md) |
| Control › Shortcuts | bottom, in Control | buttons that stop outputs for a few minutes | [Shortcuts](usar-atajos.en.md) |
| Control › Tasks | bottom, in Control | saved commands to repeat | [Tasks](#tasks) |
| Charts | bottom | curves, events and export | [Charts](#charts) |
| Irrigation | More | water now, programs and installation | [Irrigation](recorrido-riego.en.md) |
| Camera | More | photos | [Camera](recorrido-camara.en.md) |
| Phases | More | the crop plan and the cycle | [Phases](#phases) |
| Lights | More | schedule, level and power cut | [Lights](recorrido-luces.en.md) |
| Air conditioner | More | the air conditioner | [Air conditioner](recorrido-aire.en.md) |
| Devices | More | adding, outputs and protections | [Devices](#devices) |
| Settings | More | room, alerts, access, backup and appearance | [Settings](#settings) |

## Status

**What it is for:** it is the room's front page. At the top, the phase and the light; then the readings with their
target, the outputs and who is driving each one, the shortcuts, the alerts, irrigation and the notes.

**When to use it:** every day; it is the first thing you open.

### Switch something on or off by hand

1. **Find the output** in **Devices**. At the top are the ones on manual, the ones with a problem and the ones you
   chose to see; the rest are folded into **See N more** (or **See all N**, if none is at the top).
2. **Tap ON or OFF.** Just like that it has no expiry: until you tap **AUTO**, even if the master
   restarts. OFF also holds the automatic control.
3. **To have it go back on its own:** open **Change duration**, untick **No expiry**, enter the **Minutes** (from 1 to
   10080) and only then tap **ON** or **OFF**. On an air conditioner it is **Change duration and mode**, with
   **Temperature °C** and **Mode**.
4. **AUTO** gives it back to automatic control.

Special cases:

- **CO₂:** **ON** asks for seconds (up to 5 min); **OFF** has no time limit and stays until **AUTO**.
- **Dimmable light:** **No expiry** comes unticked, so a manual ON does not leave it on at night.
- **Irrigation pump and valves:** the irrigation sequence drives them; the **Water by hand in Irrigation** button takes
  you there.
- **Something stayed on manual for more than 12 h:** the alert «… has been in manual mode for over 12 h» goes out.
  Tap **AUTO** if you forgot it.

Each row that is not on manual has **Always show** or **Move to “See more”**, to choose what stays at the top.

### Cut the lights for maintenance

In **Lights**, **Power** has to be chosen: the output that feeds the lamps. With that, its row in Status has:

1. **Turn off for 30 min:** cuts the power and goes back to the schedule on its own.
2. **Cut power (maintenance)** and then **Confirm cut:** it stays cut until you come back. Status says «Power cut
   (maintenance) · Tap Resume».
3. **Resume:** goes back to the schedule. In **Lights** it is **Resume power**.

### Readings and point names

**More readings** unfolds every reading, grouped by point. The pencil (**Rename**) changes how a point is shown: type
the **Display name** and tap **Save name**. Empty goes back to the automatic name. It does not change the keys or the
history.

### Notes

The **Notes** card is the room's notebook: write (for example «Changed the water») and tap **Save note**. It takes up
to 512 bytes; the counter tells you. The last 50 are shown, and all of them go into the CSV of the day
([Charts](#charts)).

### Start the cycle

If the phase has no start date, Status offers **Start cycle today**: it shows the date, the next change and the light,
and starts when you tap **Start**. It needs the master to have a valid time. With no reading yet, it offers **Prepare
the plan**, which takes you to [Phases](#phases).

### Pending items and alerts

- **Setup pending:** lists the rules and shortcuts that use an output or a signal that does not exist, with **Review
  rules** and **Review shortcuts**.
- **Clear alert:** removes that alert from the list. If the problem is solved and comes back, it shows up again.
- **History (N):** the latest alerts, with their date. What each one means: [Alerts](avisos.en.md).

## Phases

**What it is for:** it is the crop plan. Each phase (vege, flora, drying and any you add) has its light schedule, the
day and night targets, CO₂, how long it lasts and which one follows. The cycle card keeps count of the days.

**When to use it:** when starting a crop, when changing phase and when finishing it.

### Adjust a phase

1. **Open the card** of the phase.
2. **Light:** **Lights on at** and **Hours of light**, or **Continuous light (24 hours)**, with a **Daily reference**
   for the rules that count from the start of the day.
3. **Day and night:** **Temperature °C** and humidity, in **RH (%)** or in VPD depending on **Humidity by**. With a
   CO₂ climate, **CO₂ ppm**. With a dimmable light, **Light level %**.
4. **Duration:** **Lasts (days)** and **Following phase**. Empty, the phase does not expire and has no next one.
5. **Climate ramp** (optional): the targets at the end of the phase. The master goes from the starting ones to those,
   day by day, over the duration.
6. Tap **Save phases**.

**Add phase**, with its **Phase name**, adds one. **Rename** changes the name everywhere it is used, and the ↑ ↓
arrows move it in the list.

### Change phase by hand

1. On the card of the phase you are going to, tap **Activate**. It shows what gets applied: schedule, targets, CO₂ and
   irrigation.
2. Tap **Activate now**.
3. If that phase was already in this cycle, it asks: **New cycle** archives the current one and starts from zero;
   **Same cycle** keeps counting.

With unsaved changes, **Activate** waits: save first.

### Have it change on its own

1. Under the cycle card, tick **Change automatically by date**.
2. Each phase with **Lasts (days)** and **Following phase** moves to the next one when it expires, at the lights-on
   time of the next one (with continuous light, its **Daily reference**). With no following phase, it sends a reminder
   when due and stays.
3. **Gradient between phases** (optional): during the phase it gradually takes temperature and humidity toward
   the targets of the next one; the light level too, if both phases set it. Light hours and CO₂ only change at the
   transition. A **Climate ramp** entered by hand takes priority.

### Schedule a change for a date

With the automatic change ticked, **Schedule for a date** appears:

1. Choose the **Next phase**.
2. Enter the **Transition date** as day and month (DD/MM): the first future date with that day and month is used.
3. Read below how the light schedule changes.
4. Tap **Schedule transition**. To undo it, **Cancel transition**.

It replaces the next jump in the chain. It needs the master to have a valid time.

### Start, end or begin a new cycle

- **New cycle:** starts today with the active phase and archives the current cycle.
- **End cycle:** archives the cycle, turns the automatic change off and cancels the scheduled transition. The phase and
  its settings stay as they were. It needs a valid time.
- Before closing, it offers **Final cycle notes (optional)**: **Save note and continue** or **Continue without a
  note**.

### Correct dates and download data

- **Cycle history** › **Correct history dates:** each phase with its start date. **Add previous phase** adds an
  earlier one, for example if the crop started before the master. Tap **Save history**.
- **Previous cycles:** for each archived cycle, **Summary (JSON)** and **Data (CSV)**, which joins the CSV files of
  all its days.
- **Share cycle:** **Export cycle** and **Import cycle** pass the phase plan to another room or another person
  ([Cycle templates](../docs/PLANTILLAS-CICLO.en.md)).

## Charts

**What it is for:** seeing how the room did: the curves of the readings, when each output turned on, day and night
separately, and downloading the data.

**When to use it:** to see whether a device keeps up, compare sensors or check what happened at night.

### View a chart

1. **Range:** **6 h**, **24 h** or **7 d**.
2. **Choose devices and sensors:** in **Measurements**, tick point and variable (up to 4 sources at a time); in **Devices**,
   the outputs whose on-times you want to see as segments. The chart updates by itself when you tick.

Below, **Day and night** is a table with the average of each measurement, by day and by night, with the range of
each and the target. **Range summary**, folded, adds the **min.** and **max.** and the time with data.

### View specific dates

1. Open **Dates** and fill in **From** and **To**, in room time, up to 7 days.
2. Tap **Apply**. **Back to live** goes back to the relative range.

For sensors that are no longer in the room, **Query historical sensors**.

### Save a view

In **Views**, type the **View name** and tap **Save view**: it stays in the master, up to 10, and can be
seen from any device. To use it, pick it in **Saved views** and tap **Load view**; **Remove view** deletes it.

### Download the data

In **Export**:

- **CSV of the day:** choose the **Day** and tap **Download CSV**. It has the readings, the state of each output, every
  action with its cause, and the notes.
- **JSON of the range:** **Download JSON of the range** downloads what the chart shows.

Without a disk or SD card there is no history: the data stays only in the short chart. The chart's warning has the
**See the history** link.

## Tasks

**What it is for:** saving a command you repeat, such as watering a zone for a few seconds or turning the exhaust fan
on for 10 minutes, to send it with one tap.

**When to use it:** for what you do by hand often.

### Save a task

1. In **Control › Tasks**, tap **New task**.
2. Fill in **Task name** and choose the **Type**: **Manual output** or **Irrigate zone**.
3. **Manual output:** **Output**, **Status** (turn on or turn off) and **Minutes** (from 1 to 10080); on an air
   conditioner, also **Temperature °C**. **Irrigate zone:** **Zone**, **Measure** (**Seconds** or **Milliliters**)
   and **Amount**.
4. Tap **Save task**. Saving does not send any command.

### Use it

- **Run once** sends the command. To change the minutes just this time, type them in the field next to it; empty, it
  uses the saved ones (**Use the saved duration**).
- After running it, **Undo** restores the previous control.
- **Edit**, **Duplicate** and **Remove task** do what they say; none of them sends commands.
- If the function of its output changed, the task asks you to **Review**: edit it and save it before using it again.
- A task longer than a day asks first; **Run anyway** sends it.

## Devices

**What it is for:** one card per device, with its onboarding, its signals, its outputs, its connection and its
protections.

**When to use it:** when adding, changing or removing a device, and to adjust protections. Step-by-step onboarding is
in [PUESTA-EN-MARCHA §3](../docs/PUESTA-EN-MARCHA.en.md#3-onboarding-in-devices).

### Change a device's address

- **New device or device without signal:** on its card, **Fix address**. The add form opens with its IP, port and
  type: correct the IP. The master moves it only if the new address answers, and keeps its ID and its links. A Zigbee
  device does not change address.
- **Device already added:** in **Edit device** › **Connection**, correct the IP or the port and tap **Save device**.
  Before saving it tests the new address; if it does not answer, the old one stays.

### Replace a device

1. On the old one's card, tap **Remove device**. Before confirming it shows what uses it: signals, outputs, climates,
   rules, tasks, shortcuts and virtual sensors. Confirm with **Confirm: remove …**.
2. Connect the new one at the same address (the same IP).
3. It shows up as **New** and says «A removed device used this address…». Choose **Transfer …** with the old one's
   name and add it: the matching signals can be transferred in rules, climates and virtual sensors. Charts and history
   retain their old keys.

### Remove a device and Removed

- **Remove device** takes it out of the room. The history and whatever refers to it are kept; its points stay absent
  until you correct them or add it again.
- A removed device goes to **Removed**: if it announces itself again, it does not come back in on its own. **Add
  again** brings it back.
- After changing a device's firmware, **Device signal changes** shows the signals that appeared and the absent ones;
  **Clean up absent signals** removes only the absent links.

### Virtual sensors

A calculation between sensors you already have; it is used like one more sensor in rules, climates, charts and Status.

1. In **Virtual sensors**, tap **Add virtual sensor** (the first time, **Combine readings**).
2. Fill in the **ID** (rules and climates refer to it by this), the **Display name** and **Combine**: Average, Main
   with backup, Minimum, Maximum or Difference A−B.
3. Choose the **Points** (for a difference, the first one you tick minus the second). With **Main with backup** you
   choose **Primary** and **Backup**; if they measure the same air, tick **They measure the same air: warn if they
   disagree**.
4. Tap **Save changes**.

### Compressor protection

In **Configure outputs**, an output with the Dehumidifier or Air conditioner function has **Compressor protection**,
ticked from the factory: the compressor does not start again until 3 min after it stopped. Turn it off only if the
equipment already protects itself.

### Running cap (maximum duty)

On a node with its own outputs, such as the Power node, each output has its protections, with any function except Lamp,
CO₂ valve and “Nothing connected”: **Configure outputs** › **Configure CH1**, **CH2**… The cap as a percentage is in
**Edit device** › **Advanced** › **Protections** › the output › **Advanced**.

1. **Minimum on** and **Minimum off:** the shortest time it stays in each state.
2. **Running cap:** **Maximum time** sets the **Accumulated running** and the **Rest**; **Maximum duty (%)** derives
   them from a percentage and a **Window (min)**. For example, 90 % and 60 min give 54 min of running and 6 min of
   rest.

   ![With 90 % maximum duty and a 60 min window, the output runs 54 min and rests 6](img/tope-de-marcha.en.svg)
3. Tap **Save**.

If the device does not have these settings, it says «The device does not report protection settings.».

## Settings

**What it is for:** the room's settings and the master's.

**When to use it:** when installing, and when something about the room, access or network changes.

- **Room:** the room's **Name**.
- **Alerts:** the thresholds and Telegram. See [Alerts](avisos.en.md).
- **Access** and **Backup:** see [Maintaining the master](mantener-el-master.en.md).
- **Master WiFi:** only with the master on an ESP32. **Network** and **Password**; on saving, the master restarts on
  the new network. If it does not connect, it brings up the «cp-master rescate» network so you can enter another one.
- **Integrations:** Zigbee2MQTT ([ZIGBEE](../docs/ZIGBEE.en.md)).

### Appearance and Home layout

- **Theme** (Dark, System or Light), **Language** and **Accent color** are saved on this device.
- **Home layout** picks and orders the Status cards: tick the ones you want to see, order them with ↑ ↓ and tap
  **Save home layout**. It is saved in the master for all devices.
- **To see a card you hid again:** in **Home layout**, tick it again and tap **Save home layout**.

### Staggered start

It appears when you have two or more outputs with the same function. For each function choose the wait: **Off**,
30 s, 1 min, 2 min or 5 min. If two outputs of that function ask to turn on, the second one waits; turning off does
not wait. Light, CO₂ and irrigation are not included. Tap **Save changes**.

### Diagnostics

**Copy diagnostics** copies the version, the devices and their connection, the sensors and the active alerts, to paste
it [where you ask for help](../FAQ.en.md#where-do-i-get-help). It carries no passwords, tokens, chats or data about your network, and it is not the
backup. If it could not be copied, open **What was copied** and copy it by hand.

### History

It says where the data is saved (on the master's disk or on the SD card) and whether it works. «There is nowhere to
save the history» means the data stays only in the short chart; «The history could not be saved» comes with the
reason.

## Keep reading

- [Maintaining the master](mantener-el-master.en.md): password, updating, moving, uninstalling and backup.
- [Alerts](avisos.en.md): what each one means and what to do.
- [Rules](usar-reglas.en.md) and [Shortcuts](usar-atajos.en.md).
- [13 · The master's web app, first steps](../aprender/13-web-del-master.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
