[Español](dispatch_pause.md) · **English**

# PC master HTTP pause and dispatch contract

The contract separates connection, writing, and response.

- The ticker prepares operations under the Master mutex. Each keeps its own immutable request by value; the worker copies its input and returns only its own status/body. It does not retain Device or Room while waiting.
- PREPARED allows attempting DNS/connection outside the mutex, but not sending an order. After connecting, DispatchHttpClient takes the same mutex as the API and start checks pause/cancellation before moving to STARTED. The exclusion covers the complete write of headers and body, with no gap between authorization and sending. OFF and outputs unaffected by pause keep their path.
- HttpWriteStream releases that exclusion before the first response read/wait, or when it ends with an error. No later write is permitted after release. It does not modify cpp-httplib or its timeouts; it uses its virtual process_socket point and the same stream adapter from the included version. Socket writing remains serialized with pause: this delivery moves connection and response waits out of the lock; it does not make writes non-blocking transport.
- Before releasing the mutex after API or tick, HttpDispatchLedger invalidates affected energizing COMMANDs through output_paused, including those outside the outbox and in queues. PREPARED becomes CANCELLED; STARTED or RECEIVED is invalidated for application. Resuming never reverses that mark.
- The response is copied into owned data; receive/apply takes the mutex again briefly. apply calls Master::on_response once or ends OBSOLETE if there was a pause. A failed connection can complete PREPARED with negative status; a CANCELLED operation never applies that error. No phase requeues or creates intent.
- POLL, PROBE, and HEARTBEAT take the mutex only for start and application; their write/wait stays outside. COMMAND invalidation does not discard telemetry: a late poll may update observed state without restoring the previous manual state. Telegram keeps its HTTPS path.

Pause can be accepted while a response is held. It cannot revoke bytes already sent, but no new affected ON send crosses an effective pause; a pause followed by resume does not revive the old operation.

## Repeat

From the repo root, in Git Bash:

~~~bash
bash tools/test.sh 'dispatch '
bash tools/test.sh
bash sim/build.sh
node tools/build_web.mjs
node tools/build_web.mjs --check
WEB_TEST_MASTER=8193 WEB_TEST_BASE=9321 bash sim/web_test.sh
node sim/control_blocking.mjs --date 2026-10-31
node sim/control_blocking.mjs --scenario command --timeout
node sim/control_blocking.mjs --scenario command --connection-error
~~~

The tests extract the HTTP callback and API segment from the real main. They replace only transport with condition barriers; the write adapter is real. They cover pause before dispatch, during connection, during headers/body, and while the response is held; also stale response, error, OFF, unrelated outputs, and late observations. The slow-pump tests in test/test_control_scheduler.cpp and the endpoint replacement test are preserved.
