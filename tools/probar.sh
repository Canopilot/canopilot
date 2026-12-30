#!/usr/bin/env bash
# Corre sólo las suites que corresponden a lo que cambió: contra la base (por defecto el merge-base con
# origin/main) más lo no commiteado. Suites: cpp = tools/test.sh · artefactos = build_web, embed_web y webs --check,
# nombres y eslint de la web (test/limpieza_test.mjs), los tests de node sin navegador y los chequeos livianos del CI
# (copias de Nodos, idioma del master, docs ES/EN, candidatos, probar e informe de la prueba larga)
# · build = sim/build.sh · web = sim/web_test.sh · e2e = sim/e2e.sh
# · latencia = sim/control_blocking.mjs (normal, timeout y error) · recetas = sim/recipes/run.sh
# · validar = tools/validar_recetas.sh (sólo si hay ESPHome)
# · sitio = tools/sitio.mjs y sim/sitio_test.mjs, sin los binarios de fábrica.
# Uso: bash tools/probar.sh [--plan] [--todo] [base]
#   --plan  imprime qué correría y sale, sin correr nada
#   --todo  corre todas las suites
# Sale 1 si alguna suite falla; 2 si está incompleta o el plan no se pudo determinar.
# Un archivo que no es doc y no encaja en ninguna regla corre todo.
# Logs en .build/probar/.
set -uo pipefail
cd "$(dirname "$0")/.."

PLAN=0
TODO=0
BASE=""
for a in "$@"; do
  case "$a" in
    --plan) PLAN=1 ;;
    --todo) TODO=1 ;;
    -*) echo "probar: opción desconocida: $a" >&2; exit 2 ;;
    *) BASE="$a" ;;
  esac
done

if [ -n "$BASE" ]; then
  git rev-parse --verify -q "$BASE^{commit}" >/dev/null || { echo "probar: no existe la base $BASE" >&2; exit 2; }
elif ! BASE=$(git merge-base HEAD origin/main 2>/dev/null); then
  echo "probar: sin origin/main no hay base: corro todo" >&2
  TODO=1
  BASE=HEAD
fi

# Qué suites necesita cada ruta. Las reglas van de la más específica a la más general.
suites_de() {
  case "$1" in
    *.md | docs/* | LICENSE) echo "" ;;
    test/web/* | web/*) echo "artefactos build web e2e latencia" ;;
    test/instalar_*_test.* | test/correr_pc_test.ps1) echo "artefactos" ;;
    test/*) echo "cpp" ;;
    components/cp_master/web_index_gz.h | components/cp_master/web_pwa_gz.h) echo "artefactos" ;;
    components/cp_core/*) echo "cpp build web e2e latencia" ;;
    components/*) echo "cpp" ;;
    third_party/* | tools/lib/*) echo "cpp build web e2e latencia recetas validar" ;;
    tools/test.sh) echo "cpp" ;;
    tools/build_web.mjs | tools/embed_web.mjs) echo "artefactos" ;;
    tools/validar_recetas.sh) echo "validar" ;;
    Nodos/*/web.html | artifacts/*/fuente.html | artifacts/_base/*) echo "artefactos" ;;
    Nodos/* | recipes/*) echo "recetas validar" ;;
    sitio/* | sim/sitio_test.mjs | tools/sitio.mjs | tools/sitio_grabar.mjs | tools/md_html.mjs) echo "sitio" ;;
    sim/recipes/*) echo "recetas" ;;
    sim/devices/*) echo "build web e2e latencia" ;;
    sim/*) echo "build web e2e latencia" ;;
    *) echo "TODO" ;;
  esac
}

SUITES="cpp artefactos build web e2e latencia recetas validar sitio"
declare -A WHY=()
# marcar <motivo> <suites>: la primera ruta que pide una suite queda como motivo.
marcar() {
  local s
  for s in $2; do
    [ -n "${WHY[$s]:-}" ] || WHY[$s]="$1"
  done
}

if [ "$TODO" = 1 ]; then marcar "--todo" "$SUITES"; fi
# La sustitución de procesos oculta rc de git: materializar primero o abortar el plan.
FILES=$(mktemp)
trap 'rm -f "$FILES"' EXIT
if ! git diff --name-only -z "$BASE" > "$FILES" || ! git ls-files --others --exclude-standard -z >> "$FILES"; then
  echo "probar: no se pudieron determinar los cambios" >&2
  exit 2
fi
n=0
while IFS= read -r -d '' f; do
  n=$((n + 1))
  s=$(suites_de "$f")
  if [ "$s" = "TODO" ]; then marcar "sin regla: $f" "$SUITES"; else marcar "$f" "$s"; fi
done < "$FILES"
# Los recorridos reales necesitan la sim compilada.
for s in web e2e latencia; do
  if [ -n "${WHY[$s]:-}" ] && [ -z "${WHY[build]:-}" ]; then WHY[build]="${WHY[$s]}"; fi
done

echo "probar: base $(git rev-parse --short "$BASE") · $n archivos cambiados"
if [ ${#WHY[@]} -eq 0 ]; then echo "probar: nada que correr"; exit 0; fi
for s in $SUITES; do
  if [ -n "${WHY[$s]:-}" ]; then printf '  %-8s por %s\n' "$s" "${WHY[$s]}"; fi
done
if [ "$PLAN" = 1 ]; then exit 0; fi

LOG=.build/probar
mkdir -p "$LOG"
rm -f "$LOG"/*.rc
FALLAS=0
OMITIDAS=0
# informar <suite> <rc> <segundos> <log> <patrón del resumen>: una línea por suite; si falla, sus líneas de error.
informar() {
  local res
  res=$(grep -E "$5" "$4" | tail -n 1)
  if [ "$2" -eq 0 ]; then
    echo "  ok     $1: ${res:-rc 0} · $3 s"
  else
    FALLAS=$((FALLAS + 1))
    echo "  FALLA  $1: rc $2 · $3 s · log $4"
    { grep -E 'error|Error|FALLA|fallaron|FAILED|no coincide' "$4" | head -n 8; tail -n 3 "$4"; } | sed 's/^/         /'
  fi
}

PY=python3; "$PY" -c '' 2>/dev/null || PY=python
export PYTHONIOENCODING=utf-8   # en Windows, la salida a un log no es UTF-8 y una «→» lo tira

# Una función por suite: escribe su log y sale con su código.
suite_cpp() { bash tools/test.sh; }
suite_artefactos() {
  local rc=0
  node tools/build_web.mjs --check || rc=$?
  node tools/embed_web.mjs --check || rc=$?
  "$PY" tools/webs.py --check || rc=$?
  node test/limpieza_test.mjs || rc=$?
  local t
  for t in test/nombres_js_test.mjs test/demo_shortcut_test.mjs test/ayuda_cultivo_test.js test/luces_descartar_test.js \
      test/candidato_test.mjs test/probar_test.mjs test/ota_web_test.mjs; do
    node "$t" || rc=$?
  done
  "$PY" tools/sincronizar_nodos.py --check || rc=$?
  "$PY" test/idioma_master_test.py || rc=$?
  "$PY" test/fabrica_test.py || rc=$?
  "$PY" tools/docs_en.py check || rc=$?
  for t in test/check-docs-*.sh; do [ -e "$t" ] || continue; bash "$t" || rc=$?; done
  "$PY" test/informe_prueba_test.py || rc=$?
  sh test/instalar_linux_test.sh || rc=$?
  # El instalador de la PC necesita PowerShell de Windows; en Linux no corre.
  if command -v powershell.exe >/dev/null 2>&1; then
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File test/instalar_pc_test.ps1 || rc=$?
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File test/correr_pc_test.ps1 || rc=$?
  fi
  return "$rc"
}
suite_build() { bash sim/build.sh; }
# web usa los binarios de build (.build/sim): build.sh no reenlaza un .exe al día, así que su llamada interna no pisa
# los .exe que e2e y latencia están corriendo.
suite_web() { SIM_OUT=.build/sim WEB_TEST_MASTER=${WEB_TEST_MASTER:-8193} WEB_TEST_BASE=${WEB_TEST_BASE:-9321} bash sim/web_test.sh; }
suite_e2e() { bash sim/e2e.sh; }
suite_latencia() {
  local rc=0
  node sim/control_blocking.mjs || rc=$?
  node sim/control_blocking.mjs --scenario command --timeout || rc=$?
  node sim/control_blocking.mjs --scenario command --connection-error || rc=$?
  return "$rc"
}
suite_recetas() { bash sim/recipes/run.sh; }
suite_validar() { bash tools/validar_recetas.sh; }
suite_sitio() { node tools/sitio.mjs --sin-firmware && node sim/sitio_test.mjs --sin-firmware; }

# correr <suite>: la corre a su log y deja «rc segundos» en $LOG/<suite>.rc.
correr() {
  local t0=$SECONDS rc=0
  "suite_$1" > "$LOG/$1.log" 2>&1 || rc=$?
  echo "$rc $((SECONDS - t0))" > "$LOG/$1.rc"
}
# omitir <suite> <motivo>: la marca como no corrida.
omitir() { echo "$2" > "$LOG/$1.omitida"; echo "- 0" > "$LOG/$1.rc"; }
rm -f "$LOG"/*.omitida

# En paralelo: cpp, artefactos, recetas, validar y sitio no comparten nada con el resto. web, e2e y latencia esperan a build
# y después corren juntas: cada una con sus puertos (web 8193+/9321+, e2e 18090/19101+, latencia efímeros) y su estado.
pids=()
[ -n "${WHY[build]:-}" ] && { correr build & pids+=("$!"); }
for s in cpp artefactos recetas sitio; do
  [ -n "${WHY[$s]:-}" ] && { correr "$s" & pids+=("$!"); }
done
if [ -n "${WHY[validar]:-}" ]; then
  if [ -x .venv/Scripts/esphome.exe ] || [ -x .venv/bin/esphome ] || command -v esphome >/dev/null; then
    correr validar & pids+=("$!")
  else
    omitir validar "no hay ESPHome (.venv/Scripts, .venv/bin ni en el PATH)"
  fi
fi
(
  if [ -n "${WHY[build]:-}" ]; then
    while [ ! -e "$LOG/build.rc" ]; do sleep 1; done
    read -r brc _ < "$LOG/build.rc"
  else
    brc=0
  fi
  hijos=()
  for s in web e2e latencia; do
    [ -n "${WHY[$s]:-}" ] || continue
    if [ "$brc" != 0 ]; then omitir "$s" "sim/build.sh falló"; continue; fi
    correr "$s" & hijos+=("$!")
  done
  for p in "${hijos[@]}"; do wait "$p"; done
) & pids+=("$!")
# Si cortan probar, no quedan suites corriendo: cada una para sus procesos con su propio trap.
trap 'kill "${pids[@]}" 2>/dev/null; wait; exit 130' INT
trap 'kill "${pids[@]}" 2>/dev/null; wait; exit 143' TERM

# Se informa en el orden de siempre, a medida que cada suite termina.
declare -A PATRON=([cpp]='^[0-9]+ tests: ' [artefactos]='al día' [build]='^ok ' [web]='^web: ' [e2e]='^e2e: '
  [latencia]='^command:|^history:' [recetas]='^sim-recipes: ' [validar]='^recetas: ' [sitio]='^sitio: ')
for s in $SUITES; do
  [ -n "${WHY[$s]:-}" ] || continue
  while [ ! -e "$LOG/$s.rc" ]; do sleep 1; done
  read -r rc segs < "$LOG/$s.rc"
  if [ -e "$LOG/$s.omitida" ]; then
    if [ "$s" = validar ]; then
      OMITIDAS=$((OMITIDAS + 1))
      echo "  omitida validar: $(cat "$LOG/$s.omitida")"
    else
      FALLAS=$((FALLAS + 1))
      echo "  FALLA  $s: omitida, $(cat "$LOG/$s.omitida")"
    fi
    continue
  fi
  informar "$s" "$rc" "$segs" "$LOG/$s.log" "${PATRON[$s]}"
done
wait

if [ "$FALLAS" -eq 0 ]; then
  if [ "$OMITIDAS" -gt 0 ]; then echo "probar: incompleta ($OMITIDAS omitida(s)) · $SECONDS s"; exit 2; fi
  echo "probar: ok · $SECONDS s"; exit 0
fi
echo "probar: $FALLAS con fallas · $SECONDS s"
exit 1
