**Español** · [English](dispatch_pause.en.md)

# Contrato de pausa y despacho HTTP del master PC

El contrato separa conexión, escritura y respuesta.

- El ticker prepara operaciones bajo el mutex del Master. Cada una conserva un request inmutable por valor; el worker copia su entrada y sólo devuelve status/body propios. No conserva Device ni Room durante la espera.
- PREPARED permite intentar DNS/conexión fuera del mutex, pero no enviar una orden. Después de conectar, DispatchHttpClient toma el mismo mutex que la API y start verifica pausa/cancelación antes de pasar a STARTED. La exclusión cubre toda la escritura de headers y body, sin una ventana entre autorización y envío. OFF y salidas ajenas a la pausa conservan su recorrido.
- HttpWriteStream libera esa exclusión antes de la primera lectura/espera de respuesta, o al terminar por error. Ninguna escritura posterior a esa liberación está permitida. No modifica cpp-httplib ni sus timeouts; usa su punto virtual process_socket y el mismo adaptador de stream de la versión incluida. La escritura al socket sigue serializada con la pausa: esta entrega saca las esperas de conexión y respuesta, no convierte la escritura en transporte no bloqueante.
- Antes de soltar el mutex tras API o tick, HttpDispatchLedger invalida los COMMAND energizantes afectados por output_paused, incluso fuera del outbox y en colas. PREPARED pasa a CANCELLED; STARTED o RECEIVED queda invalidada para aplicar. Reanudar nunca revierte esa marca.
- La respuesta se copia a datos propios; receive/apply vuelven a tomar el mutex brevemente. apply llama una sola vez a Master::on_response o termina OBSOLETE si hubo pausa. Una conexión fallida puede completar PREPARED con status negativo; una operación CANCELLED nunca aplica ese error. Ninguna fase reencola ni crea intención.
- POLL, PROBE y HEARTBEAT sólo toman el mutex para start y aplicación; su escritura/espera quedan fuera. La invalidación de COMMAND no descarta telemetría: un sondeo tardío puede actualizar lo observado sin recuperar el manual anterior. Telegram conserva su recorrido HTTPS.

La pausa puede aceptarse mientras una respuesta está retenida. No puede revocar bytes que ya salieron, pero ningún envío nuevo de ON afectado cruza una pausa efectiva; una pausa seguida de reanudación tampoco rescata la operación vieja.

## Repetir

Desde la raíz del repo, en Git Bash:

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

Los tests extraen el callback HTTP y el tramo de API del main real. Sustituyen sólo el transporte por barreras de condición; el adaptador de escritura es el real. Cubren pausa antes de despachar, durante conexión, durante headers/body y con respuesta retenida; también respuesta obsoleta, error, OFF, salidas ajenas y observaciones tardías. Se conservan los tests de bomba lenta de test/test_control_scheduler.cpp y el de reemplazo de endpoint.
