**Español** · [English](armar-el-master.en.md)

# Armar el master

El master decide por la sala: junta las lecturas, corre fases, controladores y reglas, guarda los datos y manda los
avisos. Hay uno por sala, y puede ser una de tres cosas
([SISTEMA §4.1](../docs/SISTEMA.md#41-master--uno-por-sala-opcional-uno-para-varias-salas)):

- una **PC con Windows** que quede siempre prendida;
- una **Raspberry Pi** (o cualquier Linux) que quede siempre prendida;
- un **ESP32-S3** (todavía sin probar en placa) con una microSD.

Con la PC o la Pi se entra a la web desde afuera de casa ([Entrar desde afuera](entrar-desde-afuera.md)). Con el
ESP32, sólo en casa.

No lleva sensores ni relés: los tutoriales los ponen en nodos aparte. Conviene armarlo primero, porque sin master los
nodos se graban pero nadie los da de alta.

**Antes de empezar:** con la PC o la Pi, nada. Con el ESP32-S3,
[03 · 5 V y 3,3 V](../aprender/03-5v-y-3v3.md) y [14 · Unir cables](../aprender/14-unir-cables.md).

## 1. PC, Raspberry Pi o ESP32-S3

> **El ESP32-S3 todavía no está probado en una placa, y la Raspberry Pi todavía no se probó en una Pi** (corre el
> mismo programa que la PC, probado en Linux de PC, Debian 13). **Si no sabés cuál elegir, usá la PC.**

| | PC con Windows | Raspberry Pi (Linux) | ESP32-S3 |
|---|---|---|---|
| Qué necesitás | una PC siempre prendida, en la misma red que los nodos | una Pi 3, 4, 5 o Zero 2 W con Raspberry Pi OS de 64 bits, y un pendrive o disco USB para los datos | un ESP32-S3 N16R8 (16 MB de flash, 8 MB de PSRAM), un módulo microSD por SPI y su tarjeta ([ARQUITECTURA §4.1](../docs/ARQUITECTURA.md#41-hardware)) |
| Dónde guarda los datos | en la PC | en el pendrive. En la microSD también anda, pero la web avisa: un corte de luz puede dañarla | en la microSD; sin tarjeta, sólo lo último, para el gráfico corto, y la web lo avisa ([ARQUITECTURA §4.7](../docs/ARQUITECTURA.md#47-datos-en-sd)) |
| Desde afuera de casa | sí, con Tailscale | sí, con Tailscale | no |
| Zigbee | sí, con Zigbee2MQTT ([Zigbee](../docs/ZIGBEE.md)) | sí, con Zigbee2MQTT | no |
| Instalarlo | con doble clic: [los pasos](../recipes/master/README.md#instalarlo-o-actualizarlo) | el [README del master](../recipes/master/README.md#sin-esp32-el-master-en-linux-raspberry-pi) | con ESPHome: [cómo flashear](../recipes/master/README.md#cómo-flashear) |

Con cualquiera de los tres, el router tiene que dejarte reservar una IP: así la dirección de la web no cambia y, si
grabás con ESPHome, la `master_ip` de los nodos sigue valiendo
([PUESTA §0](../docs/PUESTA-EN-MARCHA.md#0-una-sola-vez-antes-de-empezar)).

## 2. Etapas de armado

Cada etapa termina con una prueba que se mide o que se ve en la web. **Si no da, no pasás a la siguiente.**

### Con una PC

#### Etapa P1 · Instalarlo

- **Qué se hace:** instalarlo con doble clic, con [estos pasos](../recipes/master/README.md#instalarlo-o-actualizarlo).
- **Prueba:** abrí `http://<ip-de-la-pc>:8080` desde la PC y desde el celular: abre Estado. En el Programador de
  tareas de Windows está la tarea `Canopilot master`
  ([PUESTA §0](../docs/PUESTA-EN-MARCHA.md#0-una-sola-vez-antes-de-empezar)).
- **Si el instalador termina en un error:** [Mantener el master](mantener-el-master.md#el-instalador-dice-que-esta-pc-ya-tiene-un-master)
  explica los dos más comunes.

#### Etapa P2 · Que vuelva solo

- **Qué se hace:** los ajustes de [Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc): que no se
  suspenda nunca (el master no la deja suspenderse sola, pero la tapa, el botón o Suspender sí), que prenda sola
  cuando vuelve la luz y que Windows no se quede en «Reparación automática». Después, reiniciar la PC.
- **Prueba:** después del reinicio, la web vuelve sin que toques nada
  ([PUESTA §4](../docs/PUESTA-EN-MARCHA.md#4-primeras-comprobaciones)).

#### Etapa P3 · Desde afuera y como app (opcional)

- **Qué se hace:** Tailscale en la PC y en el celu, y `tailscale serve --bg 8080` en la PC para tener https
  ([Entrar desde afuera](entrar-desde-afuera.md)). Con https, la web se instala como app: en el celu abrí
  `https://<pc>.<tu-red>.ts.net/cp/` y, en el menú del navegador, **Agregar a pantalla de inicio** (en el iPhone,
  desde Safari: **Compartir › Agregar a inicio**).
- **Prueba:** con datos móviles, `https://<pc>.<tu-red>.ts.net/cp/` abre Estado. Instalada como app, abre sin la
  barra del navegador.

### Con una Raspberry Pi

#### Etapa L1 · Instalarlo

- **Qué se hace:** Raspberry Pi OS de 64 bits en la microSD (con Raspberry Pi Imager), el pendrive montado, e instalar
  el master con `--datos` y `--tailscale`, como dice el
  [README del master](../recipes/master/README.md#sin-esp32-el-master-en-linux-raspberry-pi).
- **Prueba:** abrí `http://<ip-de-la-pi>:8080/cp/` desde el celular: abre Estado, sin el aviso de la microSD.
  `systemctl status canopilot-master` dice `active (running)`.

#### Etapa L2 · Que vuelva sola

- **Qué se hace:** desenchufar la Pi y volver a enchufarla. La Pi prende sola cuando vuelve la luz.
- **Prueba:** a los 2 minutos la web vuelve sin que toques nada, y desde afuera también
  ([Entrar desde afuera](entrar-desde-afuera.md)).

### Con un ESP32-S3 (todavía sin probar en placa)

#### Etapa S1 · El S3 solo, grabado

- **Qué se hace:** grabarlo por USB con ESPHome, como dice el [README del master › Cómo flashear](../recipes/master/README.md#cómo-flashear).
  Para el S3 no hay binario para grabar desde el navegador. Sin nada conectado.
- **Prueba:** desde el celular, la web del master abre y avisa que no hay SD: todavía no la conectaste
  ([ARQUITECTURA §4.7](../docs/ARQUITECTURA.md#47-datos-en-sd)).

#### Etapa S2 · La microSD, en la protoboard

- **Qué se hace:** con el S3 apagado, el módulo microSD con Dupont, en los pines del
  [README del master › Cableado](../recipes/master/README.md#cableado). Los GPIO26 a GPIO37 los usa la memoria del S3:
  no se conecta nada ahí ([ARQUITECTURA §4.1](../docs/ARQUITECTURA.md#41-hardware)).
- **Prueba:** al prenderlo, la web deja de avisar que no hay SD. Un rato después, el CSV del día se exporta desde la web
  y trae filas ([SISTEMA §5.9](../docs/SISTEMA.md#59-datos)).

#### Etapa S3 · A la placa definitiva

- **Qué se hace:** pasar lo de la protoboard a una placa perforada o a un shield, de a un cable
  ([14 · Unir cables](../aprender/14-unir-cables.md)), y meterlo en su caja. Se alimenta por su USB, con un
  cargador de 5 V ([README del master › Piezas](../recipes/master/README.md#piezas)).
- **Prueba:** se repite la prueba de la etapa S2.

### Para los tres

#### Etapa A · La IP fija

- **Qué se hace:** reservar en el router la IP del master, como dice
  [Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc). Con la Pi o el ESP32-S3, su MAC y su IP están en
  la lista de equipos conectados del router.
- **Prueba:** reiniciá el master y el router: la web vuelve a abrir en la misma IP.

#### Etapa B · La hora

- **Qué se hace:** nada. El master toma la hora de internet y, si no hay, la del celular cuando abrís la web
  ([ARQUITECTURA §4.8](../docs/ARQUITECTURA.md#48-hora)).
- **Prueba:** Estado muestra la hora de tu reloj. Sin hora confiable, la web dice “Sin hora” y Estado
  muestra cuánto falta para el corte. (La luz encendida completa su franja según el tiempo
  transcurrido y queda apagada hasta recuperar hora confiable; las reglas por hora y las transiciones
  programadas de fase quedan en pausa.)

#### Etapa C · Ajustes y respaldo

- **Qué se hace:**
  1. Abrí `http://<ip-del-master>:8080/cp/`. Usuario `admin`, clave `canopilot`.
  2. Si pregunta el **Nombre de la sala (opcional)**, escribilo o tocá **Ahora no**. Después se cambia en Ajustes.
  3. Tocá **Cambiar clave** (o, en el aviso «Usás contraseña de fábrica», **Cambiarla**). Se abre Ajustes → Acceso:
     poné una clave tuya y guardá. El navegador te la vuelve a pedir una vez. Si la olvidás:
     [Me olvidé la contraseña](mantener-el-master.md#me-olvidé-la-contraseña).
  4. En **Más → Sistema → Ajustes → Avisos**, pegá el token de Telegram y tocá **Buscar el chat**
     ([13 · La web del master](../aprender/13-web-del-master.md)).
  5. En **Más → Sistema → Ajustes → Respaldo**, tocá **Descargar respaldo**
     ([PUESTA §4](../docs/PUESTA-EN-MARCHA.md#4-primeras-comprobaciones)).
- **Prueba:**
  - el aviso de prueba de Telegram llega al celular;
  - se baja un archivo JSON con equipos, fases, ambientes y reglas. **Tiene credenciales: guardalo privado.**

#### Etapa D · El primer nodo

- **Qué se hace:** grabar un nodo y darlo de alta. El más simple es un Clima
  ([Armar el Clima](armar-el-clima.md#etapa-7--alta-en-canopilot)).
- **Prueba:** la tarjeta del nodo deja de decir **Nuevo**, y sus lecturas aparecen en Estado
  ([PUESTA §4](../docs/PUESTA-EN-MARCHA.md#4-primeras-comprobaciones)).

#### Etapa E · Que se caiga y vuelva

- **Qué se hace:** con el nodo andando, apagar el master 5 minutos y volver a prenderlo. La PC, con Inicio → Apagar:
  cerrar sólo el programa no prueba nada, porque se relanza solo a los ~6 s. La Pi o el ESP32-S3, desenchufándolos.
- **Prueba:** al volver, las lecturas aparecen solas en Estado. Mientras no está, los nodos repiten lo que venían
  haciendo ([SISTEMA §5.8](../docs/SISTEMA.md#58-cuando-falta-el-master)). El master no puede avisar su propia caída:
  con la PC o la Pi, te avisa el check de afuera si lo configuraste (la PC:
  [Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc); la Pi:
  [README del master](../recipes/master/README.md#sin-esp32-el-master-en-linux-raspberry-pi)).

## 3. Fotos de control

Una carpeta para el master, con las fotos nombradas por etapa (por ejemplo `S2-microsd.jpg`).

| Etapa | Qué fotografiar |
|---|---|
| P1 | El Programador de tareas, con `Canopilot master`. |
| L1 | La salida de `systemctl status canopilot-master`. |
| S2 | El módulo microSD, con cada Dupont y su GPIO legibles. |
| S3 | La placa perforada o el shield, de los dos lados. |
| A | La reserva de la IP en el router. |
| C | La pantalla de Ajustes, sin el token de Telegram a la vista. |

## Seguí en

- El camino principal sigue con **una salida y un objetivo**: la Potencia con un equipo
  ([Armar el tablero](armar-el-tablero.md)) y un ambiente en Control que lo maneje
  ([13 · La web del master](../aprender/13-web-del-master.md)). Es el mismo orden de [Instalar Canopilot](instalar.md).
- [13 · La web del master](../aprender/13-web-del-master.md).
- [PUESTA-EN-MARCHA §0, §3 y §4](../docs/PUESTA-EN-MARCHA.md).
- [SISTEMA §5.8](../docs/SISTEMA.md#58-cuando-falta-el-master): qué hacen los nodos sin master.
- [README del master](../recipes/master/README.md).
- [Mantener el master](mantener-el-master.md): actualizar, mover, desinstalar y restaurar un respaldo.
- [Entrar desde afuera](entrar-desde-afuera.md).
- [Todas las guías](README.md).
