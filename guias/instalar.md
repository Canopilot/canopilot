**Español** · [English](instalar.en.md)

# Instalar Canopilot

De la compra a la sala, sin programar. Para empezar no hace falta instalar nada en la compu: el master va en una PC
con Windows con un instalador, y los nodos se graban desde el navegador en [canopilot.com](https://canopilot.com).

Si ya sabés, alcanza con los títulos. Si no, seguí cada paso en orden: cada uno termina en algo que se ve.

## Antes de empezar

- **Una PC con Windows que pueda quedar siempre prendida.** Es el master. Sirve una vieja. También va en una
  Raspberry Pi (todavía sin probar) o en un ESP32-S3 (todavía sin probar en placa): [Armar el master](armar-el-master.md).
- **WiFi de 2,4 GHz.** Los ESP32 no ven la de 5 GHz. Si tu router tiene dos redes, usá la de 2,4.
- **Chrome o Edge en una compu**, para grabar los nodos. Desde el celular no se puede.
- **Un cable USB de datos.** Muchos cables de cargar el celular sólo cargan, y la compu no ve la placa.
- **Entrar a la configuración del router**, para reservar una IP. La dirección y la clave suelen estar en una
  etiqueta del router.
- **Telegram en el celu**, si querés los avisos.
- Recomendado: mirá la demo de [canopilot.com](https://canopilot.com). Es la web real del master, con una sala
  inventada.

## 1. Elegí qué armar y comprá las piezas

- En [canopilot.com](https://canopilot.com), **¿Qué querés lograr?**: tildás lo que querés y te dice qué nodos, qué
  piezas, cuánto salen y en qué orden.
- **Recomendado: empezá por un Clima solo.** Es una placa ESP32 DevKit, un sensor SHT3x o SHT4x y cables Dupont. Mide
  temperatura y humedad, y no toca 220 V. Lo demás se suma después.
- Qué comprar y qué evitar: [Qué comprar](que-comprar.md). En la mesa alcanza con el cable USB; el tester y el
  soldador hacen falta al llevarlo a la sala ([Herramientas](herramientas.md)).
- Antes de comprar, los límites: [Qué no hace Canopilot](que-no-hace.md).

## 2. Instalá el master en la PC

- Bajá `canopilot-master-pc-<versión>.zip` de la
  [última versión](https://github.com/canopilot/canopilot/releases/latest): está abajo de todo, en **Assets**.
- Extraé el zip y ejecutá **instalar**. Aceptá los permisos de administrador. Al final muestra la dirección de la web:
  anotala. El detalle, con lo que puede preguntar Windows:
  [README del master](../recipes/master/README.md#instalarlo-o-actualizarlo).
- Abrí esa dirección en el celular, conectado a la misma WiFi. Usuario `admin`, clave `canopilot`: cambiala apenas
  entrás.
- **Que la PC no se suspenda nunca: con la PC dormida no hay master.** El master le pide a Windows que no la
  suspenda sola, pero **eso no frena lo que hacés vos**: cerrar la tapa, el botón de encendido o Inicio → Suspender la
  duermen igual. Por eso, igual: en Configuración de Windows → Sistema → Energía (o «Inicio/apagado y suspensión»),
  **Suspender: Nunca**. En una notebook, además, que cerrar la tapa no haga nada (Panel de control → Opciones de
  energía → Elegir el comportamiento del cierre de la tapa) y, enchufada, que la pantalla no se apague nunca: en las
  notebooks nuevas, apagar la pantalla también la duerme. En una PC de escritorio, la pantalla sí puede apagarse.
- **Reservá la IP de la PC en el router**, en la parte de DHCP («reserva de dirección» o «IP fija»). Así la
  dirección de la web no cambia.
- Recomendado: que la PC prenda sola cuando vuelve la luz. Es un ajuste del BIOS, «Restore on AC power loss» →
  **Power On**; el nombre cambia según la marca.
- **Comprobá:** reiniciá la PC y, sin tocar nada, la web vuelve a abrir en la misma dirección.

## 3. Grabá el primer Clima desde el navegador

- En [canopilot.com](https://canopilot.com), en la tarjeta del Clima, **Grabar**. Elegí tu placa.
- Enchufá **la placa sola**, sin sensores, a la compu. Tocá **Conectar** y elegí su puerto: suele decir CP210x,
  CH340 o USB JTAG. Después, **Install**.
- **Si la lista de puertos está vacía:** probá con otro cable. Si sigue vacía, falta el driver del chip USB de la
  placa: el de los [CP210x](https://www.silabs.com/developers/usb-to-uart-bridge-vcp-drivers) o el de los
  [CH340](https://www.wch-ic.com/downloads/CH341SER_EXE.html).
- **Si dice que no pudo conectar:** mantené apretado el botón **BOOT** de la placa mientras tocás Conectar, y
  soltalo cuando empieza a grabar.
- Al terminar pide la WiFi: elegí la de 2,4 GHz, poné la clave y esperá «Device connected to the network!».
- La Cámara y el master ESP32-S3 todavía no se graban desde el navegador: van [con ESPHome](#sin-navegador-grabar-con-esphome).

## 4. Conectá el sensor y dalo de alta en el master

- **Con la placa desenchufada**, conectá el sensor con cuatro cables Dupont, como dice
  [Armar el Clima](armar-el-clima.md). Nunca cables con la placa prendida.
- Volvé a enchufarla. En el master, **Más → Equipos** (en la compu, el menú está a la izquierda), aparece
  `cp-clima-…` como **Nuevo**: tocalo, dale la sala y un nombre corto, por ejemplo `clima1`, y tocá **Dar de alta**
  ([Armar el Clima › Alta](armar-el-clima.md#etapa-7--alta-en-canopilot)).
- **Comprobá:** la temperatura y la humedad aparecen en **Estado**. Antes de confiar en la humedad, hacé la
  [prueba de la sal](../Nodos/Clima/README.md#calibrar-humedad-prueba-de-la-sal).
- **Avisos por Telegram:** en **Más → Sistema → Ajustes → Avisos** pegás el token del bot que te da @BotFather, le escribís al bot,
  tocás **Buscar el chat** y te llega un aviso de prueba ([13 · La web del master](../aprender/13-web-del-master.md)).
- **Bajá un respaldo:** **Más → Sistema → Ajustes → Respaldo**, **Descargar respaldo**. Tiene tus claves:
  guardalo privado.

Con esto ya tenés la sala medida, con gráficos y avisos.

## 5. Sumá lo que controla

- **Antes, [00 · Seguridad](../aprender/00-seguridad.md).** La Potencia y el Riego llevan 220 V: si nunca cableaste
  220 V, que lo haga un electricista ([Qué pedirle al electricista](que-pedirle-al-electricista.md)).
- **La primera salida:** la Potencia con un equipo, por ejemplo el deshumidificador, y un ambiente en **Control** que
  lo maneje con su objetivo ([¿Cómo controlo la humedad?](recorrido-humedad.md)). La Potencia de referencia va por
  cable de red: se graba igual desde el navegador.
- **Lo demás, de a una cosa:** temperatura, riego, luces y cámara, cada una con su recorrido en
  [¿Qué querés lograr?](README.md#qué-querés-lograr). Cada recorrido se puede probar en el simulador antes de comprar.
- **CO₂: la alarma independiente es obligatoria**, cableada en serie con la válvula y probada antes de conectar la
  garrafa ([La alarma de CO₂](alarma-co2.md), [¿Cómo sumo CO₂?](recorrido-co2.md)).

## 6. Llevalo a la sala

- Lo que anduvo en la mesa con Dupont se suelda, o va a un shield de borneras, o a conectores tipo Wago
  ([14 · Unir cables](../aprender/14-unir-cables.md)).
- **Alimentación:** llevá 5 V y GND al pin 5V/VIN de cada nodo desde una fuente de 5 V, con cable de al menos
  0,5 mm² por polo, hasta 10 m. Más lejos, fuente de 12 V y un buck por nodo ([Qué comprar](que-comprar.md)).
  **Nunca la fuente y el USB a la vez.**
- Dónde va cada cosa y cómo se protege de la humedad: [Dónde va cada sensor](donde-va-cada-sensor.md) y
  [Montaje en una sala húmeda](montaje-sala-humeda.md).
- Imprimí el [Checklist de puesta en marcha](checklist-puesta-en-marcha.md) y tildalo en orden.
- Opcional: la web desde afuera de casa, con Tailscale ([Entrar desde afuera](entrar-desde-afuera.md)).

## Sin navegador: grabar con ESPHome

Hace falta para la Cámara, para el master ESP32-S3 o para cambiar una receta. Es en la compu, una sola vez:

1. Instalá **Python 3.12 o 3.13**, de [python.org](https://www.python.org/downloads/windows/).
2. Bajá el repo (**Code → Download ZIP**, o `git clone`) y dejalo en una ruta corta, como `C:\canopilot`: si está
   muy adentro de otras carpetas, ESPHome falla por el largo de las rutas.
3. En PowerShell, en esa carpeta, instalá ESPHome en la versión fijada:

   ```powershell
   py -3.12 -m venv .venv    # con Python 3.13: py -3.13
   .venv\Scripts\python -m pip install -r requirements.txt
   ```

4. Copiá `recipes\secrets.example.yaml` como `recipes\secrets.yaml` y completá la WiFi de 2,4 GHz, las dos claves
   (8 caracteres o más) y la IP del master. Con valores de ejemplo no graba.
5. Enchufá la placa y mirá qué puerto COM aparece nuevo. Grabá con el script, cambiando `COMn` por ese puerto:

   ```powershell
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\flash.ps1 Nodos\Camara\camara.yaml COMn
   ```

   Las siguientes veces, por WiFi: la IP del nodo en lugar del COM. El master ESP32-S3:
   [README del master › Cómo flashear](../recipes/master/README.md#cómo-flashear).

**Los binarios que salen de acá llevan tu WiFi:** no los compartas. Más detalle:
[10 · Grabar y leer logs](../aprender/10-grabar-y-logs.md).

## Seguí en

- [Armar el master](armar-el-master.md): las tres opciones de master, por etapas.
- [Armar el Clima](armar-el-clima.md): del devkit al tubo en la sala.
- [PUESTA-EN-MARCHA](../docs/PUESTA-EN-MARCHA.md): la instalación completa, paso por paso.
- [Glosario](../aprender/glosario.md): cada palabra técnica, en una línea.
- [Todas las guías](README.md).
