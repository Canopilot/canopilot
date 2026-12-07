#!/bin/sh
# Vigía del master Linux: lo corre canopilot-vigia.timer cada 30 s. systemd ya lo relanza si el proceso muere;
# esto cubre el master colgado: si el ping no contesta dos veces seguidas (1 min) o el tick lleva más de
# TICK_MAX_S sin avanzar, lo reinicia. Igual que el supervisor de Windows (correr.ps1).
PUERTO=${PUERTO:-8080}
TICK_MAX_S=${TICK_MAX_S:-120}
FALLAS=/run/canopilot-vigia.fallas

systemctl is-active --quiet canopilot-master || exit 0
r=$(curl -fsS -m 10 "http://127.0.0.1:$PUERTO/cp/api/ping" 2>/dev/null)
edad=$(printf '%s' "$r" | sed -n 's/.*"tick_age_ms":\([0-9]*\).*/\1/p')
if [ -z "$edad" ]; then
  n=$(( $(cat "$FALLAS" 2>/dev/null || echo 0) + 1 ))
  echo "$n" > "$FALLAS"
  [ "$n" -lt 2 ] && exit 0
  echo "vigía: el master no contesta el ping hace 1 min; lo reinicio" | systemd-cat -t canopilot-vigia
elif [ "$edad" -gt $((TICK_MAX_S * 1000)) ]; then
  echo "vigía: el tick lleva ${edad} ms sin avanzar; lo reinicio" | systemd-cat -t canopilot-vigia
else
  rm -f "$FALLAS"
  # Aviso de afuera, como en Windows: si latido.txt tiene una URL (un check de healthchecks.io con aviso a
  # Telegram), se la llama mientras el master contesta. Si se corta la luz o la red, deja de llegar.
  url=$(head -n 1 /var/lib/canopilot/latido.txt 2>/dev/null | tr -d '[:space:]')
  case "$url" in https://*) curl -fsS -m 10 -o /dev/null "$url" || true ;; esac
  exit 0
fi
rm -f "$FALLAS"
systemctl restart canopilot-master
