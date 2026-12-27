"""cp_master: el master de la sala sobre ESPHome. La lógica vive en cp_core (cp::Master); acá van la
red (HTTP, SSE por nodo, mDNS, SNTP), la web, NVS y la SD.

cp_master:
  time_id: sntp_time
  sd:                 # opcional: sin SD los datos quedan sólo en el gráfico corto
    cs_pin: GPIO10
    mosi_pin: GPIO11
    miso_pin: GPIO13
    clk_pin: GPIO12
"""

from pathlib import Path
import subprocess

import esphome.codegen as cg
from esphome.components import esp32, socket, web_server_base
from esphome.components import time as time_
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_TIME_ID

CODEOWNERS = []
DEPENDENCIES = ["network", "mdns"]
AUTO_LOAD = ["cp_core", "json", "web_server_base", "socket"]

CONF_SD = "sd"
CONF_CS_PIN = "cs_pin"
CONF_MOSI_PIN = "mosi_pin"
CONF_MISO_PIN = "miso_pin"
CONF_CLK_PIN = "clk_pin"

# Streams SSE simultáneos (uno por nodo ESPHome) y trabajadores HTTP: default nuestro.
MAX_STREAMS = 12
NET_WORKERS = 2
# Sesiones abiertas del httpd de la web (HTTPD_DEFAULT_CONFIG: max_open_sockets = 7).
HTTPD_SESSIONS = 7

cp_master_ns = cg.esphome_ns.namespace("cp_master")
CpMaster = cp_master_ns.class_("CpMaster", cg.Component)

def _version():
    """La de VERSION, con la misma regla que tools/version.sh: sola en su tag vX.Y.Z sin cambios, si no X.Y.Z-dev.
    Sin git (una copia suelta del proyecto) va sola."""
    root = Path(__file__).resolve().parents[2]
    archivo = root / "VERSION"
    if not archivo.is_file():
        return None
    version = archivo.read_text(encoding="utf-8").strip()
    try:
        tag = subprocess.run(["git", "-C", str(root), "tag", "--points-at", "HEAD", "-l", "v" + version],
                             capture_output=True, text=True, timeout=20)
        cambios = subprocess.run(["git", "-C", str(root), "diff-index", "--quiet", "HEAD", "--"],
                                 capture_output=True, timeout=20)
    except (OSError, subprocess.SubprocessError):
        return version
    if tag.returncode != 0:
        return version
    return version if tag.stdout.strip() and cambios.returncode == 0 else version + "-dev"


def _pin_number(value):
    """Acepta GPIO10 o 10."""
    if isinstance(value, str) and value.upper().startswith("GPIO"):
        value = value[4:]
    return cv.int_range(min=0, max=48)(cv.int_(value))


CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CpMaster),
            cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(
                web_server_base.WebServerBase
            ),
            cv.Required(CONF_TIME_ID): cv.use_id(time_.RealTimeClock),
            cv.Optional(CONF_SD): cv.Schema(
                {
                    cv.Required(CONF_CS_PIN): _pin_number,
                    cv.Required(CONF_MOSI_PIN): _pin_number,
                    cv.Required(CONF_MISO_PIN): _pin_number,
                    cv.Required(CONF_CLK_PIN): _pin_number,
                }
            ),
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.only_on_esp32,
    # G1.18: una conexión por stream SSE, dos trabajadores HTTP (nodos, Shelly, Tasmota, Telegram)
    # y las sesiones de la web del celular.
    socket.consume_sockets(MAX_STREAMS + NET_WORKERS + HTTPD_SESSIONS, "cp_master"),
    socket.consume_sockets(1, "cp_master_sntp", socket.SocketType.UDP),
)


async def to_code(config):
    base = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    var = cg.new_Pvariable(config[CONF_ID], base)
    await cg.register_component(var, config)
    clock = await cg.get_variable(config[CONF_TIME_ID])
    cg.add(var.set_time(clock))
    # captive_portal suma la subida de firmware por la web (POST /update) sin clave, por encima de la contraseña del
    # master. Sin web_server no hay «ota: false»: el mismo define la deja sólo con el portal del rescate activo.
    cg.add_define("USE_WEBSERVER_OTA_DISABLED")
    cg.add_define("CP_MAX_STREAMS", MAX_STREAMS)
    cg.add_define("CP_NET_WORKERS", NET_WORKERS)
    version = _version()
    if version:
        cg.add_define("CP_VERSION", version)

    # T23: ESPHome saca esp_http_client del build salvo que alguien lo pida.
    esp32.include_builtin_idf_component("esp_http_client")
    # Telegram por HTTPS con el bundle de certificados de IDF (G1.15): las raíces comunes, no la lista completa.
    esp32.require_certificate_bundle()
    # Shelly con auth pide digest (G2.13); IDF lo trae apagado y add_auth devuelve NOT_SUPPORTED.
    esp32.add_idf_sdkconfig_option("CONFIG_ESP_HTTP_CLIENT_ENABLE_DIGEST_AUTH", True)
    # consume_sockets sólo sube LWIP_MAX_SOCKETS; los PCBs TCP (16 por defecto) también tienen que alcanzar
    # para streams, trabajadores y sesiones de la web a la vez, con margen para las que están cerrando.
    esp32.add_idf_sdkconfig_option(
        "CONFIG_LWIP_MAX_ACTIVE_TCP", MAX_STREAMS + NET_WORKERS + HTTPD_SESSIONS + 4
    )

    if sd := config.get(CONF_SD):
        # T6: la SD no es oficial en ESPHome; se incluyen los componentes de IDF a mano (G1.11).
        for component in ("fatfs", "wear_levelling", "sdmmc", "esp_driver_sdspi"):
            esp32.include_builtin_idf_component(component)
        esp32.require_fatfs()
        esp32.require_vfs_dir()
        cg.add_define("CP_USE_SD")
        cg.add(
            var.set_sd_pins(
                sd[CONF_CS_PIN], sd[CONF_MOSI_PIN], sd[CONF_MISO_PIN], sd[CONF_CLK_PIN]
            )
        )
