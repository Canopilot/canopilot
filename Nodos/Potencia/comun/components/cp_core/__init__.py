"""cp_core: lógica pura de Canopilot (C++17, sin headers de ESPHome/IDF).

No tiene clave YAML propia: la cargan cp_master y cp_node por AUTO_LOAD, y ESPHome copia sus
fuentes planos al build. Los tests host viven en test/, fuera de components/.
"""

CODEOWNERS = []
# ArduinoJson 7.4.3: en target lo trae el componente json de ESPHome; en host, third_party/.
AUTO_LOAD = ["json"]
