**Español** · [English](README.en.md)

<img src="web/icono.svg" width="88" alt="">

# Canopilot

Automatización de cultivo indoor con ESP32 y ESPHome. Nodos baratos miden y mandan; un master por cuarto decide
con fases, controladores y reglas que armás desde el celular. Todo local, sin nube y sin recompilar para cambiar
nada.

Pensado para cultivo indoor (cannabis primero), y sirve igual para otros cultivos, hongos y secado. No vende
hardware: cada pieza se compra suelta y cada nodo trae su guía.

![La web del master: estado del cuarto](docs/img/estado.png)

> [!WARNING]
> Canopilot puede manejar 220 V y una válvula de CO₂ en un cuarto donde entra gente. **No es un dispositivo de
> seguridad.** Antes de conectar nada, leé [Seguridad](#seguridad).

## Qué hace

- **Clima:** higrostato, termostato, VPD y CO₂, con objetivo y banda de día y de noche para cada fase (vege, flora,
  secado o las que armes).
- **Luces:** horario por fase con dim y rampa, o lectura de un sensor de luz si las maneja un timer.
- **Reglas Cuando / Si / Hacer**, desde el celular. Por ejemplo: *"60 min antes de que prendan las luces → regar
  la zona 1"* o *"el deshumidificador está al 95 % hace 24 h → avisar"*.
- **Riego:** programa por zona, riego manual, cola, cebado, caudal por gotero, y enclavamientos de bomba y válvulas.
- **Atajos:** botones como *Estoy en el cuarto* (corta el CO₂ 15 min) o *Fumigar*.
- **Datos:** un CSV por día, gráficos con el objetivo y la banda, y el historial de cada acción con su causa.
- **Alertas** por Telegram.
- **Lo que ya tenés:** cualquier ESPHome, Shelly o Tasmota de la red. Con el master de PC, también Zigbee por
  Zigbee2MQTT.
- **Si el master se cae:** cada nodo propio repite lo que venía haciendo en las últimas 48 h, y la válvula de CO₂
  queda cerrada.

## Cómo está armado

```text
celular ──▶ MASTER   un ESP32-S3 con ESPHome (experimental, sin probar en placa), o una PC con Windows o una Raspberry Pi (experimental) siempre prendidas
              │      fases · controladores · reglas · riego · datos · Telegram · web
              ├──▶ nodos Canopilot (ESPHome + cp_node): Clima · Potencia · Riego · Aire · Cámara (sólo con master de PC)
              ├──▶ ESPHome, Shelly y Tasmota que ya estén en la red
              └──▶ Zigbee2MQTT (sólo con el master de PC)
```

La lógica (`components/cp_core`) es C++17 puro, sin dependencias de ESPHome: el mismo código corre en el ESP32, en la
PC y en los tests.

| Nodo | Qué hace |
|---|---|
| [Clima](Nodos/Clima/README.md) | temperatura, humedad, presión, luz y CO₂; buzzer opcional; detecta solo los sensores que tenga conectados |
| [Potencia](Nodos/Potencia/README.md) | 12 relés, dim de las luces por PWM y sensor de puerta |
| [Riego](Nodos/Riego/README.md) | bomba, zonas y flotantes del tanque de solución |
| [Aire](Nodos/Aire/README.md) | Manda la consigna por IR (LED 940 nm) al aire acondicionado; sin receptor IR |
| [Cámara](Nodos/Camara/README.md) | ESP32-CAM: fotos a pedido o programadas, sin video; sólo con el master de PC |

Cada nodo trae la receta lista para grabar, el pinout pin por pin, el esquema eléctrico y una web de banco
(`web.html`) que se abre sin internet.

## Estado del proyecto

- **Beta (0.9):** usalo sabiendo que el hardware todavía no está verificado del todo. La 1.0 sale después de
  15 días de prueba en un cuarto real con fallas provocadas.
- **Software:** probado en la PC y en CI con más de 900 tests de C++, tests de la web en un navegador real,
  simulación de las barreras de seguridad de las recetas y validación de todas las recetas con ESPHome.
- **Hardware:** la primera instalación está en puesta en marcha. Los pines de los nodos son provisionales hasta
  medirlos en placa, y cada doc marca con *(sin verificar)* lo que todavía no se midió.
- **Versión fijada:** ESPHome 2026.8.2.

## Probalo sin hardware

Con bash y g++ (en Windows, Git Bash y MinGW-w64):

```bash
bash sim/build.sh
bash sim/vivo.sh
```

Abrí <http://127.0.0.1:8095/cp/>: es un cuarto simulado, con sensores, salidas y el clima moviéndose solo, a 60×.

Sin instalar nada: la portada del proyecto (GitHub Pages, la arma `node tools/sitio.mjs`) trae la misma web del master
manejando un cuarto simulado en el navegador, con gráficos que muestran cada causa y su efecto.

## Armar una instalación

El camino principal, para arrancar:

1. **El master:** un ESP32-S3 (experimental, sin probar en placa) o una PC con Windows o una Raspberry Pi (experimental) siempre prendidas ([Armar el master](guias/armar-el-master.md)).
2. **Un Clima y sus lecturas en Estado:** grabalo, dalo de alta en Equipos y mirá que su temperatura y su humedad
   aparezcan en Estado ([Armar el Clima](guias/armar-el-clima.md)).
3. **Después, una salida y un objetivo:** la Potencia con un equipo, por ejemplo el deshumidificador
   ([Armar el tablero](guias/armar-el-tablero.md)), y un ambiente en Control que lo maneje con su objetivo
   ([13 · La web del master](aprender/13-web-del-master.md)).

Cada paso tiene su recorrido, con qué comprar, cómo probarlo en el simulador y cómo comprobar que anda:
[¿Qué querés lograr?](guias/README.md#qué-querés-lograr). Lo demás (la válvula de CO₂, riego, cámara) se suma después. Para grabar los nodos desde el repo y armar la instalación completa:

1. Leé [HARDWARE.md](docs/HARDWARE.md), la instalación de referencia nodo por nodo.
2. Copiá `recipes/secrets.example.yaml` como `recipes/secrets.yaml` y completá tu WiFi y tus claves.
3. Instalá ESPHome en un `.venv` en la raíz del repo, con la versión de `requirements.txt`:
   `py -m venv .venv` y después `.venv\Scripts\pip install -r requirements.txt`. En Windows, poné el repo en una ruta
   corta, como `C:\canopilot`: si está muy adentro de otras carpetas, la instalación de ESPHome falla por el largo de
   las rutas.
4. Grabá cada nodo con `tools/flash.ps1`; el README de cada uno dice cómo.
5. Elegí el master: un [ESP32-S3](recipes/master/README.md) (experimental, sin probar en placa) o
   [una PC con Windows](recipes/master/README.md#sin-esp32-el-master-en-una-pc-con-windows) o
   [una Raspberry Pi](recipes/master/README.md#sin-esp32-el-master-en-linux-raspberry-pi). Con la PC o la Pi, la web
   se abre también desde afuera de casa ([Entrar desde afuera](guias/entrar-desde-afuera.md)).
6. Seguí [PUESTA-EN-MARCHA.md](docs/PUESTA-EN-MARCHA.md) en orden. Cada paso dice qué tenés que ver para darlo por
   bueno.

## Seguridad

Canopilot **no es un dispositivo de seguridad**: un ESP32 se cuelga, un relé se pega, un sensor se traba.

- **CO₂:** con inyección de CO₂ y gente entrando al cuarto hace falta una **alarma de CO₂ independiente**, con su
  propio sensor y cableada en serie con la válvula, para que la corte sin pasar por el software. Cómo se cablea y
  cómo se prueba antes de conectar la garrafa: [PUESTA-EN-MARCHA.md §1.8](docs/PUESTA-EN-MARCHA.md). Además: llave
  manual en la garrafa y el tope por hora elegido con el caudal del caudalímetro del regulador.
- **Qué cubre el software:** el master corta el gas solo, y lo suelta solo cuando pasa, si el CO₂ supera el tope, si
  sube con la válvula cerrada (válvula pegada o pérdida), si el sensor repite siempre el mismo número o si da lecturas
  que saltan sin sentido ([SISTEMA §5.4](docs/SISTEMA.md)).
- **Qué no cubre:** una válvula pegada no la cierra el software, sólo avisa que cierres la llave; y un sensor que lee de
  menos pero se mueve no se distingue de uno sano. Por eso la alarma independiente no es opcional.
- **220 V:** los bornes de los relés llevan tensión de red. Cablealos con las térmicas bajas, en caja cerrada y con
  diferencial. La sobrecorriente la corta la **térmica**, nunca un ESP32.
- **Red:** la web del master va por HTTP (Basic auth, usuario `admin`). Una instalación nueva arranca con la
  contraseña `canopilot`: cambiala en Ajustes. Una que ya la tenía apagada sigue abierta. Usala sólo en tu red
  local; para verla de afuera, usá una VPN.

Para reportar un problema de seguridad, seguí [SECURITY.md](SECURITY.md).

## Documentación

| Doc | Qué tiene |
|---|---|
| [SISTEMA](docs/SISTEMA.md) | qué hace Canopilot y cómo se comporta |
| [ARQUITECTURA](docs/ARQUITECTURA.md) | cómo está construido y las trampas verificadas de ESPHome |
| [API](docs/API.md) | la API HTTP del master |
| [ATAJOS](docs/ATAJOS.md) | los botones que fuerzan salidas por un rato |
| [HARDWARE](docs/HARDWARE.md) | la instalación de referencia |
| [PUESTA-EN-MARCHA](docs/PUESTA-EN-MARCHA.md) | el checklist para ponerla en marcha |
| [ZIGBEE](docs/ZIGBEE.md) | opcional, con el master de PC: dongle, Mosquitto, Zigbee2MQTT y alta |
| [PLANTILLAS-CICLO](docs/PLANTILLAS-CICLO.md) | exportar e importar un plan de cultivo para compartirlo |
| [DESARROLLO](docs/DESARROLLO.md) | estructura del repo, tests, CI y cómo se saca una versión |
| [CHANGELOG](CHANGELOG.md) | qué cambió en cada versión |
| [Aprender](aprender/README.md) | toda la electrónica que hace falta para armar los nodos, desde cero, con prácticas que se miden |
| [Preguntas frecuentes](FAQ.md) | programar, costo, internet, cortes de luz, 220 V y CO₂ |
| [Glosario](aprender/glosario.md) | cada palabra técnica, en una línea |
| [Guías](guias/README.md) | herramientas, qué comprar, dónde va cada sensor, montaje, alarma de CO₂ y checklist imprimible |

## Desarrollo

```bash
bash tools/test.sh               # tests de cp_core (bash y g++)
bash sim/web_test.sh             # tests de la web (Node 22 y Playwright)
bash sim/recipes/run.sh          # barreras de seguridad de las recetas
bash tools/validar_recetas.sh    # recetas contra ESPHome
```

Cómo proponer cambios: [CONTRIBUTING.md](CONTRIBUTING.md).

## Licencia

Copyright © 2026 cogordium. Publicado bajo la [GPL-3.0](LICENSE): podés usarlo, modificarlo y redistribuirlo,
y si distribuís una versión modificada (por ejemplo, grabada en un equipo que vendés), tenés que publicar sus
fuentes con la misma licencia. Para los tests y el simulador se incluyen ArduinoJson y cpp-httplib, con licencia MIT
([third_party/](third_party/README.md)).

## In English

Canopilot is a local-first grow-room controller built on ESP32 and ESPHome. Cheap nodes measure and switch loads; a
master per room (an ESP32-S3 or an always-on Windows PC) runs grow phases, climate and CO₂ controllers,
When/If/Do rules, irrigation, CSV logging and Telegram alerts, all configured from a phone without recompiling. It
also drives existing ESPHome, Shelly and Tasmota devices, and Zigbee through Zigbee2MQTT.

The master's web app comes in Spanish and English (Settings › Appearance › Language); every doc has its English version, linked at the top. Try it without hardware with `bash sim/build.sh` and `bash sim/vivo.sh`, then
open <http://127.0.0.1:8095/cp/>. **It is not a safety device:** CO₂ injection needs an independent CO₂ alarm wired in
series with the valve (see [Seguridad](#seguridad)).
