#!/usr/bin/env bash
# Cuarto simulado para mirar la web: acelerado y con el clima moviéndose solo (temperatura y humedad al azar, dentro
# de valores de cuarto). Queda en http://127.0.0.1:8095/cp/ hasta Ctrl+C. A 60×, 6 h de historia tardan 6 min.
# Uso: bash sim/vivo.sh [VELOCIDAD=60] [SEMILLA=1]   (antes: bash sim/build.sh). La misma semilla repite el clima.
set -uo pipefail
cd "$(dirname "$0")/.."
SIM_VELOCIDAD=${1:-60}
SIM_DERIVA=${2:-1}
source sim/cuarto.sh
cuarto_arrancar 8095 9131 >/dev/null
trap cuarto_parar EXIT
cuarto_esperar || exit 1
echo "Cuarto en http://$H:$M/cp/ (velocidad ${SIM_VELOCIDAD}×, semilla $SIM_DERIVA). Ctrl+C para cortar."
wait "$MAS"
