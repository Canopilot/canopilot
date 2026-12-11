**Español** · [English](13-web-del-master.en.md)

# 13 · La web del master, primeros pasos

No hace falta hardware: la portada del sitio trae esta misma web manejando una sala simulada
([README › Probalo sin hardware](../README.md#probalo-sin-hardware)). Para tener la tuya, [Armar el master](../guias/armar-el-master.md).

## Para qué te sirve en Canopilot

- **Todo se configura acá, desde el celular y sin recompilar:** fases, ambientes, reglas y avisos
  ([SISTEMA §3](../docs/SISTEMA.md#3-principios-que-deciden-los-empates)).
- **Un nodo recién grabado no hace nada hasta que lo das de alta.** Aparece como **Nuevo**: el master lo lee, pero no
  le manda órdenes ([SISTEMA §5.1](../docs/SISTEMA.md#51-alta-de-un-dispositivo)).
- **Los avisos te llegan por Telegram,** si lo configurás ([SISTEMA §5.10](../docs/SISTEMA.md#510-alertas)).

## Teoría mínima

**Dónde está.** Con el master de PC, en `http://<ip-del-master>:8080`, desde el celular o cualquier PC de tu red
([PUESTA §0](../docs/PUESTA-EN-MARCHA.md#0-una-sola-vez-antes-de-empezar)).

**Dónde está cada pantalla.** En el celular, abajo hay una barra: **Estado**, **Control**, **Gráficos** y **Más**. En
la compu no hay botón **Más**: todo está en la columna de la izquierda.

- **Control** tiene cuatro pestañas: **Ambiente** (los objetivos de temperatura, humedad y CO₂, y qué equipo los
  cumple), **Reglas**, **Atajos** y **Tareas**.
- **Más** abre Riego, Cámara (sólo si tenés una), Fases, Luces, Aire, Equipos y Ajustes.
- **Riego** tiene tres pestañas: **Hoy**, **Programas** e **Instalación**.

Qué se hace en cada pantalla, paso a paso: [Usar el master, pantalla por pantalla](../guias/usar-el-master.md).

**Estado** es la portada de la sala: la fase, cada medición con su objetivo, las salidas con quién las maneja, los
atajos como «Estoy en la sala» y los avisos activos.

**Equipos** (Más → Equipos) tiene una tarjeta por equipo. El master encuentra solos los nodos de tu red.
Con Equipos vacío dice «Conectá tu equipo; va a aparecer acá.» y vuelve a mirar sola mientras la pantalla está abierta.
Si alguno no aparece, se suma por IP en **Agregar equipo** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.md#2-grabar-los-otros-nodos)).

**Dar de alta** es decirle al master qué es cada cosa: el nombre del equipo, qué es, y el nombre y el **rol** de cada
entidad ([PUESTA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos)).

**El rol** dice para qué está cada salida: deshumidificador, extractor, luz, válvula de CO₂, bomba, zona de riego. Con
eso el master sabe qué ambiente o regla la usa. Varias salidas con el mismo rol se prenden juntas, y una sin rol la
maneja una regla o tu mano ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)). La web muestra sólo lo que
existe: sin sensor de CO₂ no hay ambiente de CO₂ ([SISTEMA §5.1](../docs/SISTEMA.md#51-alta-de-un-dispositivo)).

**A mano.** En Estado, cada salida tiene **ON**, **AUTO** y **OFF**. ON u OFF le gana a reglas y ambientes, y arranca
sin vencimiento: queda así hasta que tocás **AUTO**. Para que vuelva sola, poné los minutos en **Cambiar duración**.
Si algo queda en manual más de 12 h, te avisa ([SISTEMA §5.11](../docs/SISTEMA.md#511-la-web-del-master)).

**Avisos.** De fábrica ya avisan, entre otros: un equipo sin señal a los 5 minutos; un sensor sin lectura y una luz
prendida en la noche a los 10; la humedad arriba de 85 %; y la temperatura, la humedad o el CO₂ lejos del objetivo
durante 15 minutos. Los de temperatura alta y baja vienen en 0, que es «no avisar»
([SISTEMA §5.10](../docs/SISTEMA.md#510-alertas)). La lista entera y qué hacer con cada uno: [Avisos](../guias/avisos.md).
Se ajustan en Ajustes → Avisos,
donde también se configura Telegram: pegás el token del bot (te lo da @BotFather:
[Telegram](https://core.telegram.org/bots/tutorial#obtain-your-bot-token)), le escribís cualquier cosa al bot, tocás
**Buscar el chat** y elegís el tuyo; sale un aviso de prueba. El master busca la conversación por vos
([Telegram](https://core.telegram.org/bots/api#getupdates)), y si algo falla (el token mal copiado, que nadie le
escribió todavía, un webhook) te dice qué hacer. El token no se muestra ni va al log.

**Contraseña.** En una instalación nueva, el usuario es `admin` y la contraseña es `canopilot`, ya activa. Cambiala
en Ajustes → Acceso. Usá la web en tu red y, desde afuera, con una VPN
([README › Seguridad](../README.md#seguridad)).

## Práctica: recorrer la sala simulada

**Necesitás:** el celular o la PC, con la portada del sitio abierta en «La web del master · simulada». Tocá
**Tocá para probarla**. Nada de lo que hagas se guarda.

**Hacés:**

1. En **Estado**, anotá la fase, el CO₂ y si dice «En objetivo». Anotá también qué salidas están prendidas.
2. En **Más → Equipos**, abrí la tarjeta de la Potencia y mirá qué salidas tiene.
3. Volvé a **Estado**. En **Salidas**, elegí una apagada y tocá **ON**. Después abrí **Cambiar duración**, destildá
   **Sin vencimiento**, poné 5 en **Minutos** y tocá **ON** otra vez.
4. Tocá **AUTO** en esa salida.

**Tenés que ver:**

- **Paso 1:** cada medición dice su objetivo y si está en objetivo.
- **Paso 2:** cada salida con el nombre de lo que maneja: aire, CO₂, deshumidificador, luces.
- **Paso 3:** la salida prendida, primero con «Manual · sin vencimiento» y, con los minutos, «Manual · quedan …» con la
  cuenta regresiva.
- **Paso 4:** vuelve a lo que decide el ambiente. Si el ambiente la tenía apagada, se apaga.

Con tu primer nodo de verdad, el alta va como en la guía de ese nodo; por ejemplo,
[Armar el Clima, etapa 7](../guias/armar-el-clima.md#etapa-7--alta-en-canopilot).

## Errores típicos

- **Esperar que un nodo Nuevo obedezca.** No recibe órdenes hasta que lo das de alta.
- **Olvidarse algo en manual.** Un ON u OFF a mano no vence solo: queda hasta **AUTO**. Estado lo marca «Manual · sin
  vencimiento» y a las 12 h sale el aviso «… está en manual hace más de 12 h».
- **Dos salidas con el mismo rol, esperando que se turnen.** Se prenden juntas.
- **Buscar un ambiente sin su sensor.** La web no lo ofrece: primero el sensor, dado de alta.
- **Dejar los avisos de temperatura en 0.** No avisan.
- **No probar Telegram.** El aviso que no llega se descubre el día que hacía falta.
- **Abrir la web a internet.** Va sin cifrar. Para entrar de afuera, VPN.
- **Escribir mal la clave al cambiar la WiFi del master.** No se pierde: levanta su propia red de rescate, «cp-master
  rescate», para que la corrijas ([SISTEMA §5.11](../docs/SISTEMA.md#511-la-web-del-master)). La tarjeta **WiFi del
  master** existe sólo con el master en un ESP32-S3; en una PC o una Raspberry Pi, la red es la del equipo.
- **Creer que te va a avisar si se cae.** El master no puede avisar su propia caída. Con el master en una PC, te
  avisa un check de afuera, si lo configurás ([README del master](../recipes/master/README.md#sin-esp32-el-master-en-una-pc-con-windows)).

## Seguí en

- [PUESTA-EN-MARCHA §3 y §4](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos): el alta de cada nodo y las primeras
  comprobaciones.
- [Usar el master, pantalla por pantalla](../guias/usar-el-master.md): Fases, Gráficos, Tareas, Equipos y Ajustes.
- [Avisos](../guias/avisos.md): qué significa cada uno y qué hacer.
- [SISTEMA §5](../docs/SISTEMA.md#5-cómo-se-comporta): fases, ambientes, reglas y avisos, en detalle.
- [ATAJOS](../docs/ATAJOS.md): «Estoy en la sala» y «Fumigar».
- [Armar el master](../guias/armar-el-master.md).
- [Todas las lecciones](README.md).
