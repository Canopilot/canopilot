#!/usr/bin/env bash
set -euo pipefail
out="$1"
awk '
  {
    sub(/\r$/, "")
    if ($0 == "// BEGIN API JOB SHARED LIFECYCLE METHODS") { active=1; next }
    if ($0 == "// END API JOB SHARED LIFECYCLE METHODS") { active=0; found=1; exit }
    if (active) print
  }
  END { if (!found) exit 1 }
' components/cp_master/cp_master.cpp > "$out/api_job_lifecycle_methods.inc"
test -s "$out/api_job_lifecycle_methods.inc"
if grep -Fq 'portMAX_DELAY' components/cp_master/cp_master.cpp; then
  echo 'el manejo de pedidos API no puede esperar con portMAX_DELAY' >&2
  exit 1
fi
