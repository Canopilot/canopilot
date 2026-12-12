#!/bin/sh
# Instala o actualiza el master de Canopilot en Linux (Raspberry Pi OS, Debian, Ubuntu: cualquiera con systemd).
# Conserva la config (/var/lib/canopilot/estado) y los datos. Correr desde la carpeta descomprimida:
#
#   sudo ./instalar.sh                          datos en /var/lib/canopilot/datos
#   sudo ./instalar.sh --datos /mnt/usb/datos   datos en un pendrive o disco USB (recomendado en una Pi)
#   sudo ./instalar.sh --tailscale              además instala Tailscale, para entrar desde el celu afuera de casa
#   sudo ./instalar.sh --puerto 8080            puerto de la web (8080 por defecto)
#
# Las opciones se pueden juntar. Al actualizar, --datos y --puerto que no se repiten quedan como estaban.
# Para desinstalar: sudo ./instalar.sh --desinstalar (no borra datos ni config).
set -eu

DATOS=
PUERTO=
TAILSCALE=0
DESINSTALAR=0
while [ $# -gt 0 ]; do
  case "$1" in
    --datos) DATOS=$2; shift 2 ;;
    --puerto) PUERTO=$2; shift 2 ;;
    --tailscale) TAILSCALE=1; shift ;;
    --desinstalar) DESINSTALAR=1; shift ;;
    *) echo "opción desconocida: $1 (mirá el encabezado de instalar.sh)" >&2; exit 2 ;;
  esac
done

[ "$(id -u)" = 0 ] || { echo "Correlo con sudo: sudo $0 $*" >&2; exit 1; }
command -v systemctl >/dev/null || { echo "Hace falta un Linux con systemd (Raspberry Pi OS, Debian, Ubuntu)." >&2; exit 1; }
cd "$(dirname "$0")"

# Una instalación anterior deja --datos y --puerto en su servicio: lo que no se repite queda como estaba.
UNIDAD=/etc/systemd/system/canopilot-master.service
if [ -f "$UNIDAD" ]; then
  [ -n "$DATOS" ] || DATOS=$(sed -n 's/.* --data \([^ ]*\).*/\1/p' "$UNIDAD")
  [ -n "$PUERTO" ] || PUERTO=$(sed -n 's/.* --port \([0-9]*\).*/\1/p' "$UNIDAD")
fi
DATOS=${DATOS:-/var/lib/canopilot/datos}
PUERTO=${PUERTO:-8080}

if [ "$DESINSTALAR" = 1 ]; then
  systemctl disable --now canopilot-vigia.timer canopilot-master 2>/dev/null || true
  rm -f /etc/systemd/system/canopilot-master.service /etc/systemd/system/canopilot-vigia.service /etc/systemd/system/canopilot-vigia.timer
  systemctl daemon-reload
  rm -rf /opt/canopilot-master
  echo "Desinstalado. La config queda en /var/lib/canopilot/estado y los datos en $DATOS."
  exit 0
fi

case "$DATOS" in /*) ;; *) echo "--datos tiene que ser una ruta absoluta (\"$DATOS\" no lo es)" >&2; exit 2 ;; esac
case "$PUERTO" in '' | *[!0-9]*) echo "--puerto tiene que ser un número" >&2; exit 2 ;; esac

# El paquete trae un binario por arquitectura; el que no corre acá ni se copia.
case "$(uname -m)" in
  aarch64 | arm64) BIN=cp_master_host-arm64 ;;
  x86_64 | amd64) BIN=cp_master_host-x86_64 ;;
  *) echo "Arquitectura $(uname -m) sin binario: hace falta un sistema de 64 bits (en una Pi: Raspberry Pi OS 64-bit, Pi 3 o más nueva)." >&2; exit 1 ;;
esac
[ -f "$BIN" ] || { echo "Falta $BIN en esta carpeta: ¿se descomprimió entero el paquete?" >&2; exit 1; }
command -v curl >/dev/null || { echo "Instalo curl (lo usan Telegram y el vigía)..."; apt-get install -y curl; }

# El master corre con un usuario de sistema, sin sudo ni login. Si «canopilot» ya es una persona que entra al
# equipo (en una Pi suele tener sudo sin clave), correrlo como ella le daría todo el equipo: no se instala.
if id canopilot >/dev/null 2>&1; then
  if [ "$(id -u canopilot)" -ge 1000 ]; then
    echo "Ya hay un usuario «canopilot» con el que se entra a este equipo. El master corre con un usuario propio, sin" >&2
    echo "permisos, que también se llama canopilot: entrá con otro usuario, borrá ese (sudo deluser canopilot) y" >&2
    echo "volvé a correr el instalador." >&2
    exit 1
  fi
else
  useradd --system --home-dir /var/lib/canopilot --shell /usr/sbin/nologin canopilot
fi
mkdir -p /var/lib/canopilot/estado "$DATOS"
# Recursivo: si el usuario cambió de número (otro equipo, una instalación vieja), lo de adentro también es suyo.
chown -R canopilot:canopilot /var/lib/canopilot "$DATOS"

# Datos en la microSD del sistema: funciona, pero se avisa (y la web lo muestra siempre).
dev=$(df --output=source "$DATOS" 2>/dev/null | tail -n 1)
case "$dev" in
  /dev/mmcblk*)
    echo
    echo "AVISO: los datos van a la microSD donde arranca el sistema ($dev)."
    echo "  Un corte de luz puede dañarla y el master no vuelve a arrancar. Funciona igual, pero conviene"
    echo "  un pendrive o disco USB: sudo ./instalar.sh --datos /mnt/usb/canopilot (ver la guía)."
    echo ;;
esac

# Sin config previa es una instalación nueva: arranca con la contraseña de fábrica.
NUEVA=1
[ -f /var/lib/canopilot/estado/settings.json ] && NUEVA=0
systemctl stop canopilot-master 2>/dev/null || true
mkdir -p /opt/canopilot-master/web
install -m 755 "$BIN" /opt/canopilot-master/cp_master_host
install -m 644 web/index.html /opt/canopilot-master/web/index.html
install -m 755 vigia.sh /opt/canopilot-master/vigia.sh
sed -e "s|@DATOS@|$DATOS|" -e "s|@PUERTO@|$PUERTO|" canopilot-master.service > /etc/systemd/system/canopilot-master.service
sed -e "s|@PUERTO@|$PUERTO|" canopilot-vigia.service > /etc/systemd/system/canopilot-vigia.service
install -m 644 canopilot-vigia.timer /etc/systemd/system/canopilot-vigia.timer
touch /var/lib/canopilot/master.log
chown canopilot:canopilot /var/lib/canopilot/master.log
systemctl daemon-reload
systemctl enable --now canopilot-master canopilot-vigia.timer

# Hora: el master espera a que el sistema la sincronice por internet antes de pasársela a los nodos.
if command -v timedatectl >/dev/null && ! timedatectl show -p NTP --value 2>/dev/null | grep -q yes; then
  timedatectl set-ntp true 2>/dev/null || echo "AVISO: no pude prender la hora por internet (timedatectl set-ntp true)."
fi

ip=$(hostname -I 2>/dev/null | awk '{print $1}')
echo
echo "Listo. La web: http://${ip:-<ip-de-este-equipo>}:$PUERTO/cp/"
if [ "$NUEVA" = 1 ]; then
  echo "Usuario admin, contraseña canopilot: cambiala apenas entrás (Más → Sistema → Ajustes → Acceso)."
else
  echo "Conserva la config, el usuario y la contraseña que tenía."
fi

if [ "$TAILSCALE" = 1 ]; then
  if ! command -v tailscale >/dev/null; then
    echo "Instalo Tailscale (script oficial de tailscale.com)..."
    curl -fsSL https://tailscale.com/install.sh | sh
  fi
  echo
  echo "Entrá a tu cuenta de Tailscale con el link que aparece abajo (desde el celu o la PC)."
  tailscale up
  # HTTPS dentro de tu red de Tailscale: la web se puede instalar como app en el celu. Si la tailnet
  # todavía no tiene Serve/HTTPS activado, tailscale serve muestra un link para activarlo y se queda
  # esperando: el timeout corta la espera para que la instalación termine igual.
  # tailscale serve imprime la dirección https://<equipo>.<tu-red>.ts.net: agregale /cp/.
  if ! timeout 30 tailscale serve --bg "$PUERTO"; then
    echo "HTTPS todavía no: abrí el link de arriba, activalo y corré: sudo tailscale serve --bg $PUERTO"
  fi
  echo "Sin HTTPS también anda: http://$(tailscale ip -4 2>/dev/null | head -n 1):$PUERTO/cp/"
fi
