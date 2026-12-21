#!/usr/bin/env bash
# Falla deliberadamente con procesos reales vivos; no ejecuta ni reintenta una suite web.
set -euo pipefail
cd "$(dirname "$0")/.."
source sim/cuarto.sh
mkdir -p .build/cleanup
WORK=$(mktemp -d .build/cleanup/run-XXXXXX)
mkdir "$WORK/bin"
export REAL_CURL="$(command -v curl)" REAL_NODE="$(command -v node)"
cat > "$WORK/bin/curl" <<'SH'
#!/usr/bin/env bash
for arg in "$@"; do
  if [[ $arg == *":21105/cp/node" ]]; then echo '{}'; exit 0; fi
done
exec "$REAL_CURL" "$@"
SH
cat > "$WORK/bin/node" <<'SH'
#!/usr/bin/env bash
if [[ $1 == test/web/run.mjs ]]; then echo 'FALLA deliberada del navegador' >&2; exit 37; fi
exec "$REAL_NODE" "$@"
SH
chmod +x "$WORK/bin/"*
export PATH="$PWD/$WORK/bin:$PATH"
rc=0
CP_E2E_MASTER_PORT=18290 CP_E2E_BASE_PORT=21101 CP_E2E_MQTT_PORT=21401 CP_E2E_ZIG_ADMIN_PORT=21402 \
  bash sim/e2e.sh > "$WORK/e2e.log" 2>&1 || rc=$?
[[ $rc == 1 ]] || { cat "$WORK/e2e.log"; echo "FALLA: E2E debía salir 1, salió $rc"; exit 1; }
grep -q 'e2e: no arrancó latido1' "$WORK/e2e.log"
state=$(sed -n 's/^e2e: evidencia en //p' "$WORK/e2e.log")
# equipos, master, master reiniciado (FileStore), latido1 y su latidor
[[ $(wc -l < "$state/pids") -eq 5 ]]
while read -r pid; do
  if kill -0 "$pid" 2>/dev/null; then echo "FALLA: E2E dejó vivo $pid"; exit 1; fi
done < "$state/pids"
rc=0
# Dos tandas: cada una con su sala (18293/21201 y 18294/21211); las dos tienen que quedar paradas.
WEB_TEST_TANDAS=2 WEB_TEST_MASTER=18293 WEB_TEST_BASE=21201 bash sim/web_test.sh > "$WORK/web.log" 2>&1 || rc=$?
[[ $rc == 37 ]] || { cat "$WORK/web.log"; echo "FALLA: web debía salir 37, salió $rc"; exit 1; }
escuchando=$(cuarto_escuchando)
for p in 18290 21101 21102 21103 21104 21105 21106 21107 21401 21402 18293 21201 21202 21203 21204 21205 18294 21211 21212 21213 21214 21215; do
  if grep -qE "(127\\.0\\.0\\.1|0\\.0\\.0\\.0|\\[::\\]):$p[[:space:]]" <<<"$escuchando"; then
    echo "FALLA: quedó el puerto $p en escucha"; exit 1
  fi
done
# Latencia: una corrida verde no deja su evidencia; una que falla, sí. La falla: el binario no es un master.
rc=0
node sim/control_blocking.mjs --scenario command --connection-error > "$WORK/latencia.log" 2>&1 || rc=$?
[[ $rc == 0 ]] || { cat "$WORK/latencia.log"; echo "FALLA: latencia debía salir 0, salió $rc"; exit 1; }
evidencia=$(sed -n 's/^Evidencia: //p' "$WORK/latencia.log")
[[ -n $evidencia && ! -e $evidencia ]] || { echo "FALLA: la corrida verde dejó su evidencia en $evidencia"; exit 1; }
rc=0
node sim/control_blocking.mjs --scenario command --master .build/sim/cp_fake_devices.exe > "$WORK/latencia-falla.log" 2>&1 || rc=$?
[[ $rc == 1 ]] || { cat "$WORK/latencia-falla.log"; echo "FALLA: latencia debía salir 1, salió $rc"; exit 1; }
evidencia=$(sed -n 's/^Evidencia: //p' "$WORK/latencia-falla.log")
[[ -s $evidencia/report.json ]] || { echo "FALLA: la corrida que falló no dejó su evidencia"; exit 1; }
echo "cleanup: ok (E2E rc 1, web rc 37, latencia rc 0 y 1, PIDs terminados y puertos libres; $WORK)"
