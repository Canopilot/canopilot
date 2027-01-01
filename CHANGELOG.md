**Español** · [English](CHANGELOG.en.md)

# Cambios

Una sección por versión, de la más nueva a la más vieja. La versión es una sola para todo el proyecto (master, nodos
y web): vive en [`VERSION`](VERSION) y sigue [SemVer](https://semver.org/). Cómo se saca una versión:
[docs/DESARROLLO.md](docs/DESARROLLO.md#versiones).

## 0.11.3 — 2027-01-01

- **Conviene actualizar:** si dos nodos reconectaban casi juntos, el master soltaba por unos segundos las luces y la
  ventilación, y el deshumidificador quedaba parado unos minutos. Ya no pasa. El aire tampoco recibe un apagado y un
  prendido cada vez que vuelve su nodo.
- **La app, con una sola piel:** Estado abre con las cuatro mediciones y sus curvas de 24 h, Equipos va en lista y
  detalle, Gráficos usa un color por medición y Fases muestra el plan en una barra.
- **CO₂:** avisa la garrafa vacía y el tope por hora alcanzado. En Control, «Gas de CO₂» lleva cuánto abrió la válvula
  por día y por tubo, y los litros si cargás el caudal del regulador. La válvula va siempre en NA.
- **Aire:** «Cuidar el VPD» tiene en cuenta al deshumidificador antes de mover la consigna. Al volver su nodo, el aire
  recibe la orden enseguida y retoma la consigna que tenía; después de una emergencia no queda más caliente que antes.
- **Lámparas:** si la Potencia se reinicia, vuelven solas y con su nivel, y un corte a mano se respeta. Avisa si a los
  10 min del horario siguen sin prender. El nivel temporal termina cuando se apagan las luces.
- **Control:** «Ciclo fijo», opcional, para un deshumidificador que va y viene. Guardar un ajuste ya no reinicia el
  promedio de los controladores.
- **Sin el master:** el nodo repite el último día que vio, también desde el tercero; nunca prende un calefactor, y
  si apagaste Lámparas a mano quedan apagadas.
- **Manual sin plazo:** sigue después de reiniciar el master, salvo un prendido de CO₂, bomba o válvula de riego.
- **Reglas:** una regla puede cambiar un ajuste de un equipo, como el ventilador del aire. Lo que una regla activa o
  pausa dura hasta que lo cambies.
- **Avisos:** «Se cayó la sala», uno solo cuando callan tres o más equipos, y «Lámpara caída», cuando baja la luz
  medida. Los de temperatura se cierran tras 15 min seguidos del lado bueno.
- **Riego:** «Anotar riego» guarda un riego hecho a mano, con litros y hora opcionales.
- **Registro:** quedan anotados los manuales, los ajustes de los nodos y los cambios de configuración. Si el disco no
  acepta una fila, espera en memoria y entra en orden.
- **Nodos:** ESPHome 2026.11.3, que corrige una falla que podía reiniciarlos. Después de un reinicio por error, el
  registro de la página del nodo muestra dónde fue. Un relé que no obedeció se vuelve a intentar cada segundo.
  *(Riego: sin probar en placa.)*
- **Instalar:** en Windows y en Linux, una versión que no arranca ya no pisa la anterior, y la guía dice cómo volver.

## 0.11.2 — 2026-12-17

- **Riego con placas Waveshare:** recetas para la ESP32-S3-Relay-6CH (bomba y 5 zonas) y la ESP32-S3-ETH-8DI-8RO
  (bomba y 6 zonas), también para grabar desde el sitio *(sin probar en placa)*. Quien compila su receta del Riego con
  ESPHome: `zonas_extra` pasa a llamarse `zonas`.
- **8DI-8RO:** va por WiFi, con su antena puesta; el cable de red es opcional.
- **Aire:** web de nodo con pinout y banco, y se graba desde el sitio también en la ESP32-C3 SuperMini
  *(sin probar en placa)*.
- **Potencia:** en «Configurar CHn» se eligen los tiempos de cada salida (mínimo prendido, mínimo apagado, marcha
  acumulada y descanso) y si el contacto es NA o NC. La válvula de CO₂ puede ir en cualquier canal.
- **Estado:** arriba, el día y la semana del ciclo; debajo del nombre de la fase, los de la fase.
- **Master en Linux:** el descubrimiento de los nodos (mDNS) sale por la placa de red; en Debian y Raspberry Pi OS
  salía por la dirección interna del equipo. El archivo temporal de Telegram respeta `TMPDIR`.
- **Guías:** el tablero paso a paso con cada placa; lecciones de [redes en casa](aprender/09-redes-en-casa.md) y de
  [cargas grandes con contactor](aprender/16-cargas-grandes-contactor.md); diagramas nuevos; y en el sitio, un índice
  general y en cada página la anterior y la siguiente.

## 0.11.1 — 2026-12-12

- **Lámparas sin sensor de luz:** el grupo **Lámparas** de la Potencia se arma sin sensor de luz y sin DIM: ningún
  equipo es requisito de otro. Sin elegir nada, el master usa el grupo: en Más → Cultivo → Luces, «Alimentación» viene
  en **Automática** («Ninguna» lo deja sin manejar). Las prende con el horario y de noche las corta con el relé al
  terminar la rampa. Con DIM y un sensor de luz en la sala sigue como
  antes: de noche quedan prendidas con el brillo en cero, y «Fuga de luz» las corta si el dim falla:
  [Recorrido de luces](guias/recorrido-luces.md).

## 0.11.0 — 2026-12-12

- **Actualizar los nodos desde el master:** un nodo grabado desde canopilot.com mira el sitio cada 12 h y, si hay una
  versión nueva, su tarjeta en Equipos muestra **Actualizar a X**. Se instala sólo cuando lo tocás, y el nodo
  acepta únicamente firmware firmado por el proyecto. Antes de grabar cierra el CO₂, la bomba y las zonas, y la
  Potencia apaga sus salidas hasta que el master las vuelve a pedir. Un nodo grabado desde el sitio con una versión
  anterior se graba una vez más desde el sitio, por USB, para tener el botón:
  [Mantener el master](guias/mantener-el-master.md).
- **Seguridad:** la web de los nodos y del master ESP32 ya no acepta subir un firmware sin clave; sólo el portal del
  rescate lo permite.
- **Figuras:** los nodos con el color real de cada material.
- **Instalar:** cada programa que hace falta va con su enlace de descarga y su versión, y el master de PC y el de
  Linux se bajan con un enlace fijo a la última versión. En Linux, actualizar conserva `--datos` y `--puerto`, y el
  instalador dice el usuario y la contraseña de fábrica.
- **Arreglos:** al cambiar la clave, la web recarga una vez en vez de volver a pedirla cada pocos segundos; la tarjeta
  de un equipo ya no queda en «Actualizando…»; el instalador de la PC conserva el puerto al actualizar.

## 0.10.0 — 2026-12-11

- **Nombres de fábrica:** el master llama «Clima 1», «Clima 2»… al Clima que descubre, y «Riego 1»… al Riego, en vez
  del nombre de red. La sala de fábrica se llama «Sala» (era «cuarto»); una instalación existente se migra sola.
- **Atajos:** «Prender al X %» en la luz regulable la prende de noche a ese porcentaje y después vuelve al horario.
- **Master de PC:** mientras corre, Windows no suspende la PC por inactividad. La tapa, el botón o Suspender sí la
  duermen: [Instalar](guias/instalar.md) dice cómo dejarla siempre prendida.
- **Aire:** ya no dispara el aviso de equipo prendido todo el día, y en Manual ya no ofrece Calor a un aire sólo
  frío. Suma una receta para la ESP32-C3 SuperMini (`aire-c3.yaml`) *(sin verificar)*.
- **Potencia 8DI-8RO:** **Lámparas** trae CH1 y CH2, y se le pueden sumar CH3 y CH4 desde Equipos.
- **Guías:** [Instalar Canopilot](guias/instalar.md), de la compra a la sala; un recorrido por cada cosa que querés
  lograr; [enchufes WiFi](guias/enchufes-wifi.md) (Shelly y Tasmota); la alarma de CO₂ pasa a recomendada; la
  válvula de CO₂ puede ser de 12 V; el Clima se alimenta también con un cargador de celular; la parte hidráulica del
  riego. Cada dato vive en un solo lugar.
- **Portada:** tema oscuro, el ejemplo del aire y el precio aproximado de tu armado. Los nodos, más compactos y
  alineados; en la lista de cada uno, lo de la sala, lo opcional y lo que quizás ya tenés van plegados.

## 0.9.1 — 2026-12-07

Primera versión pública, en beta: el software está probado; el hardware y la prueba larga en una sala real
todavía no terminaron. La 1.0.0 sale cuando terminen.

- **Master** en un ESP32-S3 con ESPHome (todavía sin probar en placa) o en una PC con Windows: fases, higrostato, termostato, VPD y CO₂, reglas
  Cuando / Si / Hacer, atajos, riego por zona, un CSV por día, gráficos, alertas por Telegram y la web desde el
  celular.
- **Master de PC sin compilar:** un zip en Releases que se instala con doble clic.
- **Master en Linux:** un paquete en Releases que se instala con `sudo ./instalar.sh`; probado en una PC con Debian 13.
  En una Raspberry Pi todavía no se probó. Con Tailscale, la
  web se abre desde el celular afuera de casa, igual que con la PC. La web avisa si los datos van a la microSD del sistema.
- **Contraseña de fábrica:** una instalación nueva arranca con el usuario `admin` y la contraseña `canopilot` ya
  activos. Hay que cambiarla en Ajustes. La web avisa mientras siga esa contraseña. Cada instalación existente
  conserva su acceso. Si los ajustes guardados no se pueden leer, rige la de fábrica en vez de quedar sin contraseña.
- **La API rechaza cambios desde otra página:** una web ajena abierta en el mismo navegador no puede manejar el
  master.
- **Nodos sin compilar:** Clima, Potencia, Riego y Aire se graban desde el sitio con Chrome o Edge en una
  compu, y la WiFi se carga por el mismo cable USB *(sin verificar)*.
- **Nodos:** Clima, Potencia, Riego y Cámara (sólo con master de PC), cada uno con su receta, su pinout, su esquema y su web de banco.
- **Aire (beta):** nodo para el aire acondicionado por IR (LED 940 nm con transistor NPN 2N2222). Todavía sin web de banco ni diagramas; ver su README.
- **CO₂ en el Clima** (I²C y UART), sin nodo CO₂ ni permiso; buzzer opcional en el Clima.
- **Lo que ya tenés:** ESPHome, Shelly y Tasmota de la red; Zigbee por Zigbee2MQTT con el master de PC.
- **Si el master se cae:** cada nodo propio repite lo que venía haciendo en las últimas 48 h y la válvula de CO₂ queda
  cerrada.
