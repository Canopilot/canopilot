#!/bin/sh
# tools/linux-master/instalar.sh sin tocar el sistema: CANOPILOT_RAIZ lo manda a una carpeta temporal y los comandos
# del equipo (systemctl, curl, id, chown, uname, df...) son programas de juguete en un PATH de prueba. curl contesta
# el ping sólo si existe el archivo «escucha»; systemctl anota lo que le piden.
# Uso: sh test/instalar_linux_test.sh [otro-instalar.sh]
cd "$(dirname "$0")/.." || exit 1
INSTALADOR=${1:-$PWD/tools/linux-master/instalar.sh}
LM=$PWD/tools/linux-master
T=$(mktemp -d)
trap 'rm -rf "$T"' EXIT
mkdir -p "$T/bin" "$T/raiz/etc/systemd/system" "$T/datos"

cat > "$T/bin/systemctl" <<'EOF'
#!/bin/sh
echo "$*" >> "$T/systemctl.log"
EOF
cat > "$T/bin/curl" <<'EOF'
#!/bin/sh
[ -e "$T/escucha" ] && { echo '{"ok":true}'; exit 0; }
exit 7
EOF
cat > "$T/bin/id" <<'EOF'
#!/bin/sh
case "$*" in "-u") echo 0 ;; "-u canopilot") echo 998 ;; esac
exit 0
EOF
cat > "$T/bin/uname" <<'EOF'
#!/bin/sh
echo x86_64
EOF
cat > "$T/bin/df" <<'EOF'
#!/bin/sh
printf 'S\n/dev/sda1\n'
EOF
cat > "$T/bin/hostname" <<'EOF'
#!/bin/sh
echo 192.168.0.5
EOF
for c in useradd chown timedatectl; do printf '#!/bin/sh\nexit 0\n' > "$T/bin/$c"; done
chmod +x "$T"/bin/*

fallas=0
paquete() {  # paquete <contenido del binario>
  rm -rf "$T/pkg"; mkdir -p "$T/pkg/web"
  cp "$LM/vigia.sh" "$LM"/canopilot-*.service "$LM/canopilot-vigia.timer" "$T/pkg/"
  cp "$INSTALADOR" "$T/pkg/instalar.sh"
  echo "$1" > "$T/pkg/cp_master_host-x86_64"
  echo "web $1" > "$T/pkg/web/index.html"
}
instalar() {  # instalar <contenido del binario>; deja la salida en $T/salida y el código en $RC
  paquete "$1"
  : > "$T/systemctl.log"
  (cd "$T/pkg" && T=$T PATH="$T/bin:$PATH" CANOPILOT_RAIZ="$T/raiz" ESPERA_PING=2 \
    sh ./instalar.sh --datos "$T/datos" --puerto 18080 > "$T/salida" 2>&1)
  RC=$?
}
bien() { echo "ok     $1"; }
mal() { echo "FALLA  $1"; sed 's/^/       /' "$T/salida" | tail -n 8; fallas=$((fallas + 1)); }
OPT=$T/raiz/opt/canopilot-master

# 1. Nadie contesta el ping: no dice «Listo» y sale con error.
rm -f "$T/escucha"
instalar v1
if [ "$RC" != 0 ] && ! grep -q '^Listo' "$T/salida" && grep -q 'no contesta' "$T/salida"; then bien "sin ping: error y sin «Listo»"; else mal "sin ping: salió $RC o dijo Listo"; fi

# 2. Contesta: Listo, y sin-contestar se borra.
touch "$T/escucha"
instalar v1
if [ "$RC" = 0 ] && grep -q '^Listo' "$T/salida" && [ ! -e "$OPT/sin-contestar" ]; then bien "con ping: Listo"; else mal "con ping: salió $RC"; fi

# 3. Una versión que no contesta, instalada dos veces, no pisa anterior/ (la última que anduvo).
rm -f "$T/escucha"
instalar v2
instalar v3
if [ "$(cat "$OPT/anterior/cp_master_host" 2>/dev/null)" = v1 ]; then bien "dos versiones rotas: anterior/ sigue siendo la que anduvo"; else mal "anterior/ tiene «$(cat "$OPT/anterior/cp_master_host" 2>/dev/null)» y tendría que ser v1"; fi
touch "$T/escucha"
instalar v4
instalar v5
if [ "$(cat "$OPT/anterior/cp_master_host" 2>/dev/null)" = v4 ]; then bien "una que contestó se guarda en anterior/"; else mal "anterior/ tiene «$(cat "$OPT/anterior/cp_master_host" 2>/dev/null)» y tendría que ser v4"; fi

# 4. Un fallo entre parar y arrancar no deja el servicio parado.
paquete v6
rm "$T/pkg/vigia.sh"
: > "$T/systemctl.log"
(cd "$T/pkg" && T=$T PATH="$T/bin:$PATH" CANOPILOT_RAIZ="$T/raiz" ESPERA_PING=2 sh ./instalar.sh --datos "$T/datos" --puerto 18080 > "$T/salida" 2>&1)
RC=$?
ultimo=$(grep -E '^(stop|start) canopilot-master' "$T/systemctl.log" | tail -n 1)
if [ "$RC" != 0 ] && [ "$ultimo" = "start canopilot-master" ]; then bien "falla a mitad: el servicio vuelve a arrancar"; else mal "falla a mitad: rc $RC, lo último fue «$ultimo»"; fi

[ "$fallas" = 0 ] && echo "instalar_linux_test: ok" || { echo "instalar_linux_test: $fallas fallas"; exit 1; }
