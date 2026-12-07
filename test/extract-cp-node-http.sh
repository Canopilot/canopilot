#!/usr/bin/env bash
set -euo pipefail
out="$1"
awk '
  /^void CpNode::handleBody\(/ { active=1 }
  active && /^void CpNode::dump_config\(\)/ { exit }
  active { sub(/\r$/, ""); print }
' components/cp_node/cp_node.cpp > "$out/cp_node_http_handlers.inc"
test -s "$out/cp_node_http_handlers.inc"
