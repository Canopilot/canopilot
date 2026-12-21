#!/usr/bin/env bash
set -euo pipefail
out="$1"

# Las protecciones son number del nodo (id(x).state): la lambda se extrae sin substituciones y el test fija cada valor.
# La escritura del relé es de la placa: el test la reemplaza por rele_escribir, que puede no confirmar.
extract_valve() {
  local recipe="$1" mark="$2" file="$3" pump="${4:-false}" zone="${5:-}"
  awk -v mark="$mark" '
    { sub(/\r$/, ""); }
    !active && index($0,mark) { match($0,/[^ ]/); indent=RSTART-1; active=1; }
    active {
      if ($0 !~ /^[ ]*$/) { match($0,/[^ ]/); if (RSTART-1<indent) exit; print substr($0,indent+1); }
    }
  ' "$recipe" | sed -e "s|\${escritura_bomba}|return rele_escribir(id(bomba_rele), energized);|g" \
    -e "s|\${escritura}|return rele_escribir(id(zona\${n}_rele), energized);|g" \
    -e "s/\${bomba_sin_valvulas}/$pump/g" -e "s/\${n}/$zone/g" > "$out/$file"
  test -s "$out/$file"
}

# Estado que ve el master: la lambda de una línea del switch, elegida por su id.
extract_state() {
  awk -v target="$2" '
    { sub(/\r$/, ""); }
    $1 == "id:" { active = ($2 == target); }
    active && /^ *lambda: / { sub(/^ *lambda: */, ""); print; found = 1; exit; }
    END { if (!found) exit 2; }
  ' "$1" | sed -e "s/\${n}/${4:-}/g" > "$out/$3"
  test -s "$out/$3"
}

for name in riego; do
  recipe="Nodos/Riego/riego.yaml"
  default_pump=$(awk '/^  bomba_sin_valvulas:/ { gsub(/"/,"",$2); print $2; exit; }' "$recipe")
  [[ "$default_pump" == false ]]
  # Cada zona es zonas/zona.yaml incluido con vars n y pin; las de la lista del WROOM, en orden.
  zona="Nodos/Riego/zonas/zona.yaml"
  zones=$(grep -ho 'vars: {n: "[0-9]*"' Nodos/Riego/zonas/wroom.yaml | grep -o '[0-9]*' | tr '\n' ' ')
  [[ "$zones" == "1 2 3 4 5 6 " ]]
  for zone in $zones; do
    extract_valve "$zona" "// Tope local: apertura de zona." "$name-on$zone.inc" false "$zone"
    extract_valve "$zona" "// Tope local: cierre de zona." "$name-off$zone.inc" false "$zone"
    extract_valve "$zona" "// Tope local: corte de zona." "$name-tick$zone.inc" false "$zone"
  done
  extract_valve "$recipe" '// Tope local: ráfaga y descanso de la bomba.' "$name-tick.inc"
  extract_valve "$recipe" '// Tope local: permiso de bomba.' "$name-pump.inc" "$default_pump"
  extract_valve "$recipe" '// Tope local: permiso de bomba.' "$name-pump-alone.inc" true
  extract_valve "$recipe" '// Tope local: apagado de bomba.' "$name-pump-off.inc"
  extract_state "$recipe" bomba "$name-pump-state.inc"
  extract_state "$zona" 'zona${n}' "$name-state1.inc" 1
done

# OFF por no_data del controlador contra el mínimo prendido real de la salida.
extract_valve recipes/packages/cp-salida.yaml '// Tiempo real, no ticks:' salida-no-data.inc
sed -i -e 's/${min_prendido}/300/g' -e 's/${min_apagado}/0/g' \
  -e 's/${max_prendido}/0/g' -e 's/${descanso}/0/g' -e 's/${piso}/0/g' \
  -e 's/${apagar}/return id(salida_rele).common_write(false);/g' \
  -e 's/${prender}/return id(salida_rele).common_write(true);/g' "$out/salida-no-data.inc"

# Luz de Potencia: cuerpos C++ reales, sin duplicar la decision del respaldo en el test.
lamparas=recipes/packages/cp-lamparas.yaml
extract_valve "$lamparas" 'id(salida${l1}_rele).set_lamp_permission' lamparas-boot.inc
extract_valve "$lamparas" '// Permiso del latido de este arranque' lamparas-on.inc
extract_valve "$lamparas" '// Luz sin master:' lamparas-tick.inc
sed -i -e 's/${l1}/1/g' -e 's/${l2}/2/g' -e 's/${l3}/3/g' -e 's/${l4}/4/g' "$out/lamparas-boot.inc" "$out/lamparas-tick.inc"

# Las write_action son lambdas inline: se eligen por el id de la salida, no por su implementacion.
for channel in 1 2 3 4; do
  awk -v target="lampara$channel" '
    { sub(/\r$/, ""); }
    $1 == "id:" { active = ($2 == target); }
    active && /- lambda:/ {
      sub(/^ *- lambda: */, "");
      if ($0 == "|-" || $0 == "|") exit 2;
      print; found = 1; exit;
    }
    END { if (!found) exit 2; }
  ' "$lamparas" | sed -e 's/${l1}/1/g' -e 's/${l2}/2/g' -e 's/${l3}/3/g' -e 's/${l4}/4/g' > "$out/lamparas-write$channel.inc"
  test -s "$out/lamparas-write$channel.inc"
done

# OFF tiene acciones ESPHome fuera de lambdas. Traduccion limitada y estricta: cualquier accion nueva
# obliga a ampliar este adaptador, en lugar de ignorarla y dar un verde falso.
awk '
  { sub(/\r$/, ""); }
  $1 == "id:" { selected = ($2 == "lamparas"); }
  selected && /^    turn_off_action:/ { active = 1; next; }
  active {
    if ($0 ~ /^  - / || $0 ~ /^[^ #]/) exit;
    if ($0 ~ /^ *#/ || $0 ~ /^ *$/) next;
    if ($0 ~ /^      - script.stop: /) { print "id(" $3 ").stop();"; count++; next; }
    if ($0 ~ /^      - output.turn_off: /) { print "id(" $3 ").turn_off();"; count++; next; }
    if ($0 ~ /^      - lambda: /) { sub(/^      - lambda: /, ""); print; count++; next; }
    exit 2;
  }
  END { if (count != 7) exit 2; }
' "$lamparas" > "$out/lamparas-off.inc"
test -s "$out/lamparas-off.inc"

extract_valve recipes/packages/cp-potencia-dim.yaml 'if (id(cp_nodo).light_can_start()) id(luces_dim).turn_on()' potencia-dim-on.inc
extract_valve recipes/packages/cp-potencia-dim.yaml 'auto call = id(luces_dim).turn_off();' potencia-dim-off.inc
extract_valve recipes/packages/cp-potencia-dim.yaml '// Dimmer: filtrar' potencia-dim-write.inc
extract_valve recipes/packages/cp-potencia-dim.yaml '// Dimmer: aplicar' potencia-dim-tick.inc
