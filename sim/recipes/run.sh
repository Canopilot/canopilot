#!/usr/bin/env bash
# Simulación en host de las barreras que viven en lambdas de las recetas. La lambda se extrae del yaml
# tal cual (awk, como test/extract-recipes.sh), se incluye en un simulador y se corren sus escenarios. Las predicciones
# están escritas arriba de cada simulador.
# Los topes son number del nodo: el simulador los fija (riego_sim.cpp), no dependen del valor de fábrica de la receta.
# Uso: bash sim/recipes/run.sh
set -euo pipefail
cd "$(dirname "$0")/../.."

source tools/lib/compilar.sh
cp_cxx_elegir
# Avisos falsos de g++ 13 (pca9554_caliente, con -Werror): se apagan sólo fuera de MinGW.
AVISOS=()
[ "$CP_MINGW" = 1 ] || AVISOS=(-Wno-format-truncation -Wno-maybe-uninitialized)
OUT=.build/sim-recipes
mkdir -p "$OUT"
fails=0
# Igual que test/extract-recipes.sh: extracción textual, sin depender del Python de ESPHome.
x() {
  local recipe="$1" marker="$2" dest="$3"
  shift 3
  local pulse_ms
  pulse_ms=$(awk '/^  co2_pulso_max_ms:/ { gsub(/"/, "", $2); print $2; exit; }' "$recipe")
  awk -v marker="$marker" -v overrides="$*" -v pulse_ms="$pulse_ms" '
    BEGIN { if (pulse_ms != "") subval["co2_pulso_max_ms"]=pulse_ms; n=split(overrides,a," "); for(i=1;i<=n;i++) { split(a[i],kv,"="); subval[kv[1]]=kv[2]; } }
    { sub(/\r$/, ""); }
    !active && index($0,marker) { match($0,/[^ ]/); indent=RSTART-1; active=found=1; }
    active {
      if ($0 !~ /^[ ]*$/) { match($0,/[^ ]/); if (RSTART-1<indent) exit; line=substr($0,indent+1); }
      else line="";
      while (match(line,/\$\{[A-Za-z0-9_]+\}/)) {
        key=substr(line,RSTART+2,RLENGTH-3);
        if (key == "apagar" && !(key in subval)) subval[key] = "id(salida${n}_rele).turn_off(); return true;";
        if (key == "prender" && !(key in subval)) subval[key] = "id(salida${n}_rele).turn_on(); return true;";
        if (key == "escritura" && !(key in subval)) subval[key] = "return rele_escribir(id(zona${n}_rele), energized);";
        if (key == "escritura_bomba" && !(key in subval)) subval[key] = "return rele_escribir(id(bomba_rele), energized);";
        if (!(key in subval)) { print "substitution faltante: " key > "/dev/stderr"; bad=1; exit; }
        line=substr(line,1,RSTART-1) subval[key] substr(line,RSTART+RLENGTH);
      }
      sub(/^lambda: /,"",line);
      print line;
    }
    END { if (!found || bad) exit 1; }
  ' "$recipe" > "$dest"
}
restore() {
  local recipe="$1" dest="$2"
  shift 2
  : > "$dest"
  for name in "$@"; do
    awk -v name="$name" '
      BEGIN { key=name; sub(/salida1_/,"salida${n}_",key); value="false"; }
      /^  - id:/ { active=($3==key); if (active) found=1; }
      /^[^ ]/ { active=0; }
      active && /^    restore_value: true/ { value="true"; }
      END { if (!found) exit 1; print "constexpr bool restore_" name " = " value ";"; }
    ' "$recipe" >> "$dest"
  done
}

# Potencia: perfiles y dosis reales en el runner portable (también desde PowerShell).
if [ -x .venv/Scripts/python.exe ]; then PYTHON=.venv/Scripts/python.exe
elif [ -x .venv/bin/python ]; then PYTHON=.venv/bin/python
else PYTHON=python3
fi
"$PYTHON" Nodos/Potencia/tests/probar_perfiles.py || fails=$((fails + 1))

# Clima: protocolo de la sonda, sonda, calibración y alarma de CO2, y el riel de 5 V (lo mismo que Nodos/Clima/tests/probar.ps1
# salvo check_codegen, que necesita Clima compilado).
for t in probe_test co2_probe_test co2_calib_test co2_alarm_test; do
  echo "== clima $t"
  { "$CXX" "${AVISOS[@]}" -std=c++17 -Wall -Wextra -Werror "Nodos/Clima/tests/$t.cpp" -o "$OUT/clima_$t.exe" && "$OUT/clima_$t.exe"; } || fails=$((fails + 1))
done
"$PYTHON" Nodos/Clima/tests/check_riel5v.py || fails=$((fails + 1))

# Aire: envío y transmisión reales, incluso bloqueo durante el barrido.
# AIRE_YAML permite correr el mismo arnés contra otra versión del yaml (p. ej. git show HEAD:...).
AIRE_YAML="${AIRE_YAML:-Nodos/Aire/aire.yaml}"
x "$AIRE_YAML" "// Aire: enviar sólo por el protocolo elegido" "$OUT/aire_enviar.inc"
x "$AIRE_YAML" "// Aire: transmitir" "$OUT/aire_transmitir.inc"
x "$AIRE_YAML" "// Aire: paso búsqueda" "$OUT/aire_buscar_paso.inc"
x "$AIRE_YAML" "// Aire: elegir candidatos" "$OUT/aire_elegir.inc"
x "$AIRE_YAML" "// A protocol change" "$OUT/aire_protocolo.inc"
x "$AIRE_YAML" "// Aire: cancelar búsqueda." "$OUT/aire_cancelar.inc"
x "$AIRE_YAML" "if (!id(aire_listo)) return;" "$OUT/aire_tipo_actualizar.inc"
"$CXX" "${AVISOS[@]}" -std=c++17 -Wall -Wextra -Werror -O2 -I"$OUT" sim/recipes/aire_sim.cpp -o "$OUT/aire_sim.exe"
echo "== aire"
"$OUT/aire_sim.exe" || fails=$((fails + 1))

# Riego (tope de bomba y mínimo abierta de las Imperium): sólo en riego.
if [ -f Nodos/Riego/riego.yaml ]; then
  x Nodos/Riego/riego.yaml "// Tope local: ráfaga y descanso de la bomba." "$OUT/riego_interval.inc"
  x Nodos/Riego/riego.yaml "// Tope local: permiso de bomba." "$OUT/riego_bomba_on.inc" bomba_sin_valvulas=true
  # Cada zona es Nodos/Riego/zonas/zona.yaml con su n; el simulador usa las zonas 1 y 2.
  for z in 1 2; do
    x Nodos/Riego/zonas/zona.yaml "// Tope local: apertura de zona." "$OUT/riego_zona${z}_on.inc" n=$z
    x Nodos/Riego/zonas/zona.yaml "// Tope local: cierre de zona." "$OUT/riego_zona${z}_off.inc" n=$z
    x Nodos/Riego/zonas/zona.yaml "// Tope local: corte de zona." "$OUT/riego_zona${z}_tick.inc" n=$z
  done
  x Nodos/Riego/riego.yaml "// Tope local: apagado de bomba." "$OUT/riego_bomba_off.inc"
  # Flotantes por placa: la lambda de riego.yaml con los pines de cada receta (riego_sim.cpp corre el escenario F en cada una).
  pines=() placas=()
  for r in riego riego-c3 riego-s3 riego-s3-6ch; do
    [ -f "Nodos/Riego/$r.yaml" ] || continue
    bajo=$(awk '/^  pin_sol_bajo:/ { gsub(/"/, "", $2); print $2; exit }' "Nodos/Riego/$r.yaml")
    corte=$(awk '/^  pin_sol_corte:/ { gsub(/"/, "", $2); print $2; exit }' "Nodos/Riego/$r.yaml")
    if [ -z "$bajo" ] || [ -z "$corte" ]; then echo "riego: $r sin pin_sol_bajo/pin_sol_corte" >&2; exit 1; fi
    x Nodos/Riego/riego.yaml "// Flotantes del tanque de solución (GPIO" "$OUT/riego_flotantes_$r.inc" pin_sol_bajo="$bajo" pin_sol_corte="$corte"
    pines+=("$bajo" "$corte") placas+=("$r:$bajo:$corte")
  done
  {
    printf '%s\n' "${pines[@]}" | sort -un | awk '{ print "constexpr gpio_num_t GPIO_NUM_" $1 " = " $1 ";" }'
    for p in "${placas[@]}"; do
      IFS=: read -r r bajo corte <<< "$p"
      printf 'static void flotantes_%s() {\n#include "riego_flotantes_%s.inc"\n}\n' "${r//-/_}" "$r"
    done
    echo "static const Placa placas[] = {"
    for p in "${placas[@]}"; do
      IFS=: read -r r bajo corte <<< "$p"
      printf '  {"%s", %s, %s, flotantes_%s},\n' "$r" "$bajo" "$corte" "${r//-/_}"
    done
    echo "};"
  } > "$OUT/riego_placas.inc"
  restore Nodos/Riego/riego.yaml "$OUT/riego_restore.inc" bomba_en_tope zona_bloqueada
  # ESPHome: un template switch sin restore_mode DISABLED (ALWAYS_OFF por defecto) corre su turn_off_action al arrancar.
  awk '/^[^ #]/ { d = $1 }
       d == "switch:" && /^  - / { s = "" }
       d == "switch:" && /^    id: / { s = $2; dis[s] = 0 }
       d == "switch:" && s != "" && /^    restore_mode: DISABLED/ { dis[s] = 1 }
       END { if (!("bomba" in dis) || !("zona${n}" in dis)) exit 1;
             print "constexpr bool boot_off_bomba = " (dis["bomba"] ? "false" : "true") ";";
             for (z = 1; z <= 2; z++) print "constexpr bool boot_off_zona" z " = " (dis["zona${n}"] ? "false" : "true") ";" }' \
    Nodos/Riego/riego.yaml Nodos/Riego/zonas/zona.yaml >> "$OUT/riego_restore.inc"
  "$CXX" "${AVISOS[@]}" -std=c++17 -Wall -Wextra -Werror -O2 -I"$OUT" sim/recipes/riego_sim.cpp -o "$OUT/riego_sim.exe"
  echo "== riego"
  "$OUT/riego_sim.exe" || fails=$((fails + 1))
else
  echo "riego: no está Nodos/Riego/riego.yaml, se saltea"
fi

echo "== salida del rol aire en Nodos/Aire/aire.yaml"
ps=pwsh
command -v pwsh >/dev/null 2>&1 || ps=powershell
"$ps" -NoProfile -ExecutionPolicy Bypass -File test/aire-outlet-recipe.ps1 || fails=$((fails + 1))

echo "sim-recipes: $fails con fallas"
[ "$fails" -eq 0 ]
