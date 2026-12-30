[Español](usar-atajos.md) · **English**

# How do I stop the outputs when I enter the room?

With a shortcut: a button in Status that, for the minutes you choose, keeps off the outputs you loaded into it. Two
come from the factory, and they can be edited: **I'm in the room** only turns CO₂ off; to stop everything when you go
in, add the other outputs to it. A shortcut does not replace the independent CO₂ alarm.

## 1. What you will achieve

One tap in Status stops CO₂ and whatever you add while you are inside, and when it ends the room goes back to
automatic on its own.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | At least one output added on the master, for example the CO₂ one | [Assembling the control panel](armar-el-tablero.en.md) |

The two factory shortcuts:

| Shortcut | Lasts | Turns off |
|---|---|---|
| **I'm in the room** | 15 min | CO₂ |
| **Fumigate** | 30 min | CO₂, exhaust fan, fan and light |

There can be up to 4 shortcuts, from 1 to 1440 minutes each. A shortcut does not add devices: it acts on the outputs
you already have. The factory ones show up on Status when the room has all the outputs they use; if you edit them, they always show.

## 3. Try it before buying

In the [site simulator](../web/index.html), tap **I'm in the room** in Status: a panel opens saying what it does
(«Will act: CO₂: …»). Tap **Start** and the shortcut stays active, with a countdown. To end it early, tap the shortcut
again.

## 4. Build it

- It needs no wiring of its own. To add the outputs, follow [Assembling the control panel](armar-el-tablero.en.md).

## 5. Set it up on the master

In **Control → Shortcuts** there is one card per shortcut.

1. **Pick the shortcut.** Edit one of the existing ones, or tap **Add shortcut** for a new one.
2. **Name and time.** Fill in **Name** and **Minutes** (from 1 to 1440). **Icon** is optional: it is the button's
   drawing.
3. **Actions.** Each action is a row with two lists:
   - the output, among the ones your room has («In the room»): CO₂, Irrigation, Light, Exhaust fan, Fan,
     Dehumidifier, Humidifier or Heater;
   - what it does: **Turn off**, or **Turn on** for exhaust fan, fan, dehumidifier, humidifier and heater. CO₂ and
     irrigation can only be turned off. The light turns off, and with a dimmable light it can also be set to a
     percentage (**Light at X %**, which does not turn on a light that is off) or turned on at a percentage (**Turn on at X %**,
     at night too; when it ends, it goes back to the schedule).
4. **Add or remove.** **Add action** adds a row; **Remove action** removes it. To stop everything when you go in,
   add to **I'm in the room** one row for each output you want off while you are inside.
5. **Save.** Tap **Save changes**.

An action on an output your room does not have yet (for example, the exhaust fan in **Fumigate**) stays saved, says
«No outputs yet» and does nothing until you add that output. **Remove shortcut** deletes the whole shortcut.

## 6. Check that it works

1. Tap the shortcut in Status. The panel lists which outputs act and what happens to them.
2. Tap **Start**. The button stays highlighted, with the countdown.
3. Look at the outputs in Status: each one says the shortcut is driving it, and the one it turns off stays off even if
   automatic control asks for it.
4. When the time is up, the master goes back to automatic. Tapping the shortcut again ends it early, and tapping
   another one replaces it.

The shortcut needs a valid time on the master to start. If the master loses it while one is active, the shortcut stays on until you tap Stop.

## 7. If it does not work

- **It does not start and says «falta hora válida» (no valid time).** The shortcut needs a real time; check the
  master's clock.
- **The panel says «Do nothing, this room has no such output: CO₂».** That output is missing: add it in
  More → Devices → **Configure outputs**, with **Function** «CO₂ valve». **Start anyway** starts the shortcut with the
  outputs that do exist.
- **You edited the shortcut while it was running and it still does the old thing.** The active shortcut keeps its
  actions until you stop it or start another one.
- **You cannot see the button.** Check the list in Control → Shortcuts; an empty list shows no buttons.
- **You want it to stop other outputs too.** Add them to the shortcut: it only affects the outputs you chose.

## Keep reading

- [Using the master, screen by screen](usar-el-master.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
