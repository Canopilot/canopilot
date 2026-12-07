**Español** · [English](CHANGELOG.en.md)

# Cambios

Una sección por versión, de la más nueva a la más vieja. La versión es una sola para todo el proyecto (master, nodos
y web): vive en [`VERSION`](VERSION) y sigue [SemVer](https://semver.org/). Cómo se saca una versión:
[docs/DESARROLLO.md](docs/DESARROLLO.md#versiones).

## 0.9.1 — 2026-12-07

Primera versión pública, en beta: el software está probado; el hardware y la prueba larga en un cuarto real
todavía no terminaron. La 1.0.0 sale cuando terminen.

- **Master** en un ESP32-S3 con ESPHome (experimental, sin probar en placa) o en una PC con Windows: fases, higrostato, termostato, VPD y CO₂, reglas
  Cuando / Si / Hacer, atajos, riego por zona, un CSV por día, gráficos, alertas por Telegram y la web desde el
  celular.
- **Master de PC sin compilar:** un zip en Releases que se instala con doble clic.
- **Master en Linux:** un paquete en Releases que se instala con `sudo ./instalar.sh`; probado en una PC con Debian 13.
  En una Raspberry Pi es experimental: todavía no se probó en una. Con Tailscale, la
  web se abre desde el celu afuera de casa, igual que con la PC. La web avisa si los datos van a la microSD del sistema.
- **Contraseña de fábrica:** una instalación nueva arranca con el usuario `admin` y la contraseña `canopilot` ya
  activos. Hay que cambiarla en Ajustes. La web avisa mientras siga esa contraseña. Cada instalación existente
  conserva su acceso. Si los ajustes guardados no se pueden leer, rige la de fábrica en vez de quedar sin contraseña.
- **La API rechaza cambios desde otra página:** una web ajena abierta en el mismo navegador no puede manejar el
  master.
- **Nodos sin compilar:** Clima, Potencia, Riego y Aire se graban desde el sitio con Chrome, Edge o Firefox en una
  compu, y la WiFi se carga por el mismo cable USB *(sin verificar)*.
- **Nodos:** Clima, Potencia, Riego y Cámara (sólo con master de PC), cada uno con su receta, su pinout, su esquema y su web de banco.
- **Aire (beta):** nodo para el aire acondicionado por IR (LED 940 nm con transistor NPN 2N2222). Todavía sin web de banco ni diagramas; ver su README.
- **CO₂ en el Clima** (I2C y UART), sin nodo CO₂ ni permiso; buzzer opcional en el Clima.
- **Lo que ya tenés:** ESPHome, Shelly y Tasmota de la red; Zigbee por Zigbee2MQTT con el master de PC.
- **Si el master se cae:** cada nodo propio repite lo que venía haciendo en las últimas 48 h y la válvula de CO₂ queda
  cerrada.
- **Hardware:** la primera instalación está en puesta en marcha. Cada doc marca con *(sin verificar)* lo que todavía
  no se midió en placa.
