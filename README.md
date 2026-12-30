**Español** · [English](README.en.md)

<img src="docs/img/canopilot.png" alt="Canopilot: tu sala de cultivo, en piloto automático.">

# Canopilot

Automatización de cultivo indoor con ESP32 y ESPHome. Nodos baratos miden y mandan; un master por sala decide
con fases, controladores y reglas que armás desde el celular. Todo local, sin nube y sin recompilar para cambiar
nada.

Pensado para cultivo indoor (cannabis primero), y sirve igual para otros cultivos, hongos y secado. No vende
hardware: cada pieza se compra suelta y cada nodo trae su guía.

![La web del master: estado de la sala](docs/img/estado.png)

> [!WARNING]
> Canopilot puede manejar 220 V y una válvula de CO₂ en una sala donde entra gente. **No es un dispositivo de
> seguridad.** Antes de conectar nada, leé [Seguridad](#seguridad).

## Qué hace

- **Clima:** higrostato, termostato, VPD y CO₂, con objetivo y banda de día y de noche para cada fase (vege, flora,
  secado o las que armes).
- **Luces:** horario por fase con dim y rampa, o lectura de un sensor de luz si las maneja un timer.
- **Reglas Cuando / Si / Hacer**, desde el celular. Por ejemplo: *«60 min antes de que prendan las luces → regar
  la zona 1»* o *«el deshumidificador está al 95 % hace 24 h → avisar»*.
- **Riego:** programa por zona, riego manual, cola, cebado, caudal por gotero, y enclavamientos de bomba y válvulas.
- **Atajos:** botones como *Estoy en la sala* (corta el CO₂ 15 min) o *Fumigar*.
- **Datos:** un CSV por día, gráficos con el objetivo y la banda, y el historial de cada acción con su causa.
- **Alertas** por Telegram.
- **Lo que ya tenés:** cualquier ESPHome, Shelly o Tasmota de la red. Con el master de PC, también Zigbee por
  Zigbee2MQTT.
- **Si el master se cae:** cada nodo propio repite lo que venía haciendo en las últimas 48 h, salvo las luces, el CO₂ y los calefactores
  ([¿Qué pasa si se corta la luz o la WiFi?](guias/cortes-de-luz-y-wifi.md#1-qué-hace-cada-cosa)).

## Cómo está armado

```text
celular ──▶ MASTER   un ESP32-S3 con ESPHome (todavía sin probar en placa), o una PC con Windows o una Raspberry Pi (todavía sin probar) siempre prendidas
              │      fases · controladores · reglas · riego · datos · Telegram · web
              ├──▶ nodos Canopilot (ESPHome + cp_node): Clima · Potencia · Riego · Aire · Cámara (sólo con master de PC)
              ├──▶ ESPHome, Shelly y Tasmota que ya estén en la red
              └──▶ Zigbee2MQTT (sólo con el master de PC)
```

La lógica (`components/cp_core`) es C++17 puro, sin dependencias de ESPHome: el mismo código corre en el ESP32, en la
PC y en los tests.

| Nodo | Qué hace |
|---|---|
| [Nodo Clima](Nodos/Clima/README.md) | temperatura, humedad, presión, luz y CO₂; buzzer opcional; detecta solo los sensores que tenga conectados |
| [Nodo Potencia](Nodos/Potencia/README.md) | hasta 12 relés, dim de las luces por PWM y sensor de puerta |
| [Nodo Riego](Nodos/Riego/README.md) | bomba, zonas y flotantes del tanque de solución |
| [Nodo Aire](Nodos/Aire/README.md) | manda la consigna al aire acondicionado por infrarrojo, como un control remoto, sin abrir el equipo |
| [Nodo Cámara](Nodos/Camara/README.md) | ESP32-CAM: fotos a pedido o programadas, sin video; sólo con el master de PC |

Cada nodo trae la receta lista para grabar, el pinout pin por pin, el esquema eléctrico y una web de banco
(`web.html`) que se abre sin internet. La Cámara trae el pinout en su web, sin esquema eléctrico.

## Estado del proyecto

- **Beta (0.11).**
- **Software:** probado en la PC y en CI con más de mil tests de C++, tests de la web en un navegador real,
  simulación de las barreras de seguridad de las recetas y validación de todas las recetas con ESPHome.
- **Versión fijada:** ESPHome 2026.11.3.

## Probalo sin hardware

Sin instalar nada: [canopilot.com](https://canopilot.com) trae la misma web del master
manejando una sala simulada en el navegador, con gráficos que muestran cada causa y su efecto.

En tu PC, con bash y g++ (en Windows, Git Bash y MinGW-w64):

```bash
bash sim/build.sh
bash sim/vivo.sh
```

Abrí <http://127.0.0.1:8095/cp/>: es una sala simulada, con sensores, salidas y el clima moviéndose solo, a 60×.

## Armar una instalación

Sin programar y, para empezar, sin instalar nada en la compu: el master va en una PC con Windows con un instalador, y
los nodos se graban desde el navegador en [canopilot.com](https://canopilot.com).

**[Instalar Canopilot](guias/instalar.md)**: los pasos grandes, de la compra a la sala, y abajo de cada uno el detalle
para quien arranca de cero. Incluye cómo grabar con ESPHome lo que todavía no se graba desde el navegador.

Después, cada cosa que quieras lograr tiene su recorrido, con qué comprar, cómo probarlo en el simulador y cómo
comprobar que anda: [¿Qué querés lograr?](guias/README.md#qué-querés-lograr). La instalación de referencia, nodo por
nodo, está en [HARDWARE](docs/HARDWARE.md), y el checklist completo, en [PUESTA-EN-MARCHA](docs/PUESTA-EN-MARCHA.md).

## Seguridad

Canopilot **no es un dispositivo de seguridad**: un ESP32 se cuelga, un relé se pega, un sensor se traba.

- **CO₂:** con inyección de CO₂ y gente entrando a la sala se recomienda una **alarma de CO₂ independiente**, con su
  propio sensor: es lo único que corta la válvula si falla el software o se pega el relé. Sin alarma, la válvula va directo a
  su salida; con alarma, su contacto va en serie con la válvula y la corta sin pasar por el software. Cómo se cablea y
  cómo se prueba antes de conectar la garrafa: [PUESTA-EN-MARCHA.md §1.8](docs/PUESTA-EN-MARCHA.md#paso-1-8). Además: llave
  manual en la garrafa y el tope por hora elegido con el caudal del caudalímetro del regulador.
- **Qué cubre el software:** el master corta el gas solo, y lo suelta solo cuando pasa, si el CO₂ supera el tope, si
  sube con la válvula cerrada (válvula pegada o pérdida), si el sensor repite siempre el mismo número o si da lecturas
  que saltan sin sentido ([SISTEMA §5.4](docs/SISTEMA.md)).
- **Qué no cubre:** una válvula pegada no la cierra el software, sólo avisa que cierres la llave; y un sensor que lee de
  menos pero se mueve no se distingue de uno sano. Por eso se recomienda la alarma independiente.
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
| [PRUEBA-LARGA](docs/PRUEBA-LARGA.md) | la prueba de 15 días en una instalación real, antes de publicar |
| [ZIGBEE](docs/ZIGBEE.md) | opcional, con el master de PC: dongle, Mosquitto, Zigbee2MQTT y alta |
| [PLANTILLAS-CICLO](docs/PLANTILLAS-CICLO.md) | exportar e importar un plan de cultivo para compartirlo |
| [DESARROLLO](docs/DESARROLLO.md) | estructura del repo, tests, CI y cómo se saca una versión |
| [CHANGELOG](CHANGELOG.md) | qué cambió en cada versión |
| [Aprender](aprender/README.md) | toda la electrónica que hace falta para armar los nodos, desde cero, con prácticas que se miden |
| [Preguntas frecuentes](FAQ.md) | programar, costo, internet, cortes de luz, 220 V y CO₂ |
| [Glosario](aprender/glosario.md) | cada palabra técnica, en una línea |
| [Guías](guias/README.md) | un recorrido por objetivo (humedad, temperatura, riego, CO₂, luces, aire, cámara, clima y avisos), instalar, armar cada nodo, usar el master, qué comprar, montaje, alarma de CO₂ y checklist imprimible |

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
open <http://127.0.0.1:8095/cp/>. **It is not a safety device:** with CO₂ injection, an independent CO₂ alarm wired in
series with the valve is recommended (see [Seguridad](#seguridad)).
