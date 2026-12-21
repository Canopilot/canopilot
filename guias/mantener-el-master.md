**Español** · [English](mantener-el-master.en.md)

# Mantener el master

Lo que se hace con un master que ya anda: leer la clave si te la olvidaste, actualizarlo, pasarlo a otra PC, sacarlo,
volver a cargar un respaldo, cambiar la WiFi y reemplazar un nodo. Vale para la PC con Windows y para la Raspberry Pi;
el ESP32-S3 se aclara donde cambia.
Cómo se arma: [Armar el master](armar-el-master.md).

**Ir a:** [Contraseña](#me-olvidé-la-contraseña) · [Actualizar](#actualizar-el-master) · [Mover a otra PC](#mover-el-master-a-otra-pc) · [Desinstalar](#desinstalar-el-master) · [Bajar un respaldo](#bajar-un-respaldo) · [Restaurar un respaldo](#restaurar-un-respaldo) · [Cambié la WiFi](#cambié-el-router-o-la-clave-de-la-wifi) · [Reemplazar un nodo](#reemplazar-un-nodo-que-se-rompió) · [El instalador dice que ya hay un master](#el-instalador-dice-que-esta-pc-ya-tiene-un-master) · [Puerto 8080 tomado](#el-instalador-dice-que-el-puerto-8080-está-tomado)

## Me olvidé la contraseña

La clave de la web (usuario `admin`) se guarda en claro en el master y en cada respaldo que bajaste: alcanza con
leerla, sin reiniciar nada.

- **PC con Windows:** con la cuenta de Windows que instaló el master, abrí PowerShell (Inicio → escribí `powershell`) y
  pegá esto:

  ```powershell
  Select-String -Path $env:USERPROFILE\canopilot-master\estado\settings.json -Pattern '"web_password":"[^"]*"' | ForEach-Object { $_.Matches.Value }
  ```

  Sale `"web_password":"tu-clave"`: la clave es lo que está entre las segundas comillas.
- **Raspberry Pi o Linux:** en la terminal de la Pi, o por SSH:

  ```
  sudo grep -o '"web_password":"[^"]*"' /var/lib/canopilot/estado/settings.json
  ```

- **ESP32-S3:** no hay un archivo para abrir. Si tenés un respaldo bajado, abrilo con el Bloc de notas y buscá
  `web_password`: es la misma clave. Sin respaldo, hay que borrar la flash del master (`esptool erase-flash`), volver a
  grabarlo ([Cómo grabar](../recipes/master/README.md#cómo-grabar)) y configurarlo de nuevo: la clave vuelve a ser
  `canopilot`.

Entrá con esa clave y, si querés otra: **Más → Sistema → Ajustes → Acceso**, **Contraseña** y **Repetir contraseña**,
**Guardar cambios**. El navegador te la vuelve a pedir una vez.

## Actualizar el master

En la PC y la Pi conserva la config y los datos. Se actualiza el master; los nodos no se tocan.

1. **Mirá qué versión tenés:** **Más → Sistema → Ajustes**, abajo de todo, dice «Versión …». Si es la de la
   [última versión](https://github.com/canopilot/canopilot/releases/latest), no hay nada que hacer.
2. **Bajá el paquete nuevo** como la primera vez: el `.zip` para la PC
   ([Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc)), el `.tar.gz` para la Pi
   ([README del master](../recipes/master/README.md#sin-esp32-el-master-en-linux-raspberry-pi)).
3. **Instalalo encima:**
   - PC: extraé el zip, entrá a la carpeta que hay adentro y doble clic en el **instalar** que en la columna **Tipo**
     dice «Script de comandos de Windows». Con la misma cuenta de Windows de la primera vez y sin mover la carpeta. Por
     lo general no pide permisos. El puerto queda el de antes, y al final dice que tu configuración y tu clave quedaron
     como estaban.
   - Pi: en la carpeta nueva, `sudo ./instalar.sh`. `--datos` y `--puerto` quedan como estaban si no los repetís.
   - ESP32-S3: bajá un respaldo y volvé a grabarlo con ESPHome ([Cómo grabar](../recipes/master/README.md#cómo-grabar));
     desde la segunda vez va por la red.
4. **Comprobá:** abajo de todo en Ajustes está la versión nueva, y Estado muestra las lecturas. Mientras el master se
   reinicia, los nodos siguen con lo que venían haciendo ([SISTEMA §5.8](../docs/SISTEMA.md#58-cuando-falta-el-master)).

**Si la versión nueva no arranca** (el instalador dice que el master no responde): la que había quedó en la carpeta
`anterior` (PC: dentro de `canopilot-master`; Pi: `/opt/canopilot-master/anterior`). Para volver, instalá de nuevo el
paquete de la versión anterior, que está en [Releases](https://github.com/canopilot/canopilot/releases). Instalar otra
vez la que no arranca no pierde esa copia. La config y los datos no se tocan.

**Los nodos** siguen andando con el firmware que tienen y siguen dados de alta. Un nodo grabado desde
[canopilot.com](https://canopilot.com) mira cada 12 h si el sitio tiene otra versión (necesita salida a internet); si
la hay, en **Más → Equipos** (en la compu, el menú está a la izquierda) la tarjeta del nodo muestra **Actualizar a**
y la versión, en la tarjeta misma: no está en su **Más**. Tocalo: el nodo baja esa versión, firmada por el proyecto, se reinicia y vuelve en
un minuto o dos. Nunca se actualiza solo. Antes de grabar cierra el CO₂, la bomba y las zonas, y la Potencia apaga
las lámparas hasta que el master las vuelve a pedir ([Qué no hace Canopilot](que-no-hace.md)): conviene
actualizarla con las luces apagadas.

- **Un nodo de fábrica sin el botón,** si tiene salida a internet, tiene un firmware de antes del botón: grabalo una
  vez desde el sitio, como la
  primera vez ([Instalar Canopilot §3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)), sin marcar «Erase
  device»: así conserva sus ajustes.
- **Un nodo con tu receta** (lo grabaste con ESPHome) no tiene el botón: se actualiza por WiFi con ESPHome, con la IP del
  nodo en lugar del puerto COM ([Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)). Para pasar un nodo de
  fábrica a tu receta, la primera vez va por USB: el de fábrica sólo acepta programas firmados por el proyecto. Sin el
  botón, `(hay uno más nuevo)` junto al firmware avisa que otro nodo del mismo tipo tiene uno más nuevo.
- **Una Potencia o un Riego con relés que disparan en alto** (con tu receta y `reles_invertidos: "false"`) no se graban
  desde el navegador: el firmware de fábrica invierte todas las salidas, y lámparas, válvula de CO₂ y bomba quedan
  prendidas mientras el master las ve apagadas.

## Mover el master a otra PC

Hay un master por sala: el viejo se saca antes de restaurar en el nuevo. Mientras no hay master, los nodos repiten lo
que venían haciendo ([¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md#1-qué-hace-cada-cosa)).

1. **En la PC vieja, bajá el respaldo** ([Bajar un respaldo](#bajar-un-respaldo)) y pasalo a la PC nueva.
2. **En la PC nueva, instalá el master** ([Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc)). Abre en
   Estado, todavía sin equipos.
3. **Sacá el master viejo:** [Desinstalar el master](#desinstalar-el-master), sin borrar su carpeta todavía.
4. **Pasale la IP al nuevo:** en el router, cambiá la MAC de la reserva de la PC vieja por la de la nueva
   (`ipconfig /all`, como en Instalar Canopilot §2). Si la IP la fijaste en Windows, poné la misma en la nueva. Con
   otra IP, los nodos buscan la hora en `pool.ntp.org` ([Qué no hace Canopilot](que-no-hace.md)).
5. **Restaurá el respaldo** en el master nuevo: [Restaurar un respaldo](#restaurar-un-respaldo).
6. **Los gráficos** (opcional, sin probar): copiá los archivos de la carpeta `datos` del master viejo
   (`%USERPROFILE%\canopilot-master\datos` en Windows, `/var/lib/canopilot/datos` en la Pi) a la `datos` del nuevo, sin
   reemplazar el de hoy.
7. **Lo que no viaja en el respaldo:** el aviso de afuera (`latido.txt`), y que la PC no se suspenda, prenda sola y no
   se quede en «Reparación automática» ([Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc)).
8. **Comprobá:** Estado muestra las lecturas de todos los nodos. Cuando todo anda, borrá la carpeta del master viejo.

## Desinstalar el master

- **Windows:** como administrador. Inicio → escribí `powershell` → clic derecho → **Ejecutar como administrador**, y
  pegá:

  ```powershell
  Unregister-ScheduledTask -TaskName 'Canopilot master' -Confirm:$false
  Get-CimInstance Win32_Process -Filter "Name = 'powershell.exe'" | Where-Object { $_.CommandLine -like '*canopilot-master\correr.ps1*' } | ForEach-Object { taskkill.exe /F /PID $_.ProcessId }
  Get-Process cp_master_host -ErrorAction SilentlyContinue | ForEach-Object { taskkill.exe /F /PID $_.Id }
  Remove-NetFirewallRule -Group 'canopilot'
  ```

  Quita la tarea, para el programa y saca sus reglas del firewall. Queda la carpeta `canopilot-master` en tu carpeta de
  usuario, con la config y los datos: borrala sólo si ya bajaste el respaldo y no querés los gráficos.
- **Raspberry Pi o Linux:** los comandos de
  [instalarlo](../recipes/master/README.md#sin-esp32-el-master-en-linux-raspberry-pi), con
  `sudo ./instalar.sh --desinstalar` en la última línea. Saca el servicio y el
  programa, y deja la config y los datos en `/var/lib/canopilot` y en la carpeta de `--datos`. No saca Tailscale.

## Bajar un respaldo

**Más → Sistema → Ajustes → Respaldo → Descargar respaldo.** Bajá uno al terminar de configurar y otro cada vez que
cambies algo grande.

- Lleva los equipos, las fases, los ambientes, las reglas, la sala y los ajustes, con el token de Telegram y la clave
  de la web.
- No lleva los datos de los gráficos ni las Notas de Estado.
- **Tiene las claves: guardalo privado.**

## Restaurar un respaldo

Carga un archivo de **Descargar respaldo** en este master y reemplaza lo que hay.

1. **Abrí Restaurar respaldo:** **Más → Sistema → Ajustes → Respaldo → Restaurar respaldo**.
2. **Elegí el archivo:** **Elegir archivo**. Muestra «Esto se va a cargar, en lugar de lo que hay ahora» con los equipos,
   los ambientes, las fases, las reglas y la sala.
   - Si dice que no es un respaldo de Canopilot, no es el que baja **Descargar respaldo**.
3. **Bajá la configuración actual** con **Descargar…**, por si querés volver.
4. **Restaurá:** **Restaurar respaldo** y **Confirmar restauración**. Si dice que el respaldo es de una versión más
   nueva, [actualizá el master](#actualizar-el-master) y repetí.

Qué pisa: todo lo que lleva el respaldo (equipos, ambientes, fases, sensores virtuales, reglas, tareas, atajos, sala,
cámaras en la PC y la Pi, y ajustes). La clave de la web y el token de Telegram pasan a ser los del respaldo. Antes de
cargarlo apaga las salidas de la configuración actual y suelta los manuales y la cola de riego: elegí un momento en que
no moleste. No toca los datos de los gráficos, el historial de avisos ni las Notas.

Al terminar, arriba de Ajustes aparece la tarjeta **Revisión tras restaurar**. Se queda, en todos los navegadores, hasta
que tocás **Listo**:

- **Equipos:** «Todos los equipos contestaron», o «Sin contacto todavía: …» con **Ir a Equipos**. Al principio es
  normal. Si sigue, el equipo está apagado, en otra WiFi o cambió de IP: en su tarjeta, **Corregir dirección**.
- **Inventario:** «Inventario sin diferencias». Con «Inventario distinto, …», al equipo le falta una señal que tenía el
  respaldo o tiene una salida nueva: **Revisar bornes**.
- **Salidas:** «Todas las salidas informaron», o «Salidas sin informe: …» con **Ir a Estado**.
- **Reglas y Tareas:** «Reglas en revisión» o «Tareas en revisión», con **Ir a Reglas** o **Ir a Tareas**. Revisá cada
  una antes de habilitarla.

La tarjeta se vuelve a mirar sola mientras falta algo. Cuando todo está en orden, **Listo**.

## Cambié el router o la clave de la WiFi

Cada nodo guarda la WiFi en su placa y no se entera del cambio. Casi todos se pasan a la red nueva desde el celular,
sin regrabarlos.

Mientras tanto, los nodos sin WiFi no ven al master: la Potencia y el Riego repiten lo de los dos días anteriores, las
luces siguen su horario y el CO₂ queda cerrado
([¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md#1-qué-hace-cada-cosa)). Si la Potencia va por cable
y el master sigue en la red, el master la sigue manejando: sin las lecturas de los Clima, los ambientes apagan sus
salidas hasta que vuelvan ([Avisos › Clima](avisos.md#3-clima)).

1. **La red nueva, de 2,4 GHz:** los ESP32 no ven la de 5 GHz. Qué conviene en el router:
   [Problemas comunes del master](../recipes/master/README.md#problemas-comunes).
2. **El master primero:**
   - PC o Pi: conectala a la red nueva y reservá su IP en el router, como en
     [Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc); mejor la misma de antes. Con otra IP cambia la
     dirección de la web, y los nodos buscan la hora en `pool.ntp.org` ([Qué no hace Canopilot](que-no-hace.md)).
   - ESP32-S3: si la red vieja todavía anda, cargale la nueva desde **Más → Sistema → Ajustes → WiFi del master**,
     **Red** y **Clave**. Si no, a los 90 s sin red levanta «cp-master rescate»: conectate desde el celular con la
     clave `fallback_password` de `recipes/secrets.yaml` y, en la página que se abre, elegí la red nueva y escribí su
     clave.
3. **Después los nodos, de a uno, los Clima primero:** así, cuando vuelven la Potencia y el Riego, el master ya tiene
   lecturas. A los 10 min sin WiFi, cada nodo levanta su propia red, con su nombre: `cp-clima-` y seis letras y
   números, `cp-potencia`, `cp-riego` (`cp-riego-` y seis más si lo grabaste desde el sitio) o `cp-aire`.
   1. En el celular, conectate a esa red. La clave es `canopilot` si lo grabaste desde el sitio, o `fallback_password`
      de `recipes/secrets.yaml` si lo grabaste con tu receta.
   2. En la página que se abre, elegí la red nueva, escribí su clave y guardá.
   3. Si a los 10 min no aparece su red, desenchufá el nodo, volvé a enchufarlo y esperá otros 10 min. En la Potencia,
      eso deja las luces apagadas hasta que vuelva el master.
4. **Con tu receta, corregí `recipes/secrets.yaml`:** `wifi_ssid`, `wifi_password` y, si cambió, `master_ip`. La WiFi
   que cargaste en la página puede perderse en la próxima grabación, y ahí vale la de ese archivo.
5. **Los que no tienen esa página:**
   - La Cámara: corregí `recipes/secrets.yaml` y volvé a grabarla por USB
     ([Instalar › Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)).
   - La 8DI-8RO (Potencia o Riego) que va por cable: pasale el cable al router nuevo. Su WiFi, si la cargaste, se cambia como en
     el paso 3, con el cable desenchufado ([Placas Waveshare](../Nodos/Potencia/PINOUT.md#placas-waveshare)).
   - Los enchufes Shelly o Tasmota: como dice su manual ([Enchufes WiFi §4](enchufes-wifi.md#4-ponelo-en-tu-wifi)).
6. **En Más → Equipos:** si el router les dio otra IP, el master encuentra a los nodos solo, por su nombre. Al que siga
   sin señal: en su tarjeta, **Corregir dirección**, con la IP de la lista de equipos conectados del router.
7. **Comprobá:** Estado muestra las lecturas de todos los nodos y ningún equipo queda sin señal.

## Reemplazar un nodo que se rompió

La placa nueva toma el lugar de la vieja y se queda con sus reglas y ambientes; lo que guardaba la placa vieja no
vuelve.

1. **Anotá la IP del viejo:** **Más → Equipos**, en su tarjeta, **Conexión**.
2. **Quitá el viejo:** en su tarjeta, **Quitar equipo** y **Confirmar: quitar …**
   ([Usar el master › Reemplazar un equipo](usar-el-master.md#reemplazar-un-equipo)).
3. **Grabá la placa nueva** con la misma receta y las mismas claves: desde el sitio, como la primera vez
   ([Instalar Canopilot §3](instalar.md#3-grabá-el-primer-clima-desde-el-navegador)), con la misma WiFi; o con tu
   receta y el mismo `recipes/secrets.yaml`, la primera vez por USB
   ([Instalar › Sin navegador](instalar.md#sin-navegador-grabar-con-esphome)).
4. **Dale la IP del viejo:** en el router, reservá esa IP con la MAC de la placa nueva, como la de la PC en
   [Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc); si estaba reservada para la vieja, cambiá la MAC.
   La MAC está en la lista de equipos conectados del router. Desenchufá el nodo y volvé a enchufarlo para que tome la
   IP. Sin la misma IP, el master no ofrece el traslado.
5. **Si no aparece como Nuevo:** una Potencia, un Aire o un Riego grabados con tu receta se llaman igual que el viejo,
   y un nombre quitado no vuelve a entrar solo. En **Dados de baja**, **Volver a agregar**.
6. **Dalo de alta con lo del viejo:** su tarjeta **Nuevo** dice «Hay un equipo quitado en esta dirección…»: dejá
   elegido **Trasladar …** con el nombre del viejo. En un nodo con salidas, si dice «Este equipo estuvo antes:
   ¿restaurar sus salidas?», tocá **Restaurar salidas**. Terminá el alta como la primera vez
   ([PUESTA-EN-MARCHA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos)).
7. **Comprobá:** en PowerShell, en la carpeta del repo:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools/bringup.ps1 -Nodo <ip-del-nodo>
   ```

   Bien si termina en `bringup: 0 fallas`. Busca el master en el `master_ip` de `recipes/secrets.yaml`; si no lo
   tenés, sumá `-Master <ip-del-master>:8080`. Si pide clave, es la de la web. Sin el repo: la tarjeta ya no dice
   **Nuevo** y Estado muestra sus lecturas.

**Qué se conserva y qué no:**

- **Pasan al nuevo:** con **Trasladar**, las señales de las reglas, los ambientes y los sensores virtuales; con
  **Restaurar salidas**, la función de cada salida. Sólo las que se llaman igual en el nuevo: con otra placa o receta,
  revisá las que falten.
- **No entran en el traslado** las tareas ni los atajos: revisalos en **Tareas** y **Atajos**.
- **Los gráficos y el historial** del viejo conservan sus claves anteriores.
- **Vuelve a lo de fábrica lo que vive en la placa:** las protecciones de cada salida y, en la Potencia, «CO2 tope por
  hora» y «CO2 pulso máximo». Cargá de nuevo el tope con tu caudal
  ([15 › Práctica](../aprender/15-garrafa-regulador-caudal.md#práctica-leer-el-caudal-y-calcular-tu-tope)).
- **No trae la historia del respaldo:** si falta el master en su primer día, sus salidas quedan apagadas
  ([¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md#1-qué-hace-cada-cosa)).

## El instalador dice que esta PC ya tiene un master

Hay un master por PC, y la tarea de Windows lo lanza desde la carpeta de la cuenta que lo instaló. El mensaje dice desde
cuál.

- **Querías actualizarlo:** iniciá sesión en Windows con la cuenta que lo instaló y repetí
  [Actualizar el master](#actualizar-el-master).
- **Querías pasarlo a otra cuenta o carpeta:** es [Mover el master a otra PC](#mover-el-master-a-otra-pc), con la misma
  PC.

## El instalador dice que el puerto 8080 está tomado

El mensaje nombra el programa que usa ese puerto. Sin resolverlo, el master arrancaría y se caería una y otra vez, por
eso no sigue. Dos salidas:

- **Cerrá ese programa** y volvé a instalar.
- **Instalá en otro puerto.** En la carpeta del zip, hacé clic en la barra de direcciones del Explorador, escribí `cmd`
  y Enter. En esa ventana:

  ```
  instalar.cmd -Puerto 8081
  ```

  La web queda en `http://<ip-de-la-pc>:8081/cp/`, y al actualizar se conserva: no hace falta repetir `-Puerto`. En
  la Pi es `--puerto 8081`, y también se conserva.

## Qué no sirve como master

- **Una Mac (macOS):** no hay programa para macOS.
- **Un NAS:** sin probar. El paquete de Linux instala sólo en un Linux de 64 bits con systemd, y si no los tiene el
  instalador lo dice y no instala nada.
- **Un Linux de 32 bits, o una Raspberry Pi 1, 2 o Zero (la primera):** igual, el instalador lo dice y no instala
  nada.
- **Un Windows que no sea 10 u 11 de 64 bits:** sin probar.
- **Una PC que se duerme o se apaga:** con la PC dormida no hay master ([Instalar Canopilot §2](instalar.md#2-instalá-el-master-en-la-pc)).

## Seguí en

- [Armar el master](armar-el-master.md): las tres opciones de master, por etapas.
- [README del master](../recipes/master/README.md): cada opción del instalador.
- [Todas las guías](README.md).
