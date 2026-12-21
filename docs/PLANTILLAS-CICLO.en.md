[Español](PLANTILLAS-CICLO.md) · **English**

# Sharing a grow plan

In Phases → Share cycle, **Export cycle** downloads the saved plan as
`canopilot-ciclo.json`. Save any change in the editor first.

**Import cycle** validates the file on the master and shows phases, durations and
next phases. Only **Confirm plan replacement** applies the replacement.
A running cycle is closed today and kept under Previous cycles. The plan is left without dates, history or a scheduled transition. Pick the
start date afterwards. Rules that use a phase prevent deleting it on import.

Format v1 carries `formato: "canopilot-ciclo"`, `version: 1`, `phases`,
`advanced`, `automatic`, `gradient`, `co2` and an optional `irrigation`.
It keeps schedules, dimmer percentage, targets and ramp ends.
It carries no devices, addresses, outputs, dates, history, priming or flow rates.

`co2` holds lists of targets per phase, day and night, one per CO₂
environment, in the order of the master's environments. The count must match on
source and destination: check that order before confirming. It creates no environments.

`irrigation` holds `programs_by_phase` and `phase_programs` in the format of
the programs API. It replaces the per-phase programs and keeps the general
program and the local calibration. An active program in ml requires the destination
to already have a calibrated flow rate; otherwise the whole file is rejected.
Without `irrigation`, the current irrigation stays. The dimmer percentage is saved
as part of the recipe even if the destination has no dimmable lights yet.

API: `GET /cp/api/cycle/template` exports;
`POST /cp/api/cycle/template/validate` validates without changing the configuration;
`POST /cp/api/cycle/template` validates again and applies.
An invalid format, version, range, chain or irrigation does not change the plan.
