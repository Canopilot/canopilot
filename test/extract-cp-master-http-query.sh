#!/usr/bin/env bash
set -euo pipefail
out="$1"
awk '
  /^void CpMaster::handleRequest\(/ { in_request=1 }
  in_request && /^  for \(const char \*param : \{/ { active=1; found++ }
  active { sub(/\r$/, ""); print }
  active && /^  }$/ { closed=1; exit }
  END { if (found != 1 || !closed) exit 1 }
' components/cp_master/cp_master.cpp > "$out/cp_master_http_query.inc"
test -s "$out/cp_master_http_query.inc"
