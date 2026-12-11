[Español](usar-atajos.md) · **English**

# How do I stop everything when I enter the room?

The **Estoy en la sala** (“I'm in the room”) shortcut turns the CO₂ output off for 15 minutes. From the factory it only
turns the CO₂ off: to stop more things, add them to the shortcut. It does not replace the independent alarm.

## 1. What you will achieve

Start the presence shortcut with one tap and keep CO₂ off for the configured time.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | A CO₂ output configured on the master | [Building the panel](armar-el-tablero.en.md) |

The factory shortcut is called **Estoy en la sala**, lasts 15 minutes and turns CO₂ off. Shortcuts do not add devices.

## 3. Try it before buying

In the [site simulator](../web/index.html), tap **Estoy en la sala** in Status: a panel opens saying what it does
(«Will act: CO₂: …»). Tap **Start** and the shortcut stays active, with a countdown. To end it early, tap the shortcut
again.

## 4. Build it

- It needs no wiring of its own. To set up the CO₂ output, follow [Building the panel](armar-el-tablero.en.md).

## 5. Set it up on the master

In Control → Shortcuts, edit **Estoy en la sala**: choose its duration and which outputs it turns off, and tap **Save
changes**. There can be up to 4 shortcuts. A shortcut can only turn CO₂ off; it cannot turn it on. It can be saved
even if the selected output does not exist yet.

## 6. Check that it works

Tap the shortcut in Status and then **Start**. Check that it appears active, with a countdown, and that CO₂ stays
blocked while it runs; when it ends, the master resumes normal control. Tapping the shortcut again ends it early. The
shortcut needs a valid real time on the master to start.

## 7. If it does not work

- **It does not start and says «falta hora válida» (no valid time).** The shortcut needs a real time; check the
  master's clock.
- **The panel says «Do nothing, this room has no such output: CO₂».** The CO₂ output is missing: set it up first, in
  More → Devices → **Configure outputs**, with **Function** «CO₂ valve».
- **You cannot see the button.** Check the list in Control → Shortcuts; an empty list shows no buttons.
- **You want it to stop other outputs too.** Add them to the shortcut: it only affects the outputs you chose.

## Keep reading

- [Building the panel](armar-el-tablero.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
