#!/usr/bin/env bash
# Valida el esquema de las recetas con el ESPHome del proyecto (`esphome config`, sin compilar: segundos por receta).
# Por qué: un componente que cambia su esquema (p. ej. `tipo` obligatorio en cp_node.outputs) rompe las
# recetas propias (`mi-*`, que git ignora) sin que ninguna batería avise.
# ESPHome: .venv/Scripts/esphome.exe (Windows), .venv/bin/esphome, o el esphome del PATH (CI).
# Corre en una copia temporal de components/, recipes/ y Nodos/ con recipes/secrets.example.yaml como secrets.yaml
# en cada carpeta: el secrets.yaml real no se lee ni se toca.
# Uso: bash tools/validar_recetas.sh [recipes/x.yaml Nodos/y/z.yaml ...]   (sin argumentos: recipes/*.yaml y Nodos/*/*.yaml)
# Imprime una línea por receta y, si falla, sólo las líneas de error. El log completo queda en .build/config/.
set -uo pipefail
cd "$(dirname "$0")/.."
raiz=$PWD
esphome=
for c in .venv/Scripts/esphome.exe .venv/bin/esphome; do
  [ -x "$c" ] && { esphome=$raiz/$c; break; }
done
[ -n "$esphome" ] || esphome=$(command -v esphome) || { echo "falta el ESPHome: .venv/Scripts/esphome.exe, .venv/bin/esphome o esphome en el PATH"; exit 2; }
ejemplo=$raiz/recipes/secrets.example.yaml
[ -f "$ejemplo" ] || { echo "falta $ejemplo"; exit 2; }
mkdir -p .build/config
# Las recetas de Nodos/ compilan contra su copia en comun/: se regenera antes de validar.
py=python; for c in .venv/Scripts/python.exe .venv/bin/python; do [ -x "$c" ] && { py=$c; break; }; done
"$py" tools/sincronizar_nodos.py > /dev/null || { echo "falló tools/sincronizar_nodos.py"; exit 2; }
recetas=("$@")
[ ${#recetas[@]} -gt 0 ] || recetas=(recipes/*.yaml Nodos/*/*.yaml)

# Copia temporal con el árbol tal cual: las de recipes/ incluyen ../components; las de Nodos/, su comun/.
# Sin .esphome: los builds suman miles de carpetas y el cp de abajo tardaba más de 10 min.
tmp=$(mktemp -d) || exit 2
trap 'rm -rf "$tmp"' EXIT
tar -cf - --exclude='secrets*.yaml' --exclude='.esphome' --exclude='__pycache__' components recipes Nodos | tar -xf - -C "$tmp" || { echo "no se pudo copiar el árbol"; exit 2; }
find "$tmp/recipes" "$tmp/Nodos" -type d | while IFS= read -r d; do cp "$ejemplo" "$d/secrets.yaml"; done
cd "$tmp" || exit 2

fallas=0
# validar <nombre> <receta> [-s clave valor ...]
validar() {
  local n=$1 r=$2; shift 2
  # Las que no traen master_ip: va una IP de documentación, como en compile_all.ps1.
  local sub=("$@")
  grep -q '^  master_ip:' "$r" || sub+=(-s master_ip 192.0.2.1)
  # cp_components_path no se inyecta: la receta lo trae (o lo hereda) o no compila fuera de acá.
  if timeout 300 "$esphome" "${sub[@]}" config "$r" > "$raiz/.build/config/$n.log" 2>&1; then
    echo "ok    $n"
  else
    echo "FALLA $n"
    # Sólo el bloque de error, nunca el volcado de la config (trae la WiFi aunque oculte los !secret).
    grep -i -A1 "expected\|invalid\|required\|not a valid\|unknown\|error" "$raiz/.build/config/$n.log" | grep -iv "password\|ssid\|key:" | head -12
    fallas=$((fallas + 1))
  fi
}
for r in "${recetas[@]}"; do
  case "$(basename "$r")" in secrets*) continue ;; esac
  n=$(basename "$r" .yaml)
  validar "$n" "$r"
  # Una receta que elige la placa con la substitution modelo (la Cámara) se valida también con cada uno de los otros
  # archivos de su carpeta modelos/: el de fábrica ya pasó arriba.
  defecto=$(sed -n 's/^  modelo: *\(modelos\/[^[:space:]]*\).*/\1/p' "$r")
  [ -n "$defecto" ] || continue
  for m in "$(dirname "$r")"/modelos/*.yaml; do
    case "$(basename "$m")" in secrets*) continue ;; esac
    [ "modelos/$(basename "$m")" = "$defecto" ] && continue
    validar "$n-$(basename "$m" .yaml)" "$r" -s modelo "modelos/$(basename "$m")"
  done
done
echo "recetas: $fallas con fallas"
[ "$fallas" -eq 0 ]
