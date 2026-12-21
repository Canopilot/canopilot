**Español** · [English](13-web-del-master.en.md)

# 13 · La web del master, primeros pasos

No hace falta hardware: [la portada del sitio](https://canopilot.com/#muestra) trae esta misma web manejando una sala
simulada. Para tener la tuya, [Armar el master](../guias/armar-el-master.md).

## Para qué te sirve en Canopilot

- **Todo se configura acá, desde el celular y sin recompilar:** fases, ambientes, reglas y avisos
  ([SISTEMA §3](../docs/SISTEMA.md#3-principios-que-deciden-los-empates)).
- **Un nodo recién grabado no hace nada hasta que lo das de alta.** Aparece como **Nuevo**: el master lo lee, pero no
  le manda órdenes ([SISTEMA §5.1](../docs/SISTEMA.md#51-alta-de-un-dispositivo)).

Qué se hace en cada pantalla, paso a paso: [Usar el master, pantalla por pantalla](../guias/usar-el-master.md). Qué
significa cada aviso: [Avisos](../guias/avisos.md).

## Teoría mínima

**Dónde está.** En `http://<ip-del-master>:8080/cp/` (en el master ESP32-S3, sin `:8080`), desde el celular o cualquier PC de tu red
([PUESTA §0](../docs/PUESTA-EN-MARCHA.md#0-una-sola-vez-antes-de-empezar)). La primera entrada y el cambio de clave:
[Armar el master › Etapa C](../guias/armar-el-master.md#etapa-c--ajustes-y-respaldo).

**Equipos** (Más → Equipos) tiene una tarjeta por equipo. El master encuentra solos los nodos de tu red.
Con Equipos vacío dice «Conectá tu equipo; va a aparecer acá.» y vuelve a mirar sola mientras la pantalla está abierta.
Si alguno no aparece, se suma por IP en **Agregar equipo** ([PUESTA §2](../docs/PUESTA-EN-MARCHA.md#2-grabar-los-otros-nodos)).

**Dar de alta** es decirle al master qué es cada cosa: el nombre del equipo, qué es, y el nombre y la **Función** de
cada entidad ([PUESTA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos)).

**La Función** dice para qué está cada salida: deshumidificador, extractor, luz, válvula de CO₂, bomba, zona de riego.
Con eso el master sabe qué ambiente o regla la usa. Varias salidas con la misma Función se prenden juntas, y una sin
Función la maneja una regla o tu mano ([Potencia](../Nodos/Potencia/README.md#salidas-configurables)). La web muestra
sólo lo que existe: sin sensor de CO₂ no hay ambiente de CO₂ ([SISTEMA §5.1](../docs/SISTEMA.md#51-alta-de-un-dispositivo)).

## Práctica: recorrer la sala simulada

**Necesitás:** el celular o la PC, con la portada del sitio abierta en la sección «Mirá cómo decide». Tocá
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
- **Dos salidas con la misma Función, esperando que se turnen.** Se prenden juntas.
- **Buscar un ambiente sin su sensor.** La web no lo ofrece: primero el sensor, dado de alta.
- **No probar Telegram.** El aviso que no llega se descubre el día que hacía falta
  ([¿Cómo veo la temperatura y la humedad, y recibo avisos?](../guias/recorrido-clima-y-avisos.md#5-configurarlo-en-el-master)).
- **Abrir la web a internet.** Va sin cifrar. Para entrar de afuera, VPN
  ([Entrar desde afuera de casa](../guias/entrar-desde-afuera.md)).
- **Creer que te va a avisar si se cae.** El master no puede avisar su propia caída. Con el master en una PC, te
  avisa un check de afuera, si lo configurás ([README del master](../recipes/master/README.md#sin-esp32-el-master-en-una-pc-con-windows)).

## Seguí en

- [PUESTA-EN-MARCHA §3 y §4](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos): el alta de cada nodo y las primeras
  comprobaciones.
- [SISTEMA §5](../docs/SISTEMA.md#5-cómo-se-comporta): fases, ambientes, reglas y avisos, en detalle.
- [ATAJOS](../docs/ATAJOS.md): «Estoy en la sala» y «Fumigar».
- [Todas las lecciones](README.md).
