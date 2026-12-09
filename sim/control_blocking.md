**Español** · [English](control_blocking.en.md)

# Esperas que frenan el control del master PC

Este witness ejecuta el **cp_master_host real**, cp::Master, cpp-httplib y FileLog. Sólo el equipo remoto es falso. Mide reloj monotónico real con --speed 1. No inyecta esperas en el master ni modifica sus timeouts o política de control. Exige continuidad de COMMAND e historia.

## Repetir

Desde la raíz del repo, en Git Bash:

~~~bash
bash sim/build.sh
node sim/control_blocking.mjs
# Mismo fixture de la captura archivada, aunque se repita otro día:
node sim/control_blocking.mjs --date 2026-10-31 --rows 1000000 --delay-ms 1800
# Alias conservado: ambos modos exigen continuidad también en historia.
node sim/control_blocking.mjs --date 2026-10-31 --expect-responsive
node sim/control_blocking.mjs --scenario command --timeout
node sim/control_blocking.mjs --scenario command --connection-error
bash tools/test.sh
node tools/build_web.mjs
WEB_TEST_MASTER=8193 WEB_TEST_BASE=9321 bash sim/web_test.sh
~~~

El arnés resuelve sus rutas desde el propio archivo; también se puede invocar con ruta absoluta. --master acepta otro binario. Usa puertos efímeros de loopback y verifica el arranque; termina únicamente sus procesos. Nunca usa los puertos default de la otra corrida web. Cada ejecución conserva su directorio .build/control-blocking/run-*, impreso al iniciar.

## Estímulos y oráculo

- **command:** alta y confirmación Shelly por API, primer sondeo real, basal de 3,3 s y manual ON sobre fixture/aux. El equipo recibe/aplica GET /rpc/Switch.Set?id=0&on=true y retiene la respuesta al menos 1800 ms y hasta que el arnés autorice liberarla. Antes de liberarla, exige un tick real y una pausa aceptada; luego verifica OFF y ausencia de nuevos ON. Shelly.GetStatus responde inmediatamente. device-requests.json verifica ruta, método y demora; el master debe registrar http_command. No hay sleeps inyectados en el ticker ni en el master.
- **history:** otro proceso limpio con un Shelly falso que responde sin demora. Genera un CSV de 1.000.000 filas válidas de sensores, repartidas en un día UTC y 32 claves. Consulta el rango from/to de ese día, fixture-0/temp y stats=1 por la API real. Exige exactamente 31.250 filas seleccionadas en los buckets; una consulta vacía o un fixture no leído falla. El manual se acepta al instante pero el ON sale en el próximo tick, así que la consulta arranca unos 300 ms antes de un tick observado: el ON sale al principio de la lectura y no a la fase que deje el arranque. Mientras sigue la lectura, exige manual ON, una nota escrita y pausa; verifica OFF, ausencia de nuevos ON, un tick y COMMAND completados dentro del intervalo de consulta.
- En ambos, el oráculo busca un intento del ticker que empieza durante la tenencia del mutex por el estímulo y sólo lo adquiere después de que esa operación termina. Su espera debe superar el máximo basal observado y el mayor intervalo real entre ticks debe superar el basal. El modo normal exige ambos sin bloqueo; --expect-responsive queda como alias compatible. --scenario permite aislar uno. En COMMAND se exige además un tick dentro del intervalo HTTP, antes de terminar el transporte: no alcanza con no encontrar un waiter. --timeout retiene la respuesta hasta el timeout real de 3 s y comprueba el cierre del cliente; --connection-error cierra el listener después del primer sondeo y exige que termine el intento fallido.

Se conserva test/test_control_scheduler.cpp: sigue cubriendo sondeos lentos por DeviceDispatch, cancelación de ON y secuencia de válvula/bomba. test/extract-scheduler.sh omite sólo líneas de observación marcadas host-timing; sigue extrayendo las llamadas y recuperación de ticks originales del main real. Esa prueba aislada no podía demostrar que el mutex del host queda retenido durante COMMAND; por eso se agregó el recorrido HTTP completo.

## Qué se registra

--timing archivo.csv es optativo; sin el flag no abre ni escribe diagnóstico. Si no puede abrirlo, termina con código 2. Todos los tiempos son microsegundos monotónicos desde el inicio del observador, independientes de SimClock:

- ticker, command, dispatch, response, api y api_history: start_us antes de adquirir, acquired_us al adquirir y end_us al terminar el trabajo protegido. Espera = acquired-start; tenencia = end-acquired. El final se toma inmediatamente antes de liberar el mutex.
- history_query: start_us/end_us rodean la consulta CSV fuera del mutex; acquired_us es igual a start_us.
- http_command, http_poll, http_other: start_us/end_us rodean el transporte HTTP; acquired_us es igual a start_us y no representa un mutex.
- tick: start_us/end_us rodean cada master.tick; interval_us compara entradas reales consecutivas y tick_ms conserva el tiempo del scheduler. command mide sólo el inicio y escritura protegida; response mide receive/apply por separado. Si falla la conexión antes del inicio, no hay registro command. La recuperación puede producir intervalos cercanos a cero después de un hueco grande: no se ocultan promediándolos.

La captura se hace dentro del tramo observado y la escritura, fuera del mutex del Master. El archivo tiene su propio mutex para evitar registros mezclados; no altera la exclusión del control. La E/S de diagnóstico sigue teniendo costo de observación. Los registros de distintos hilos pueden quedar fuera de orden; se comparan sus timestamps, no el orden de las líneas.

report.json contiene máximos basales, espera del ticker, tenencia del mutex, intervalo entre ticks, versión de Node, hash del ejecutable y resultado de cada escenario. fixture.json identifica fecha, bytes, filas, consulta y SHA-256 del CSV. command.json conserva argumentos exactos del master; timing.csv y device-requests.json conservan el detalle. El generador está en sim/control_blocking.mjs: con la misma fecha y filas produce el mismo CSV, sin guardar decenas de MB en Git.

## Límites técnicos

--rows acepta 1000..5000000 para acotar disco y trabajo del generador. --delay-ms acepta 500..2500 para quedar por debajo del read timeout existente de 3 s y dejar margen de ejecución. Arranque y llegada de la orden tienen watchdog de 10 s; cada request del cliente del arnés tiene 30 s. Estos watchdogs pertenecen al arnés, no al master. Reducir estímulos puede dejar de exponer el defecto y hace fallar el witness; en una PC más lenta un watchdog puede agotar antes de dar evidencia.

No se fijan umbrales de aceptación, latencia permitida ni duración de la prueba larga. La comparación contra el basal es evidencia causal de esta reproducción. No es una garantía temporal ni validación de hardware, red física o sala.
