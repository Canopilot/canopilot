#!/usr/bin/env bash
# Lista los POST que escriben, desde el ruteo de components/cp_core (if (post && path == "...")),
# para que el test de la contraseña no dependa de una lista escrita a mano.
set -euo pipefail
out="$1"
tmp=$(mktemp)
awk '
  /if \(post &&/ {
    line = $0
    sub(/\r$/, "", line)
    if (line ~ /path == "/) {
      sub(/.*path == "/, "", line)
      sub(/".*/, "", line)
      print line
    } else if (line ~ /path/) {
      print "POST con path que no es un literal: " $0 > "/dev/stderr"
      exit 1
    }
  }
' components/cp_core/*.cpp > "$tmp"
n=$(grep -c . "$tmp" || true)
test "$n" -ge 40
for ruta in /cp/api/backup /cp/api/devices/confirm /cp/api/shortcut; do
  grep -qx "$ruta" "$tmp"
done
if sort "$tmp" | uniq -d | grep -q .; then
  echo "rutas POST repetidas" >&2
  sort "$tmp" | uniq -d >&2
  exit 1
fi
{
  echo "// Generado por test/extract-api-writes.sh desde components/cp_core/*.cpp. No editar."
  echo "static const char *const kEscrituras[] = {"
  sed 's/.*/  "&",/' "$tmp"
  echo "};"
  echo "static const int kEscriturasN = static_cast<int>(sizeof(kEscrituras) / sizeof(kEscrituras[0]));"
} > "$out/api-writes.inc"
rm -f "$tmp"
test -s "$out/api-writes.inc"
