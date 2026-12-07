"""cp_node: wrapper fino del nodo. Latido del master y respaldo de 48 h; la lógica vive en cp_core.

cp_node:
  time_id: sntp_time        # hora de respaldo del nodo (package cp-node-base)
  outputs:                  # salidas on/off que repite si falta el master
    - {id: bomba, tipo: riego}   # tipo: luz, riego, co2 u otra (obligatorio)
  backup_after: 180s        # sin latido este tiempo, entra en respaldo
"""

import esphome.codegen as cg
from esphome.components import switch, web_server_base
from esphome.components import time as time_
from esphome.components.web_server_base import CONF_WEB_SERVER_BASE_ID
import esphome.config_validation as cv
from esphome.const import CONF_ID, CONF_TIME_ID

CODEOWNERS = []
DEPENDENCIES = ["network"]
# switch: el header tiene que estar aunque la receta no tenga salidas (clima).
AUTO_LOAD = ["cp_core", "web_server_base", "switch"]

CONF_OUTPUTS = "outputs"
CONF_BACKUP_AFTER = "backup_after"
CONF_TIPO = "tipo"
# Luz sólo continúa con plazo del latido; riego sigue la hora estimada,
# co2 queda cerrada y otra repite su duty promedio.
TIPOS = ["luz", "riego", "co2", "otra"]

cp_node_ns = cg.esphome_ns.namespace("cp_node")
CpNode = cp_node_ns.class_("CpNode", cg.Component)

CONFIG_SCHEMA = cv.All(
    cv.Schema(
        {
            cv.GenerateID(): cv.declare_id(CpNode),
            cv.GenerateID(CONF_WEB_SERVER_BASE_ID): cv.use_id(
                web_server_base.WebServerBase
            ),
            cv.Required(CONF_TIME_ID): cv.use_id(time_.RealTimeClock),
            cv.Optional(CONF_OUTPUTS, default=[]): cv.ensure_list(
                cv.Schema(
                    {
                        cv.Required(CONF_ID): cv.use_id(switch.Switch),
                        cv.Required(CONF_TIPO): cv.one_of(*TIPOS, lower=True),
                    }
                )
            ),
            cv.Optional(
                CONF_BACKUP_AFTER, default="180s"
            ): cv.positive_time_period_milliseconds,
        }
    ).extend(cv.COMPONENT_SCHEMA),
    cv.only_on_esp32,
)


async def to_code(config):
    base = await cg.get_variable(config[CONF_WEB_SERVER_BASE_ID])
    var = cg.new_Pvariable(config[CONF_ID], base)
    await cg.register_component(var, config)
    clock = await cg.get_variable(config[CONF_TIME_ID])
    cg.add(var.set_time(clock))
    cg.add(var.set_backup_after(config[CONF_BACKUP_AFTER]))
    for output in config[CONF_OUTPUTS]:
        sw = await cg.get_variable(output[CONF_ID])
        # El id del YAML identifica la salida en el perfil guardado: cambiarle el nombre visible no
        # le borra la historia.
        cg.add(var.add_output(sw, str(output[CONF_ID].id), output[CONF_TIPO]))
