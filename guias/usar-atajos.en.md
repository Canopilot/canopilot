[Español](usar-atajos.md) · **English**

# How do I stop everything when I enter the room?

The **Estoy en el cuarto** (“I'm in the room”) shortcut turns the CO₂ output off for 15 minutes. It does not replace the independent alarm.

## 1. What you will achieve

Start the presence shortcut with one tap and keep CO₂ off for the configured time.

## 2. What you need

**Required**

| Qty | What | Where to choose it |
|---|---|---|
| 1 | The master: an always-on Windows PC or Raspberry Pi, or an ESP32-S3 | [Boards](que-comprar.en.md#boards) |
| 1 | A CO₂ output configured on the master | [Building the panel](armar-el-tablero.en.md) |

The factory shortcut is called **Estoy en el cuarto**, lasts 15 minutes and turns CO₂ off. Shortcuts do not add devices.

## 3. Try it before buying

In the [site simulator](../web/index.html), tap **Estoy en el cuarto** in Status. The shortcut appears active with a
countdown. Tap **Stop** to end it early.

## 4. Build it

- It needs no wiring of its own. To set up the CO₂ output, follow [Building the panel](armar-el-tablero.en.md).

## 5. Set it up on the master

In More → Operate → Shortcuts, edit **Estoy en el cuarto**: choose its duration and which outputs it turns off. A shortcut
can only turn CO₂ off; it cannot turn it on. It can be saved even if the selected output does not exist yet.

## 6. Check that it works

Start the shortcut from Status. Check that it appears active and CO₂ stays blocked while it runs; when it ends, the
master resumes normal control. **Stop** ends it early. The shortcut needs a valid real time on the master to start.

## 7. If it does not work

- **It does not start.** The shortcut needs a valid real time; check the master's clock.
- **You cannot see the button.** Check the list in More → Operate → Shortcuts; an empty list shows no buttons.
- **You want it to stop other outputs too.** Add them to the shortcut: it only affects the outputs you chose.

## Keep reading

- [Building the panel](armar-el-tablero.en.md).
- [All the walkthroughs](README.en.md#what-do-you-want-to-achieve).
