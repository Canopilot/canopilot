[Español](control_blocking.md) · **English**

# Waits that stall control on the PC master

This witness runs the **real cp_master_host**, cp::Master, cpp-httplib, and FileLog. Only the remote device is fake. It measures the real monotonic clock with --speed 1. It injects no waits into the master and does not change its timeouts or control policy. It requires continuity for COMMAND and history.

## Repeat

From the repo root, in Git Bash:

~~~bash
bash sim/build.sh
node sim/control_blocking.mjs
# Same fixture as the archived capture, even if repeated on another day:
node sim/control_blocking.mjs --date 2026-10-31 --rows 1000000 --delay-ms 1800
# Preserved alias: both modes also require continuity in history.
node sim/control_blocking.mjs --date 2026-10-31 --expect-responsive
node sim/control_blocking.mjs --scenario command --timeout
node sim/control_blocking.mjs --scenario command --connection-error
bash tools/test.sh
node tools/build_web.mjs
WEB_TEST_MASTER=8193 WEB_TEST_BASE=9321 bash sim/web_test.sh
~~~

The harness resolves its paths from its own file; it can also be invoked by absolute path. --master accepts another binary. It uses ephemeral loopback ports and verifies startup; it terminates only its own processes. It never uses the other web run's default ports. Each run keeps its own .build/control-blocking/run-* directory, printed at startup.

## Stimuli and oracle

- **command:** add and confirm a Shelly over the API, first real poll, 3.3 s baseline, and manual ON on the fixture/aux. The device receives/applies GET /rpc/Switch.Set?id=0&on=true and holds the response for at least 1800 ms and until the harness releases it. Before releasing it, the harness requires a real tick and an accepted pause; then it verifies OFF and no new ON. Shelly.GetStatus responds immediately. device-requests.json verifies route, method, and delay; the master must record http_command. No sleeps are injected into the ticker or master.
- **history:** a separate clean process with a fake Shelly that responds without delay. It generates a CSV of 1.000.000 valid sensor rows, spread over one UTC day and 32 keys. It queries that day's from/to range, fixture-0/temp, and stats=1 through the real API. It requires exactly 31.250 selected rows in the buckets; an empty query or unread fixture fails. Manual is accepted at once but the ON goes out on the next tick, so the query starts about 300 ms before an observed tick: the ON goes out early in the read, not at whatever phase startup leaves. While reading continues, it requires manual ON, a note written, and pause; it verifies OFF, no new ON, a tick, and COMMAND completed within the query interval.
- In both cases, the oracle looks for a ticker attempt that starts while the stimulus holds the mutex and acquires it only after that operation ends. Its wait must exceed the observed baseline maximum, and the longest actual interval between ticks must exceed baseline. Normal mode requires both without blocking; --expect-responsive remains as a compatible alias. --scenario can isolate one. For COMMAND, it also requires a tick during the HTTP interval, before transport ends: finding no waiter is not enough. --timeout holds the response until the actual 3 s timeout and checks client closure; --connection-error closes the listener after the first poll and requires the failed attempt to end.

test/test_control_scheduler.cpp is preserved: it still covers slow polls through DeviceDispatch, ON cancellation, and the valve/pump sequence. test/extract-scheduler.sh omits only observation lines marked host-timing; it still extracts the original calls and tick recovery from the real main. That isolated test could not demonstrate that the host mutex stays held during COMMAND; that is why the full HTTP path was added.

## What gets recorded

--timing file.csv is optional; without the flag it does not open or write diagnostics. If it cannot open the file, it exits with code 2. All times are monotonic microseconds from observer startup, independent of SimClock:

- ticker, command, dispatch, response, api, and api_history: start_us before acquisition, acquired_us on acquisition, and end_us when protected work ends. Wait = acquired-start; hold = end-acquired. End is recorded immediately before releasing the mutex.
- history_query: start_us/end_us bracket the CSV query outside the mutex; acquired_us equals start_us.
- http_command, http_poll, http_other: start_us/end_us bracket HTTP transport; acquired_us equals start_us and does not represent a mutex.
- tick: start_us/end_us bracket each master.tick; interval_us compares consecutive actual entries and tick_ms preserves scheduler time. command measures only protected start and write; response separately measures receive/apply. If connection fails before start, there is no command record. Recovery can produce intervals close to zero after a large gap: they are not hidden by averaging.

Capture occurs inside the observed interval; writing occurs outside the Master mutex. The file has its own mutex to avoid mixed records; it does not change control exclusion. Diagnostic I/O still has observation cost. Records from different threads may be out of order; compare their timestamps, not line order.

report.json contains baseline maxima, ticker wait, mutex hold, interval between ticks, Node version, executable hash, and result for each scenario. fixture.json identifies the date, bytes, rows, query, and CSV SHA-256. command.json preserves the master's exact arguments; timing.csv and device-requests.json keep the details. The generator is in sim/control_blocking.mjs: the same date and row count produce the same CSV, without storing tens of MB in Git.

## Technical limits

--rows accepts 1000..5000000 to bound disk and generator work. --delay-ms accepts 500..2500 to stay below the existing 3 s read timeout and leave execution margin. Startup and order arrival have a 10 s watchdog; each harness client request has a 30 s watchdog. These watchdogs belong to the harness, not the master. Lowering stimuli may stop exposing the defect and make the witness fail; on a slower PC, a watchdog may expire sooner and provide no evidence.

No acceptance thresholds, allowed latency, or long-test duration are set. Comparison against baseline is causal evidence for this reproduction. It is not a timing guarantee or validation of hardware, physical network, or grow room.
