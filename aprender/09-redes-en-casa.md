**Español** · [English](09-redes-en-casa.en.md)

# 09 · Redes en casa

No hace falta hardware: alcanza con una PC con Windows y la configuración del router. Si ya grabaste un nodo, la
práctica también lo busca.

## Para qué te sirve en Canopilot

- **Todo es local, sin nube.** Internet se usa para los avisos por Telegram y para ver si hay otra versión de un nodo
  ([Preguntas frecuentes](../FAQ.md)).
- **Los nodos van por la WiFi de 2,4 GHz:** no ven la de 5 GHz ([Instalar › Antes de empezar](../guias/instalar.md#antes-de-empezar)).
  La Potencia y el Riego con la Waveshare 8DI-8RO van por WiFi o, si querés, por cable de red
  ([PINOUT de Potencia](../Nodos/Potencia/PINOUT.md#placas-waveshare)): lo de 2,4 GHz les toca sólo sin cable; lo demás, siempre.
- **La web del master está en una IP:** `http://<ip-del-master>:8080/cp/` (en el ESP32-S3, sin `:8080`). Si la IP cambia, cambia la dirección, y
  los nodos, que le piden la hora al master, la buscan en `pool.ntp.org`
  ([PUESTA §0](../docs/PUESTA-EN-MARCHA.md#0-una-sola-vez-antes-de-empezar)).
- **Grabar por WiFi (OTA) y abrir la web de un nodo** van a su IP ([10 · Grabar y leer logs](10-grabar-y-logs.md)).

## Teoría mínima

**La red de casa** es la de tu router: lo que se conecta a él, por WiFi o por cable, se ve entre sí. El master, los
nodos y el celular van en la misma red, no en la de invitados
([Instalar §4](../guias/instalar.md#4-conectá-el-sensor-y-dalo-de-alta-en-el-master)).

**2,4 y 5 GHz.** Un router puede armar dos redes WiFi, una en cada banda. La radio del ESP32 es sólo de 2,4 GHz
([Espressif](https://documentation.espressif.com/esp32_datasheet_en.pdf)): la de 5 GHz ni aparece en su lista. Si tu
router tiene dos redes, los nodos van a la de 2,4.

**IP.** Es la dirección de cada equipo en la red: cuatro números del 0 al 255 separados por puntos. Con la máscara
`255.255.255.0`, los tres primeros son los de tu red, iguales en todos los equipos, y el último es el de cada uno. El
router es la **puerta de enlace**, y su IP casi siempre termina en 1 ([Instalar §2](../guias/instalar.md#2-instalá-el-master-en-la-pc)).

**DHCP.** Es lo que reparte las IP: cuando un equipo se conecta, el router le da una libre de su rango, que se ve en
su sección DHCP. Los nodos y el master la piden así, y nada asegura que el router les dé siempre la misma.

**MAC.** Es el número propio de la placa de red de cada equipo: seis pares de letras y números, como
`A1-B2-C3-D4-E5-F6`. Con ella el router sabe quién es quién.

**Reserva de IP.** Le dice al router: «a esta MAC, siempre esta IP».

- **El master la necesita.** Con la PC, como en [Instalar §2](../guias/instalar.md#2-instalá-el-master-en-la-pc); si
  tu router no tiene reserva, ahí mismo dice cómo fijarla en Windows. Con la Pi o el ESP32-S3, su MAC y su IP están en
  la lista de equipos conectados del router ([Armar el master › Etapa A](../guias/armar-el-master.md#etapa-a--la-ip-fija)).
- **Un enchufe WiFi, también:** si su IP cambia, el master lo pierde ([Enchufes WiFi §4](../guias/enchufes-wifi.md#4-ponelo-en-tu-wifi)).
- **Un nodo, si querés.** El master lo encuentra solo por su nombre (mDNS) y, si el router le da otra IP, lo sigue: no
  lo toma como nuevo ([13 · La web del master](13-web-del-master.md#teoría-mínima)). Reservarla sirve para grabarlo
  por OTA o abrir su web siempre en la misma dirección.

![El router reparte las IP y es la puerta de enlace; el master con IP reservada, los nodos por WiFi de 2,4 GHz, la Potencia 8DI-8RO por WiFi o por cable y el celular, también por 5 GHz, en la misma red; la red de invitados queda afuera](img/09-red-de-casa.svg)

## Dónde ver la IP de un nodo

- **En el master:** **Más → Equipos**, en su tarjeta, **Editar equipo** › **Conexión** (en uno **Nuevo**, **Detalle
  y conexión** › **Conexión**). Dice `ESPHome · <IP>:80`.
- **En el router:** en la lista de equipos conectados, con su MAC. Si muestra nombres, los nodos se llaman `cp-` y su
  tipo, como `cp-potencia`; el Clima y el Riego grabados desde el navegador llevan además el final de su MAC, como
  `cp-clima-a1b2c3` ([ESPHome](https://esphome.io/components/esphome/)).
- **En el log**, al grabarlo por USB ([10](10-grabar-y-logs.md#práctica-grabar-un-nodo-y-leer-su-ip)).

## Práctica: encontrá tu PC en el router

**Necesitás:** una PC con Windows conectada a tu red (mejor la del master) y el usuario y la clave del router, que
suelen estar en una etiqueta del router. Si tenés un nodo grabado y prendido, también.

**Hacés:**

1. En la PC, abrí PowerShell (Inicio → escribí `powershell`) y escribí `ipconfig /all`. En el bloque que tiene
   «Puerta de enlace predeterminada», anotá la **Dirección física** (la MAC), la **Dirección IPv4**, la **Máscara de
   subred** y la **Puerta de enlace predeterminada**.
2. En el navegador, abrí la puerta de enlace y entrá con el usuario y la clave del router.
3. Buscá la lista de equipos conectados y, en ella, la MAC de tu PC.
4. Buscá la sección DHCP y anotá el rango que reparte.
5. Si tenés un nodo, buscalo en la misma lista y compará su IP con la de **Más → Equipos**, en su tarjeta,
   **Editar equipo** › **Conexión**.

**Tenés que ver:**

- **Paso 1:** con la máscara `255.255.255.0`, la IPv4 y la puerta de enlace empiezan con los mismos tres números.
- **Paso 3:** al lado de esa MAC, la misma IPv4 que dio `ipconfig`.
- **Paso 4:** si nunca le fijaste la IP, la de la PC cae adentro de ese rango.
- **Paso 5:** la misma IP en los dos lados.

Para que la del master no cambie, reservala: [Instalar §2](../guias/instalar.md#2-instalá-el-master-en-la-pc).

## Errores típicos

- **Un nodo en la de 5 GHz.** No la ve: va en la de 2,4 GHz.
- **La red de invitados.** El master y los nodos, en la misma red.
- **No reservar la IP del master.** Cuando cambia, la web abre en otra dirección y los nodos buscan la hora afuera
  ([PUESTA §0](../docs/PUESTA-EN-MARCHA.md#0-una-sola-vez-antes-de-empezar)).
- **Reservar con la MAC equivocada.** La WiFi y el cable de una PC tienen cada uno la suya: va la del bloque que tiene
  puerta de enlace ([Instalar §2](../guias/instalar.md#2-instalá-el-master-en-la-pc)).
- **Cambiar la PC del master sin pasarle la reserva.** En el router, la MAC de la reserva se cambia por la de la PC
  nueva ([Mover el master a otra PC](../guias/mantener-el-master.md#mover-el-master-a-otra-pc)).
- **Una clave de WiFi mal escrita.** A los 10 min, el nodo arma su propia red, `cp-…`: conectate desde el celular y
  elegí tu WiFi ([Instalar §3](../guias/instalar.md#3-grabá-el-primer-clima-desde-el-navegador)).
- **Un nodo lejos del router.** Su tarjeta en Equipos dice «señal … dBm (débil)» por debajo de −75 dBm; la 8DI-8RO por WiFi no la muestra ([PINOUT](../Nodos/Potencia/PINOUT.md#placas-waveshare)).

## Seguí en

- [Instalar §2](../guias/instalar.md#2-instalá-el-master-en-la-pc): reservar la IP de la PC, paso a paso.
- [Armar el master › Etapa A](../guias/armar-el-master.md#etapa-a--la-ip-fija): la IP fija con la Pi o el ESP32-S3.
- [¿Qué pasa si se corta la luz o la WiFi?](../guias/cortes-de-luz-y-wifi.md).
- [Entrar desde afuera de casa](../guias/entrar-desde-afuera.md): la web del master fuera de casa.
- [Todas las lecciones](README.md).
