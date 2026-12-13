[Español](ATAJOS.md) · **English**

# Shortcuts — configurable buttons that force outputs for a while

A shortcut is a button on the home page that forces a group of outputs for a while and then hands control back to
automation. By default there are **Estoy en la sala** (I'm in the room) and **Fumigar** (fumigate); you can have up to 4.

## What the user sees

- **Status (home page):** a row of buttons, one per shortcut, with its icon and name. No description. The factory ones show up only when the room has all the outputs they use; edited, always.
- Tapping one opens a panel with what it will do (how long it lasts, which outputs act and which ones the room lacks);
  **Lanzar** (or **Lanzar igual**) starts it and the button shows the countdown (`■ 12:34`). Tapping it again
  stops it (Stop). Tapping another shortcut replaces the active one. Tapping one again after stopping it starts from zero.
  There is no "Extend".
- **Control › Shortcuts:** up to 4. Each one has a name, minutes (1-1440), and a list of actions (target and what it does;
  each target once). Below each shortcut, "Add action" is next to "Remove shortcut".

## Targets and actions

A target is a room role (all of its outputs) or one of two groups:

| Target | Possible actions |
|---|---|
| `co2`: `co2_valvula`, `co2`, the `/co2` key, and the outputs that raise CO₂ in a controller | turn off |
| `riego`: pump, zones and interlock valves; cuts the irrigation in progress and its queue | turn off |
| `luz` | turn off · light to X % · turn on at X % (1-100, only if some `luz` output is a `light` with the Dimmable box ticked) |
| `extractor`, `ventilador`, `deshumidificador`, `humidificador`, `calefactor` | turn off · turn on |

The web UI offers the targets the room has. A saved action whose target has no outputs left shows up in the
group "No outputs yet" and is saved anyway: when the shortcut runs, that action does nothing. **Never turn on CO₂ or irrigation from a shortcut.**
The restriction applies to the physical output: `on` is not forced by another target that reaches that
output either, nor by the baseline of `ventilador`. It includes the pump and valve held by an irrigation in progress.
A `level` action can be saved without a dimmable light: it is kept and does nothing until one exists.

Defaults (if the config has no `shortcuts`):
- `presencia` · "Estoy en la sala" · 15 min · co2 turn off.
- `fumigar` · "Fumigar" · 30 min · co2, exhaust fan, fan and light: turn off.

## How it works

- **Turn off / turn on** (`Room::set_presence` and `output_paused` in `room.cpp`): when it starts, it releases the claims on those outputs, forces the state on every tick, overrides manual control, rules and controllers, and removes the opposing commands from the outbox. When it ends, it does not replay a previous
  `on`: automation sends its commands again.
- **Turn on at X %:** turns the light on, at night too, at that percentage; when it ends, it goes back to the schedule.
- **Light to X %:** does not turn on lights that are off. While it lasts, if the light is on, the master sends it
  X % (DIM) and does not let other DIM commands through to that output; it saves them as "normal level". When it ends, if it is
  on, it sends the normal level: the last DIM it received or requested before or during the shortcut; if there is
  none, 100 %.
  If it is off when it ends, it keeps the pending restore until its next turn-on.
- **Ramp:** on a dimmable light, turning off, going to X %, and returning to the normal level take 5 s, like manual control
  (`kHandRampMs` in `room.cpp`). What the schedule sends again uses the node's "Rampa luces" ("lights ramp").
- Only one active at a time. The active shortcut persists: after a restart without a time it stays active until its end can be compared; if unreadable, CO₂ stays paused until Stop. The active shortcut keeps a copy of its actions: editing the config does not change it.

## Ventilation and CO₂ without an exhaust fan

- **`ventilador` role on by default:** baseline `on` reasserted on every tick (cause "ventilation").
  Manual control, a rule with a duration, and a shortcut override it. That way, ventilation comes back on its own when a shortcut ends.
  A rule that turns off a fan without a duration is ignored with an explanatory event; the editor requires
  a duration for that turn-off, to avoid an OFF/ON pulse when the baseline resumes.
- **CO₂ without an exhaust fan:** if no output has the controller's `exhaust_role`, the controller is
  saved anyway and the exhaust barrier is considered met (`Room::exhaust_safe_` in `room.cpp`). With an exhaust fan
  assigned, the barrier applies.
  An unknown `exhaust_role` name does not meet the barrier: it blocks CO₂ with a visible reason and alert,
  but it is kept in the configuration and backups. The known roles are the factory output roles and the custom roles that have some output assigned.

A manual `level` action only sends DIM to a dimmable output. The request is consumed when it is sent; an old
report, including the forced DIM that arrives after Stop, does not re-arm that request.

## API

- `shortcuts` is one more section of the config (`kSections`, backup included):
  `[{"id":"fumigar","name":"Fumigar","minutes":30,"actions":[{"target":"luz","do":"level","percent":10}]}]`,
  `do` ∈ `off|on|level`. It is validated against the table above.
- `POST /cp/api/shortcut {"id":"fumigar"}` starts it (replaces the active one; requires a valid time).
  `POST /cp/api/shortcut/stop` ends it.
- `GET /state` → `"shortcut":{"active":true,"id":"fumigar","name":"Fumigar","until_epoch":…,"remaining_s":…}`
  (`remaining_s:null` without a time).
