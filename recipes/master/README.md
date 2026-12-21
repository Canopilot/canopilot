**Español** · [English](README.en.md)

# Receta `master` — el master de la sala

Archivo: [`../master.yaml`](../master.yaml).

## Qué hace

Es el cerebro de la sala:
- descubre los equipos de la red y te deja darlos de alta;
- corre fases, luces, controladores, reglas y riego;
- manda las órdenes a los nodos, Shelly y Tasmota;
- guarda los datos en la microSD;
- avisa por Telegram;
- sirve la web en `http://<ip-del-master>/cp/`.

Con el master caído, cada nodo nuestro repite lo que venía haciendo (ver las recetas de nodo).

## Piezas

| Pieza | Para qué | Notas |
|---|---|---|
| ESP32-S3 N16R8 (16 MB flash, 8 MB PSRAM octal), placa tipo DevKitC-1 | el master | la receta usa `board: esp32-s3-devkitc-1` |
| Módulo microSD por SPI + tarjeta | datos por día en CSV | opcional: sin SD quedan sólo las últimas horas en la web, y la web lo avisa |
| Fuente 5 V USB | alimentación | — |

## Cableado

> Con PSRAM octal, GPIO26 a GPIO37 están tomados por la memoria: no usarlos.

| Señal microSD | GPIO del S3 |
|---|---|
| CS | GPIO10 |
| MOSI | GPIO11 |
| CLK | GPIO12 |
| MISO | GPIO13 |
| VCC / GND | 3V3 (o 5 V si el módulo tiene regulador) / GND |

Sin SD, borrá el bloque `sd:` de `cp_master` en la receta.

![Esquema del master: ESP32-S3 con el módulo microSD por SPI; CS en GPIO10, MOSI en GPIO11, CLK en GPIO12, MISO en GPIO13, VCC a 3V3 y GND a GND](diagramas/esquema.png)

## Cómo grabar

1. Instalá Python, el código y ESPHome 2026.11.3 como en
   [Instalar › Sin navegador](../../guias/instalar.md#sin-navegador-grabar-con-esphome), pasos 1 a 3.
2. Copiá `recipes/secrets.example.yaml` como `recipes/secrets.yaml`. Poné tu red WiFi y cambiá
   `fallback_password`: es la clave de la red de rescate del master (mínimo 8 caracteres).
3. Conectá el S3 por USB y corré en PowerShell, en la carpeta del repo:

   ```powershell
   $env:ESPHOME_ESP_IDF_PREFIX = 'C:\ESPHome\idf'
   .venv\Scripts\esphome run recipes\master.yaml
   ```

   La primera línea es obligatoria en Windows: sin ella, las herramientas del ESP32 van a una ruta demasiado larga y
   la compilación falla (trampa T18 de `docs/ARQUITECTURA.md`).
4. La receta trae OTA: después de la primera carga por USB, las actualizaciones van por red.

## Cómo dejarlo andando

1. En el router, **reservá una IP fija** para el master. Los nodos lo usan como primer servidor de
   hora: esa IP va en `master_ip` de `recipes/secrets.yaml`, que leen todas las recetas de nodo.
2. Entrá a `http://<ip-del-master>/cp/` desde el celular. En una instalación nueva, el usuario es `admin` y la
   contraseña es `canopilot`. Cambiala en Ajustes.
3. **Ajustes:** nombre de la sala, Telegram si lo querés y,
   si hace falta, otra red WiFi. Al guardar la red, el master se reinicia y se conecta a la nueva.
4. **Equipos:** los nodos ESPHome y los Shelly aparecen solos como nuevos. Los Tasmota no se
   anuncian: agregalos por IP. Tocá cada uno, decile qué es y qué Función tiene cada entidad, y dalo de
   alta. Un equipo sin alta no recibe órdenes.
5. **Fases, Control y Reglas:** cargá tu ciclo. Los valores de fábrica son de ejemplo.

## Sin ESP32: el master en una PC con Windows

Si en la red hay una PC que está siempre prendida, puede ser el master. Hace lo mismo que el ESP32, con
la misma lógica y la misma web.

### Instalarlo (o actualizarlo)

No hace falta instalar nada antes. En la PC que va a quedar prendida:

1. Bajá [canopilot-master-pc.zip](https://github.com/canopilot/canopilot/releases/latest/download/canopilot-master-pc.zip),
   la última versión. Queda en **Descargas**.
2. Clic derecho sobre el zip → **Extraer todo** → **Extraer**. Si Windows dice que hace un examen de seguridad,
   esperá unos segundos: es normal. Se abre una carpeta con otra carpeta adentro: entrá.
3. Doble clic en **instalar**. Hay dos con ese nombre: el que va dice «Script de comandos de Windows» en la columna
   **Tipo**.
4. Si Windows avisa «Editor desconocido», tocá **Ejecutar**.
5. Pide permiso de administrador dos veces: tocá **Sí** las dos. Si el segundo no aparece, está titilando un escudo en
   la barra de tareas: tocalo.
6. Al terminar, la ventana negra dice `listo` y la dirección para el celular (empieza con `http://` y termina en
   `:8080/cp/`). Anotala y cerrá la ventana con cualquier tecla.
7. En el celular, conectado a la misma WiFi, abrí esa dirección. El navegador pide usuario y contraseña: `admin` y
   `canopilot`. Arriba dice «Usás contraseña de fábrica»: tocá **Cambiarla** y poné una tuya.

Listo: queda andando solo, también después de reiniciar la PC. Después, reservá en el router la IP de la PC y seguí
desde el paso 3 de [Cómo dejarlo andando](#cómo-dejarlo-andando).

Para actualizar a una versión nueva, lo mismo con el zip nuevo: por lo general no pide permisos y conserva la config y
los datos. Si la ventana negra termina en un error, o para pasarlo a otra PC, desinstalarlo o restaurar un respaldo:
[Mantener el master](../../guias/mantener-el-master.md).

### Cómo funciona

Cambia esto respecto del ESP32:

- los datos van a `datos\` (un CSV por día, el mismo formato; se bajan desde la web);
- la config queda en `estado\`;
- Telegram sale por el `curl.exe` de Windows;
- la hora es la de Windows, y el master se la pasa a los nodos por UDP/123.

Desde el repo, con g++:

```
bash sim/build.sh
powershell -NoProfile -ExecutionPolicy Bypass -File tools/pc-master/instalar.ps1
```

- La primera vez pide privilegios de administrador, para dos reglas de firewall del grupo `canopilot` (la
  web, desde la red local y desde Tailscale; la hora y el descubrimiento, sólo desde la red local) y para
  la tarea `Canopilot master`.
- Queda en `%USERPROFILE%\canopilot-master\`, con el log en `master.log`. **24/7, sin botón de apagado**,
  en tres capas:
  1. el supervisor (`correr.ps1`) lo reinicia a los ~6 s si se cae; si su tick lleva más de 120 s sin avanzar
     (`tick_age_ms` de `/cp/api/ping`, ajustable con `-TickMaxS`) o si deja de contestar el ping 1 min, lo mata y lo
     reinicia. El ping no espera al tick: un tick lento (el disco, una compilación) ya no lo hace matar;
  2. la tarea `Canopilot master` lanza el supervisor **al prender la PC, sin esperar sesión**, y lo
     relanza cada 1 min si murió (corre como el usuario, S4U; el mutex hace que un segundo supervisor
     salga solo);
  3. afuera de la PC: si `latido.txt` tiene una URL (un check de healthchecks.io con aviso a Telegram),
     el supervisor la llama una vez por minuto mientras el master contesta. Si se corta la luz, la red o
     Windows, deja de llegar y el aviso sale de afuera.
- **La PC no se suspende sola:** mientras corre el supervisor, Windows no la suspende por inactividad (el mismo
  pedido que hace un reproductor de video; queda anotado en `master.log`). **No frena lo que hace la persona:**
  cerrar la tapa, el botón de encendido o Inicio → Suspender la duermen igual, y en las notebooks nuevas (con espera
  moderna) apagar la pantalla también. Por eso, igual: **Suspender en Nunca** y, en una notebook, la tapa en «No hacer
  nada» y la pantalla en Nunca, enchufada ([Instalar Canopilot](../../guias/instalar.md#2-instalá-el-master-en-la-pc)).
- Lo que no cubre el software: la PC tiene que **volver a prender sola** cuando vuelve la luz (BIOS,
  «Restore on AC power loss» en *Power On*), y Windows no tiene que quedarse en «Reparación automática»
  si la luz se corta dos veces mientras arranca ([prueba larga §0](../../docs/PRUEBA-LARGA.md)). Si el
  master falta igual, los nodos entran en respaldo y repiten lo que venían haciendo.
- La web queda en `http://<ip-de-la-pc>:8080/cp/`. En el router reservá la IP de la PC: esa IP va en
  `master_ip` de `recipes/secrets.yaml`, que leen todas las recetas de nodo.
- Desde afuera de casa, y para instalar la web como app en el celular (https): Tailscale en la PC y
  `tailscale serve --bg 8080` ([Entrar desde afuera de casa](../../guias/entrar-desde-afuera.md)).
- `estado\settings.json` guarda el token de Telegram y la contraseña de la web, como la flash del
  ESP32. No compartas esa carpeta.
- Desde la PC no anda un Shelly con contraseña (usa digest). Sin contraseña, sí.
- Para sacarlo de la PC: [Desinstalar el master](../../guias/mantener-el-master.md#desinstalar-el-master).

## Sin ESP32: el master en Linux (Raspberry Pi)

Una Raspberry Pi, o cualquier equipo con Linux, también puede ser el master. Es el mismo programa que el de la PC con
Windows: misma lógica, misma web, mismos datos. Con Tailscale se entra desde el celular afuera de casa
([Entrar desde afuera de casa](../../guias/entrar-desde-afuera.md)).

> En una Raspberry Pi todavía no se probó: el paquete está probado en una PC con Debian 13.

Sirve:

- una Raspberry Pi 3, 4, 5 o Zero 2 W con **Raspberry Pi OS de 64 bits** (bullseye o más nuevo);
- cualquier PC o notebook con Debian, Ubuntu o derivados de 64 bits, con systemd.

No sirve una Pi 1, 2 o Zero (la primera), ni un sistema de 32 bits: el instalador lo dice y no instala nada.

**Los datos, en un pendrive o disco USB.** Una Pi arranca de la microSD, y una microSD que escribe todo el día se
puede dañar con un corte de luz; si se daña, el master no vuelve a arrancar. Con los datos en la microSD funciona igual,
pero la web lo avisa siempre. Mejor todavía: que la Pi arranque de un disco USB (Pi 4 y 5).

Instalar o actualizar, en la Pi, con la última versión (conserva la config y los datos; al actualizar, `--datos` y
`--puerto` quedan como estaban si no los repetís):

```
cd "$(mktemp -d)"    # una carpeta vacía: así el cd de abajo encuentra una sola
curl -fLO https://github.com/canopilot/canopilot/releases/latest/download/canopilot-master-linux.tar.gz
tar xzf canopilot-master-linux.tar.gz
cd canopilot-master-linux-*/
sudo ./instalar.sh --datos /mnt/usb/canopilot --tailscale
```

Si dice que no encuentra `curl`: `sudo apt install curl`.

- `--datos <carpeta>`: dónde van los datos. Sin esta opción, `/var/lib/canopilot/datos` (la microSD en una Pi). El
  pendrive tiene que montarse solo al arrancar (una línea en `/etc/fstab`; ver abajo).
- `--tailscale`: instala Tailscale y muestra un link para entrar a tu cuenta. Después intenta `tailscale serve`, para
  tener https; la primera vez Tailscale pide activarlo con otro link. Sin esta opción, la web anda sólo en casa.
- `--puerto <n>`: el puerto de la web, 8080 si no se dice.
- `--desinstalar`: lo saca. No borra la config ni los datos, ni saca Tailscale.

Cómo queda:

- el programa en `/opt/canopilot-master/`; la config en `/var/lib/canopilot/estado/`; el log en
  `/var/lib/canopilot/master.log`;
- corre como el usuario `canopilot`, sin root. Sólo tiene permiso para el puerto 123 (la hora de los nodos);
- **24/7**: el servicio `canopilot-master` arranca al prender, sin sesión, y systemd lo relanza a los 6 s si se cae.
  El vigía (`canopilot-vigia.timer`, cada 30 s) lo reinicia si el tick lleva más de 120 s sin avanzar o si no contesta
  el ping durante 1 min;
- aviso de afuera, como en Windows: si `/var/lib/canopilot/latido.txt` tiene una URL (un check de healthchecks.io con
  aviso a Telegram), el vigía la llama mientras el master contesta;
- **la hora:** una Pi no tiene pila de reloj (salvo la Pi 5 con su pila). Al arrancar tiene la hora del último apagado
  hasta que la sincroniza por internet. Hasta entonces el master queda **sin hora**, como un ESP32 recién prendido: no
  se la pasa a los nodos y la web dice «Sin hora del master». La toma del celular cuando abrís la web, y la del sistema
  apenas sincroniza;
- la web queda en `http://<ip-de-la-pi>:8080/cp/`, con usuario `admin` y clave `canopilot`: cambiala apenas entrás,
  en **Más → Sistema → Ajustes → Acceso**. En el router reservá la IP de la Pi: esa IP va en `master_ip` de
  `recipes/secrets.yaml`, que leen todas las recetas de nodo;
- `/var/lib/canopilot/estado/settings.json` guarda el token de Telegram y la contraseña de la web. No lo compartas;
- como en Windows, no anda un Shelly con contraseña (usa digest). Sin contraseña, sí.

Ver el estado y el log:

```
systemctl status canopilot-master
tail -f /var/lib/canopilot/master.log
```

**El pendrive, montado solo al arrancar.** Formatealo en ext4 (se borra lo que tenga), y agregalo a `/etc/fstab` por su
etiqueta (el `mkfs` de abajo se la pone); `nofail` hace que la Pi arranque igual si el pendrive no está:

```
lsblk -f                                   # buscá el pendrive (sda1)
sudo mkfs.ext4 -L canopilot /dev/sda1      # sólo la primera vez: borra el pendrive
sudo mkdir -p /mnt/usb
echo 'LABEL=canopilot /mnt/usb ext4 defaults,noatime,nofail 0 2' | sudo tee -a /etc/fstab
sudo mount -a
findmnt /mnt/usb                           # tiene que mostrar el pendrive; si no muestra nada, no se montó
```

Desde el repo, en Linux con Docker: `CANDIDATE_COMMIT=$(git rev-parse HEAD) bash tools/linux-master/empaquetar.sh`
arma el mismo paquete en `.build/release/`.

Los nodos viven en `Nodos/<Nodo>/<nodo>.yaml` (versionados; incluyen `../../recipes/packages/`).
Una copia privada `recipes/mi-*.yaml` sigue siendo ignorada por git. Para grabar desde Windows,
`tools/flash.ps1 Nodos/Riego/riego.yaml COMn` la primera vez por USB,
y después con la IP del nodo en lugar del COM. No graba si `secrets.yaml` sigue con la WiFi de ejemplo.

## Problemas comunes

- **Cambié la red desde la web y el master no volvió.** Si no puede conectarse (por ejemplo, clave mal
  escrita), el master levanta su propia red **«cp-master rescate»** con la clave `fallback_password`.
  Conectate con el celular: se abre el portal para elegir la red y escribir la clave de nuevo.
- **No conecta a la WiFi o se cae seguido.** El ESP32 sólo usa 2,4 GHz. En el router:
  - WPA2-AES (no WPA3);
  - modo mixto n/ax (nunca «sólo ax»);
  - canal fijo 1, 6 u 11;
  - ancho de 20 MHz;
  - band steering apagado.
- **«Sin hora».** No hay internet para SNTP. Con abrir la web desde el celular alcanza: el master
  toma la hora del teléfono. Estado muestra cuánto falta para el corte. (La luz encendida completa
  su franja según el tiempo transcurrido y queda apagada hasta recuperar hora confiable; las reglas
  por hora y las transiciones programadas de fase quedan en pausa.)
- **«No hay dónde guardar el historial».** No hay tarjeta, no montó o el cableado está mal. El resto funciona igual.
- **Un nodo no aparece como nuevo.** Tiene que estar en la misma red y con `web_server:` (las
  recetas de nodo ya lo traen). Revisá que no esté en otra VLAN o red de invitados.
- **«X sin señal».** El equipo no habló en 5 minutos: sin alimentación, fuera de la red, o
  cambió de IP y todavía no se volvió a anunciar.
- **No me acuerdo la contraseña.** El usuario es `admin`. Una instalación nueva arranca con `canopilot`. En la PC y en
  la Pi la clave queda en `estado\settings.json` (en la Pi, `/var/lib/canopilot/estado/settings.json`) y en cada
  respaldo, en `web_password`: [cómo leerla](../../guias/mantener-el-master.md#me-olvidé-la-contraseña). En el ESP32-S3
  no hay archivo: si ya la cambiaste y no la recordás ni tenés un respaldo, hay que borrar la flash del master (por
  ejemplo `esptool erase-flash`), volver a grabar y configurar de nuevo.
