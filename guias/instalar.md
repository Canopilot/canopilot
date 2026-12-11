**Español** · [English](instalar.en.md)

# Instalar Canopilot

De la compra a la sala, sin programar. El master va en una PC con Windows, con un instalador. Los nodos se graban
desde el navegador en [canopilot.com](https://canopilot.com), sin instalar programas.

Si ya sabés, alcanza con los títulos. Si no, seguí cada paso en orden: cada uno termina en algo que se ve.

## Antes de empezar

- **Una PC con Windows 10 u 11 de 64 bits que pueda quedar siempre prendida.** Es el master. Sirve una vieja. También va en una
  Raspberry Pi (todavía sin probar) o en un ESP32-S3 (todavía sin probar en placa): [Armar el master](armar-el-master.md).
  Una Mac no sirve: [qué no sirve como master](mantener-el-master.md#qué-no-sirve-como-master).
- **WiFi de 2,4 GHz.** Los ESP32 no ven la de 5 GHz. Si tu router tiene dos redes, usá la de 2,4.
- **Chrome o Edge en una compu**, para grabar los nodos. Desde el celular no se puede.
- **Un cable USB de datos.** Muchos cables de cargar el celular sólo cargan, y la compu no ve la placa.
- **Entrar a la configuración del router**, para reservar una IP ([§2](#2-instalá-el-master-en-la-pc)). La
  dirección y la clave suelen estar en una etiqueta del router.
- **Telegram en el celu**, si querés los avisos.
- Recomendado: mirá la demo de [canopilot.com](https://canopilot.com). Es la web real del master, con una sala
  inventada.

## 1. Elegí qué armar y comprá las piezas

- En [canopilot.com](https://canopilot.com), **¿Qué querés lograr?**: tildás lo que querés y te dice qué nodos, qué
  piezas, cuánto salen y en qué orden.
- **Recomendado: empezá por un Clima solo.** Es una placa ESP32 DevKit, un sensor SHT3x o SHT4x y cables Dupont hembra-hembra. Mide
  temperatura y humedad, y no toca 220 V. Lo demás se suma después.
- Qué comprar y qué evitar: [Qué comprar](que-comprar.md). En la mesa alcanza con el cable USB; el tester y el
  soldador hacen falta al llevarlo a la sala ([Herramientas](herramientas.md)).
- Antes de comprar, los límites: [Qué no hace Canopilot](que-no-hace.md).

## 2. Instalá el master en la PC

- Bajá `canopilot-master-pc-<versión>.zip` de la
  [última versión](https://github.com/canopilot/canopilot/releases/latest): está abajo de todo, en **Assets**.
- Extraé el zip (clic derecho → **Extraer todo**). Adentro hay dos **instalar**: hacé doble clic en el que, al pasar
  el mouse, dice «Script de comandos de Windows». Si Windows avisa «Editor desconocido», tocá **Ejecutar**. Pide
  permiso de administrador dos veces: tocá **Sí** las dos; si el segundo no aparece, tocá el escudo que titila en la
  barra de tareas. Al final muestra la dirección de la web, que termina en `:8080/cp/`: anotala. El detalle:
  [README del master](../recipes/master/README.md#instalarlo-o-actualizarlo).
- Abrí esa dirección en el celular, conectado a la misma WiFi. Usuario `admin`, clave `canopilot`: cambiala apenas
  entrás.
- **Si la ventana negra termina en un error**, dice qué pasó: [esta PC ya tiene un master](mantener-el-master.md#el-instalador-dice-que-esta-pc-ya-tiene-un-master)
  o [el puerto 8080 está tomado](mantener-el-master.md#el-instalador-dice-que-el-puerto-8080-está-tomado). Más adelante,
  para actualizarlo, pasarlo a otra PC, sacarlo o si olvidaste la clave: [Mantener el master](mantener-el-master.md).
- **Que la PC no se suspenda nunca: con la PC dormida no hay master.** El master le pide a Windows que no la
  suspenda sola, pero **eso no frena lo que hacés vos**: cerrar la tapa, el botón de encendido o Inicio → Suspender la
  duermen igual. Por eso, igual: en Configuración de Windows → Sistema → Energía (o «Inicio/apagado y suspensión»),
  **Suspender: Nunca**. En una notebook, además, que cerrar la tapa no haga nada (Panel de control → Opciones de
  energía → Elegir el comportamiento del cierre de la tapa) y, enchufada, que la pantalla no se apague nunca: en las
  notebooks nuevas, apagar la pantalla también la duerme. En una PC de escritorio, la pantalla sí puede apagarse.
- **Reservá la IP de la PC en el router**, así la dirección de la web no cambia:
  1. En la PC, abrí PowerShell (Inicio → escribí `powershell`) y escribí `ipconfig /all`. En el bloque de tu conexión
     (WiFi o Ethernet: el que tiene una «Puerta de enlace predeterminada»), anotá la **Dirección física** (la MAC,
     tipo `A1-B2-C3-D4-E5-F6`), la **Dirección IPv4** y la **Puerta de enlace predeterminada**.
  2. En el navegador, abrí la puerta de enlace que anotaste (casi siempre termina en 1) y entrá con el usuario y la
     clave de la etiqueta del router.
  3. Buscá la parte de DHCP: «Reserva de direcciones», «Address reservation», «Static lease» o «IP fija». Agregá una
     con la MAC y la IPv4 que anotaste, y guardá.
  4. **Si tu router no tiene esa opción**, fijala en Windows: Configuración → Red e Internet → tu conexión →
     Asignación de IP → **Editar** → **Manual**, con IPv4 activado. Poné la IPv4 que anotaste con el último número cambiado
     por 200, máscara `255.255.255.0` (o longitud de prefijo `24`), la puerta de enlace que
     anotaste y DNS `8.8.8.8`. Ese 200 tiene que quedar fuera del rango que reparte el router (se ve en su sección DHCP):
     si cae adentro, usá otro número.
     **La dirección de la web cambia:** ahora es `http://<la IPv4 con el 200>:8080/cp/`. Anotala en lugar de la de antes
     y usá esa en el celular.
- **Que la PC prenda sola cuando vuelve la luz** (recomendado): al prenderla, apretá varias veces F2, F10 o Supr
  (según la marca) para entrar al BIOS, y poné «Restore on AC power loss» en **Power On**; el nombre cambia según la
  marca. Si no lo tiene (pasa en muchas notebooks), después de un corte que agote la batería el master no vuelve
  hasta que la prendas vos.
- **Que Windows no se quede esperando:** si la luz se corta dos veces seguidas mientras Windows arranca, aparece
  «Reparación automática» y espera a que alguien apriete Enter: el master no vuelve. Para evitarlo: Inicio → escribí
  `powershell` → clic derecho → **Ejecutar como administrador**, pegá estas dos líneas y reiniciá una vez:

  ```powershell
  bcdedit /set "{current}" recoveryenabled No
  bcdedit /set "{current}" bootstatuspolicy IgnoreAllFailures
  ```

  Para deshacerlo: `bcdedit /set "{current}" recoveryenabled Yes`.
- **Aviso si se cae el master** (opcional): el master no puede avisar que se apagó él mismo. En
  [healthchecks.io](https://healthchecks.io) creá un check con período de 1 minuto y gracia de 5, y sumale Telegram
  (en **Integrations**). Copiá su URL (`https://hc-ping.com/…`). En PowerShell, escribí
  `notepad $env:USERPROFILE\canopilot-master\latido.txt`, decí que sí a crearlo, pegá la URL y guardá. **Bien si:**
  con la PC apagada 10 minutos, te llega el aviso.
- **Comprobá:** reiniciá la PC y, sin tocar nada, la web vuelve a abrir en la misma dirección.

## 3. Grabá el primer Clima desde el navegador

- En [canopilot.com](https://canopilot.com), en la tarjeta del Clima, **Grabar**. Elegí tu placa.
- Enchufá **la placa sola**, sin sensores, a la compu. Tocá **Conectar** y elegí su puerto: suele decir CP210x,
  CH340 o USB JTAG. Después, **Install**. Graba en uno o dos minutos: **no la desenchufes hasta que diga
  «Installation complete!»**.
- **Si la lista de puertos está vacía:** probá con otro cable. Si sigue vacía, falta el driver del chip USB de la
  placa: el de los [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) o el de los
  [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html).
- **Si dice que no pudo conectar:** mantené apretado el botón **BOOT** de la placa mientras tocás Conectar, y
  soltalo cuando empieza a grabar. En el C3 SuperMini: desenchufala, volvé a enchufarla con BOOT apretado y soltalo.
- Al terminar pide la WiFi: elegí la de 2,4 GHz, poné la clave y esperá «Device connected to the network!».
- **Si te salteaste la WiFi o la clave estaba mal:** la placa arma su propia red, `cp-…`, con la clave `canopilot`.
  Conectate desde el celu y elegí tu WiFi.
- La Cámara y el master ESP32-S3 todavía no se graban desde el navegador: van [con ESPHome](#sin-navegador-grabar-con-esphome).

## 4. Conectá el sensor y dalo de alta en el master

- **Con la placa desenchufada**, uní el sensor a la placa con cuatro cables Dupont hembra-hembra. Nunca cables con
  la placa prendida. Vale igual para SHT3x y SHT4x. Guiate por lo que dice impreso al lado de cada pin: GPIO21 puede
  decir 21, D21 o G21.

  | Sensor | Placa ESP32 DevKit | C3 SuperMini |
  |---|---|---|
  | VCC (o VIN) | 3V3 | 3V3 (o 3.3) |
  | GND | GND | GND (o G) |
  | SDA | GPIO21 | GPIO6 |
  | SCL | GPIO22 | GPIO7 |

- Volvé a enchufarla. En el master, **Más → Equipos** (en la compu, el menú está a la izquierda), aparece
  **Clima 1** como **Nuevo**: tocalo. Ya trae marcadas la temperatura y la humedad: tocá
  **Registrar las 2 marcadas** (con más sensores, el número es otro).
- **Si no aparece en un minuto:** tocá **Actualizar lista**. La PC y la placa tienen que estar en la misma WiFi (no
  en la de invitados). Si sigue sin aparecer: **Agregar equipo**, con el tipo ESPHome (viene puesto), la IP de la
  placa (está en la lista de equipos conectados del router) y un nombre, y tocá **Agregar**.
- **Comprobá:** la temperatura y la humedad aparecen en **Estado**.
- **Prueba de la sal** (recomendada; no hace falta para empezar): lleva de 8 a 12 horas. Dejá el sensor en un frasco
  con tapa hermética, junto a sal fina con unas gotas de agua (una pasta, no un charco), sin tocarla. Al final
  tendría que marcar 75,3 %. La diferencia va en **Más → Equipos**, tarjeta del Clima › **Editar equipo**, **Corrección** de la humedad, y
  es 75,3 menos lo que marca: si marca 78,6 %, poné −3,3
  ([el detalle](../Nodos/Clima/README.md#calibrar-humedad-prueba-de-la-sal)).
- **Avisos por Telegram:** en **Más → Sistema → Ajustes → Avisos** pegás el token del bot que te da @BotFather, le escribís al bot,
  tocás **Buscar el chat** y te llega un aviso de prueba ([13 · La web del master](../aprender/13-web-del-master.md)).
- **Bajá un respaldo:** **Más → Sistema → Ajustes → Respaldo**, **Descargar respaldo**. Tiene tus claves:
  guardalo privado. Cómo se carga de nuevo: [Restaurar un respaldo](mantener-el-master.md#restaurar-un-respaldo).

Con esto ya tenés la sala medida, con gráficos y avisos.

## 5. Sumá lo que controla

- **Antes, [00 · Seguridad](../aprender/00-seguridad.md).** La Potencia y el Riego llevan 220 V: si nunca cableaste
  220 V, que lo haga un electricista ([Qué pedirle al electricista](que-pedirle-al-electricista.md)).
- **La primera salida:** la Potencia con un equipo, por ejemplo el deshumidificador, y un ambiente en **Control** que
  lo maneje con su objetivo ([¿Cómo controlo la humedad?](recorrido-humedad.md)). La Potencia Waveshare
  (ESP32-S3-ETH-8DI-8RO), la recomendada, va por cable de red al router y se alimenta aparte, con una fuente de 12 o
  24 V: se graba igual desde el navegador.
- **Lo demás, de a una cosa:** temperatura, riego, luces y cámara, cada una con su recorrido en
  [¿Qué querés lograr?](README.md#qué-querés-lograr). En el simulador se ve la web antes de comprar; las reglas y la
  cámara se prueban en el master real.
- **CO₂: la alarma independiente es recomendada:** es lo único que corta la válvula si falla el software o se pega el
  relé. Sin alarma, CH7 va directo a la válvula; con alarma, va en serie y se prueba antes de conectar la garrafa
  ([La alarma de CO₂](alarma-co2.md), [¿Cómo sumo CO₂?](recorrido-co2.md)).

## 6. Llevalo a la sala

- Lo que anduvo en la mesa con Dupont se suelda, o va a un shield de borneras, o a conectores tipo Wago
  ([14 · Unir cables](../aprender/14-unir-cables.md)).
- **Alimentación:** llevá 5 V y GND al pin 5V/VIN de cada nodo desde una fuente de 5 V, con cable de al menos
  0,5 mm² por polo hasta 10 m (1 mm² para el riego). En cada nodo, un capacitor de 1000 µF entre 5V/VIN y GND. La
  Potencia lleva su fuente adentro de la caja. Más lejos, fuente de 12 V y un buck por nodo, **ajustado con el tester
  antes de conectar el nodo** ([Qué comprar](que-comprar.md#fuente-central-de-5-v)). **Nunca la fuente y el USB a la
  vez.**
- Dónde va cada cosa y cómo se protege de la humedad: [Dónde va cada sensor](donde-va-cada-sensor.md) y
  [Montaje en una sala húmeda](montaje-sala-humeda.md).
- Imprimí el [Checklist de puesta en marcha](checklist-puesta-en-marcha.md) y tildá en orden las hojas que te tocan
  (lo dice arriba de todo).
- Opcional: la web desde afuera de casa, con Tailscale ([Entrar desde afuera](entrar-desde-afuera.md)).

## Sin navegador: grabar con ESPHome

Hace falta para la Cámara, para el master ESP32-S3 o para cambiar una receta. Es en la compu, una sola vez:

1. Instalá **Python 3.12 o 3.13**, de [python.org](https://www.python.org/downloads/windows/).
2. Bajá el repo (**Code → Download ZIP**, o `git clone`) y dejalo en una ruta corta, como `C:\canopilot`: si está
   muy adentro de otras carpetas, ESPHome falla por el largo de las rutas. Que `requirements.txt` quede directo adentro
   de esa carpeta.
3. En PowerShell, entrá a esa carpeta e instalá ESPHome en la versión fijada:

   ```powershell
   cd C:\canopilot
   py -3.12 -m venv .venv    # con Python 3.13: py -3.13
   .venv\Scripts\python -m pip install -r requirements.txt
   ```

4. Copiá `recipes\secrets.example.yaml` como `recipes\secrets.yaml` y completá la WiFi de 2,4 GHz, las dos claves
   (8 caracteres o más) y la IP del master. Con valores de ejemplo no graba.
5. Buscá el puerto de la placa: en PowerShell, con la placa desenchufada, escribí
   `[System.IO.Ports.SerialPort]::GetPortNames()`; enchufala y escribilo de nuevo: el que aparece de más es el de la
   placa (también se ve en el Administrador de dispositivos, en **Puertos (COM y LPT)**). Grabá con el script,
   cambiando `COMn` por ese puerto:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\flash.ps1 Nodos\Camara\camara.yaml COMn
   ```

   Las siguientes veces, por WiFi: la IP del nodo en lugar del COM. Para otro nodo, cambiá la receta por
   `Nodos\<Nodo>\<receta>.yaml`, por ejemplo `Nodos\Potencia\potencia.yaml` o `Nodos\Riego\riego.yaml`. Para cambiarle
   un valor, abrila con el Bloc de notas (`notepad Nodos\Potencia\potencia.yaml`), editá con espacios, no con Tab,
   guardá y grabá de nuevo. El master ESP32-S3:
   [README del master › Cómo flashear](../recipes/master/README.md#cómo-flashear).

**Los binarios que salen de acá llevan tu WiFi:** no los compartas. Más detalle:
[10 · Grabar y leer logs](../aprender/10-grabar-y-logs.md).

## Seguí en

- [Armar el master](armar-el-master.md): las tres opciones de master, por etapas.
- [Mantener el master](mantener-el-master.md): clave olvidada, actualizar, mover, desinstalar y restaurar.
- [Armar el Clima](armar-el-clima.md): del devkit al tubo en la sala.
- [PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.md): la instalación completa, paso por paso.
- [Glosario](../aprender/glosario.md): cada palabra técnica, en una línea.
- [Todas las guías](README.md).
