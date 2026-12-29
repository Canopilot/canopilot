**Español** · [English](README.en.md)

# Nodo Potencia

**Qué te deja hacer:** que el master prenda y apague los equipos de la sala: el deshumidificador, el calefactor, el
extractor, las luces con su DIM y la válvula de CO₂. Es el nodo de controlar la humedad, la temperatura, las luces y
el CO₂. Recorridos: [Controlar la humedad](https://canopilot.com/guias/recorrido-humedad.html),
[Controlar la temperatura](https://canopilot.com/guias/recorrido-temperatura.html), [Manejar las luces](https://canopilot.com/guias/recorrido-luces.html) y
[Sumar CO₂](https://canopilot.com/guias/recorrido-co2.html).

**Qué necesitás:** una placa Waveshare con el ESP32 y los relés juntos (la recomendada, ESP32-S3-ETH-8DI-8RO, va
por WiFi o por cable de red; la ESP32-S3-Relay-6CH, sólo por WiFi) y su fuente de 12 o 24 V; o un devkit ESP32-WROOM-32 con un módulo
de 8 relés de disparo en bajo con jumper JD-VCC (y uno de 4, que lleva las lámparas) y un capacitor de 1000 µF. Con
cualquiera, una caja IP65 con prensacables. Lo de 220 V, si nunca lo
cableaste, lo hace un electricista matriculado ([Qué pedirle al electricista](https://canopilot.com/guias/que-pedirle-al-electricista.html)).
La lista completa, en [Armar el tablero › Lista de materiales](https://canopilot.com/guias/armar-el-tablero.html#1-lista-de-materiales);
qué buscar de cada pieza, en [Qué comprar y qué evitar](https://canopilot.com/guias/que-comprar.html).

ESP32-WROOM-32 (devkit de 38 o 30 pines, `esp32dev`) con un módulo de 8 relés y uno de 4 (12 salidas; el de 4 lleva las lámparas y el de 8, el resto). Maneja las cargas
de la sala: las lámparas (CH1-CH4), el dim de las luces y ocho salidas más, cada una con la Función que le elijas en el
master (extracción, deshumidificador, ventilación, la válvula de CO₂, calefacción, humidificación u «Otro»). Además lee una entrada: la puerta de la sala.

- **Web del nodo:** [web.html](web.html), pinout interactivo, cableado, grabado y banco. Se abre sola, sin internet.
- Receta: [`potencia.yaml`](potencia.yaml) (esta carpeta). Sus `!include` apuntan a `comun/packages/`.
- Compilar: las claves van en el `secrets.yaml` de esta carpeta (copiá `secrets.example.yaml` con ese nombre y completalo; en el repo completo ese archivo es un enlace a `recipes/secrets.yaml`, que genera `tools/sincronizar_nodos.py`) y se corre `esphome run potencia.yaml` (ESPHome 2026.11.3). Lo común que usa (componentes, paquetes y docs generales) viene en `comun/`.
- Cableado pin por pin: [PINOUT.md](PINOUT.md). Esquemas: [relés](diagramas/esquema-reles.png) y
  [dim y puerta](diagramas/esquema-dim-puerta.png).
- Banco y puesta en marcha paso a paso: [`comun/docs/PUESTA-EN-MARCHA.md`](comun/docs/PUESTA-EN-MARCHA.md) §1; con una placa Waveshare, el banco es el de [Armar el tablero §5](https://canopilot.com/guias/armar-el-tablero.html#5-con-una-placa-waveshare).
- Por qué está así cada canal: [`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.md) §2.1.
- Placas Waveshare con los relés incluidos, el mismo firmware: ESP32-S3-ETH-8DI-8RO o ESP32-S3-POE-ETH-8DI-8RO en `potencia-s3.yaml` (8 relés, por WiFi o cable de red) y ESP32-S3-Relay-6CH en `potencia-s3-6ch.yaml` (6 relés, WiFi). Cableado: [PINOUT.md](PINOUT.md#placas-waveshare).

## Salidas configurables

Todos los relés tienen «Salida N»: CH1-CH12 en WROOM, CH1-CH8 en la 8DI-8RO y CH1-CH6 en la Relay-6CH. El master asigna la Función y su perfil de protección. Se conserva «Lámparas» (`id: lamparas`, entidad `cp-potencia/lamparas`) como alimentación del master, con `lampara1..4`, «Escalonar lámparas» y «Espera entre lámparas». De fábrica son cuatro en WROOM (CH1-CH4) y dos en la 8DI-8RO y la Relay-6CH (CH1 y CH2); en esas dos se pueden sumar CH3 y CH4 (los otros se suman desde la web del nodo). La espera es 60 s de fábrica (0,5-120 s) en WROOM y Relay-6CH y 2 s (0,5-30 s) en la 8DI-8RO. Las tres placas tienen el PWM «Luces dim», brillo 10-100 % y rampa ajustable, y la puerta.

**Un solo mando por canal.** Los canales del grupo vienen reservados a «Lámparas»: su «Salida N» informa OFF y rechaza órdenes individuales y del respaldo. Para otra función, primero desmarcá «Salida N en Lámparas» en la web del nodo; fuerza OFF y guarda la cesión. El grupo deja de tocar ese canal tanto al prender como al apagar. Volver a marcarlo también fuerza OFF: prendé «Lámparas» para incorporarlo a la secuencia. CO₂ tiene prioridad: elegir un canal del grupo lo retira y guarda fuera de éste; mover luego CO₂ no lo reincorpora automáticamente.

«Lámparas» nunca restaura un ON: cada arranque (un reinicio o un OTA) las apaga a propósito (`lamparas.turn_off()`) y prenden, escalonadas, cuando se las pide: el master (PUESTA §3) o la web del nodo, con el nodo dado de alta. `lamparas_guardada` guarda la última intención, pero nunca habilita un ON tras reiniciar. OFF cancela la escalera y apaga todos sus canales; ON repetido no reinicia una secuencia en curso. En S3, una escritura I²C fallida se reintenta y frena la siguiente etapa hasta confirmar el encendido; OFF también se reintenta.

- «Salida N NC» es un switch de configuración persistente por canal. Debe coincidir con el borne COM–NC o COM–NA cableado. En el master se elige en Equipos › Configurar CHN › Contacto. No reemplaza `reles_invertidos`, que describe el disparo eléctrico del módulo.
- Al iniciar el firmware restaura el contacto y precarga OFF antes de habilitar el pin. No restaura pedidos individuales ON ni el de «Lámparas»: éstas arrancan apagadas y vuelven, escalonadas, cuando se las pide. Cambiar NC fuerza primero OFF, sin esperar el mínimo prendido; después cambia la polaridad y la guarda.
- La válvula de CO₂ va en NA: el nodo y el master rechazan poner su CH en NC y llevarla a un CH en NC. Si ya estaba guardada así, avisan y no le cambian el contacto: pasala a NA en «Configurar CHN» y cableala a COM–NA.
- En NC, OFF energiza la bobina; en NA, OFF la suelta. Sin alimentación del relé, una carga NC queda conectada. Durante el reset del ESP32 el firmware no controla el contacto: ese intervalo se mide en banco.
- En la 8DI-8RO los relés van por I²C: un apagado que el bus no confirma se reintenta y figura prendido hasta que sale.
- Los mínimos prendido/apagado, tope de marcha y descanso son ajustes persistentes del perfil, sin protección fija por canal. En el master están en Equipos › Configurar salidas › Configurar CHN con cualquier Función, también «Otro» y «Sólo manual y reglas»; no en «Nada conectado», Lámpara ni Válvula de CO₂, donde el nodo no los usa. «Salida N piso apagado» (0 o 180 s) es para un compresor: escribirlo reemplaza los cuatro tiempos (180 → 300, 300, 0 y 900 s; 0 → 0). Con la Función Deshumidificador o Aire lo pone la «Protección del compresor»; cambiar la Función lo reinicia. Los perfiles de fábrica son salidas libres; elegí la Función antes de usarlas.
- Un calefactor es carga continua y el relé está en una caja cerrada: se usa hasta el 80 %, con margen para cuando la red sube. En uno de 10 A, hasta ~1500 W; más, [contactor](https://canopilot.com/aprender/16-cargas-grandes-contactor.html).
- Las lámparas, mejor por un contactor o un SSR que prende el relé del canal; directo al relé, sólo si el pico de arranque (inrush) de sus drivers entra ([16 · Cargas grandes](https://canopilot.com/aprender/16-cargas-grandes-contactor.html)).

«Puerto de la válvula CO2» es un select persistente en la web del nodo. Admite cualquier canal. Primero cierra la válvula y luego fuerza OFF y reserva el nuevo canal. Si falla la escritura I²C, conserva el puerto anterior. La «Salida N» reservada sigue visible por compatibilidad, informa OFF y rechaza órdenes comunes y del respaldo: sólo «Valvula CO2» maneja ese relé. El cambio borra los pedidos comunes pendientes de ambos puertos.

**Las protecciones siguen a la Función.** En la web del master, con el sensor de CO₂ de la sala ya dado de alta (sin él, el master no la asigna), le ponés «Válvula de CO₂» a la «Salida N» donde está cableada la válvula; el master le pide al nodo el puerto CHN y, cuando el nodo lo confirma, manda y lee la válvula por «Valvula CO2». Hasta entonces no abre: el master rechaza cualquier ON, manual o del control, y cerrar sale por «Valvula CO2». Un «Valvula CO2» atado aparte sin rol es la misma válvula: no se guarda.

«Valvula CO2» conserva el pulso máximo («CO2 pulso máximo», 30 s de fábrica, ajustable 1-600 s), el tope por hora (120 s de fábrica, ajustable 1-3600 s), la reserva en flash antes de abrir y la espera de 15 min tras reiniciar con un pulso inconcluso. Cambiar de puerto no borra la dosis. Las tres placas tienen la puerta y «Puerta corta CO2»: en la 8DI-8RO la puerta va en DI1, y en la Relay-6CH, en GPIO4 del conector H1 ([PINOUT › Placas Waveshare](PINOUT.md#placas-waveshare)). Una escritura S3 fallida no confirma apertura/cierre; un cierre fallido se reintenta cada segundo y el OTA hace tres intentos inmediatos.

| Canal WROOM | GPIO | Módulo con 8 + 4 |
|---|---|---|
| CH1-CH4 | 16, 17, 18, 19 | el de 4, IN1-IN4 |
| CH5-CH7 | 21, 22, 23 | el de 8, IN1-IN3 |
| CH8 | 25 | el de 8, IN4 |
| CH9-CH12 | 13, 33, 4, 27 | el de 8, IN5-IN8 |
| PWM (Luces dim, no es relé) | 32 | — |

Con un solo módulo, el de 8 va en CH1-CH8 y el de 4, en CH1-CH4. Si empezás con uno de 8 y después sumás el de 4, los cables del de 8 se corren a CH5-CH12 ([PINOUT](PINOUT.md#módulo-de-8-relés-disparo-en-bajo)).

En S3, CH1-CH8 corresponden a los bits 0-7 del PCA9554. «Lámparas» son dos, CH1 y CH2. Si querés más, CH3 y CH4 se suman marcando «Salida N en Lámparas»; cada uno sale del grupo con el mismo ajuste. GPIO4 del WROOM sigue pendiente de medir durante el arranque.

## Entradas

| GPIO | Entrada | Lectura |
|---|---|---|
| 35 | puerta de la sala: switch de puerta de microondas (1 kΩ a 3,3 V obligatorio) | ver [La puerta](#la-puerta-switch-de-microondas) |

## La puerta: switch de microondas

El switch de microondas es el sensor de puerta: hace lo mismo que el reed NA (contacto
cerrado con la puerta cerrada).

![El switch de la puerta: qué patas usar, cómo se prueba con el tester y cómo lo lee el nodo](diagramas/switch-puerta.svg)

**Qué contacto usar.** Los switches de puerta de microondas son microswitches de 16 A / 250 V; algunos tienen COM, NO
y NC, otros sólo dos patas. Con el tester en continuidad:

- Émbolo **apretado** (como con la puerta cerrada): tiene que pitar entre las dos patas que uses.
- Émbolo **suelto**: no tiene que pitar.

Eso es COM–NO. Si tu switch sólo tiene dos patas y pita con el émbolo suelto, es NC (en el microondas lo usan como
«monitor»). Mejor uno NO: los microondas traen los dos tipos. Si te quedó uno NC, o un reed al revés, tildá
«Invertir puerta» (en la web del nodo o, en el master, Editar equipo › Señales › Puerta, «Invertir lectura»; sin recompilar). Invertida, un cable cortado o un faston suelto se lee
«cerrada»: la falla deja de verse.

**Cómo se lee.**

| Situación | Contacto | GPIO35 | «Puerta» |
|---|---|---|---|
| puerta cerrada, émbolo apretado | cerrado | bajo | cerrada |
| puerta abierta | abierto | alto (pull-up de 1 kΩ) | abierta |
| cable cortado, switch suelto o desenchufado | abierto | alto | abierta |

Una falla siempre se ve como puerta abierta, nunca como cerrada, siempre que esté el 1 kΩ de abajo y la puerta no
esté invertida.

**Pull-up externo de 1 kΩ, de GPIO35 a 3,3 V, en la caja del nodo: obligatorio.** GPIO35 es sólo entrada y no tiene
pull-up interno. Sin la resistencia, con la puerta abierta la entrada queda al aire y puede leer «cerrada»: una
regla, o el corte de CO₂ si lo tildaste, actuaría con la puerta mal leída. Además, estos switches suelen tener contactos de plata
pensados para amperes: con los ~70 µA de un pull-up interno, la plata puede formar una película que da lecturas
intermitentes. Con 1 kΩ pasan 3,3 mA (11 mW, sólo con la puerta
cerrada), que ayuda a mantener el contacto limpio y además hace el cable largo menos sensible a ruido.
*(Criterio general de contactos de plata; no hay hoja de datos de tu switch. Si tiene modelo impreso, se puede
buscar su carga mínima.)* Con reed y cable largo, la referencia es 4,7 kΩ.

**Opcional:** 100 nF de GPIO35 a GND, en la placa, si el cable corre al lado de los de 220 V. El filtro de 200 ms
de la receta ya se come los rebotes del contacto.

**Montaje.**

- Switch fijo en el marco; la hoja aprieta el émbolo al cerrar. Que la puerta cerrada lo hunda **antes** de su tope,
  no contra el tope: si lo aplasta, se rompe; si la puerta tiene juego, poné una leva o un taco en la hoja.
- Cable: uno de 2 hilos (sirve un par de un cable UTP), con faston hembra del ancho de las patas (medilas). Los dos
  hilos van a GPIO35 y GND del nodo. Solamente baja tensión: el switch no se cablea a nada de 220 V.
- Prueba (PUESTA-EN-MARCHA 1.3b): en la web del nodo, «Puerta» dice cerrada con la puerta cerrada, abierta al
  abrirla **1-2 cm**, y abierta si desenchufás un faston.

**La puerta sola no hace nada.** Lo que hace lo elegís vos, y todo viene apagado de fábrica:

- «Puerta corta CO2» (en la web del nodo o, en el master, Editar equipo › Señales › Puerta, «Cortar el CO₂ con la puerta abierta»): abrirla cierra la válvula de CO₂ y no la deja abrir hasta que se cierre.
  Lo hace el nodo, aunque el master esté caído. Sin la tilde, a quien entra lo cuida la alarma de CO₂ independiente, si la tenés.
- **Aviso de puerta abierta** (Ajustes → Avisos, en el master): avisa si queda abierta N minutos; en 0 no avisa.
- **Una regla** (Reglas, en la web del master): *«Cuando la puerta se abre → …»*. Por ejemplo, apagar el CO₂ por
  30 min, prender la extracción por 15 min o avisar por Telegram.

## Qué pasa ante fallas

- **Reinicio u OTA:** al iniciar precarga OFF según los contactos guardados y deja «Lámparas» apagada hasta que se la pide, y entonces vuelve escalonada; el OTA cierra primero la válvula. Sin alimentación del relé, las cargas NC quedan conectadas.
- **Master caído:** CO₂ cierra al vencer su pulso; el respaldo maneja las salidas comunes, nunca el puerto reservado a la válvula ni una salida con la Función Calefactor, que queda apagada ([SISTEMA §5.8](https://canopilot.com/docs/SISTEMA.html#58-cuando-falta-el-master)).
- **Transistor del dim o su cable abiertos de noche:** lámparas al 100 %. Lo corta la regla de fuga de luz del master
  (PUESTA-EN-MARCHA §3).

![Sin 5 V el relé suelta: en COM-NA la carga se apaga y en COM-NC sigue andando](diagramas/na-nc-sin-5v.svg)

## Grabar

**Desde el navegador, sin compilar:** en [canopilot.com](https://canopilot.com), tarjeta de la Potencia, **Grabar**,
con Chrome o Edge en una compu y la placa sola por USB; al final te pide la WiFi (la 8DI-8RO, con la antena enroscada y sin el cable de red: [Placas Waveshare](PINOUT.md#placas-waveshare)). En el devkit WROOM, ese binario espera un módulo de relés de disparo en bajo, el común: si el tuyo dispara en alto (PUESTA-EN-MARCHA 1.0b), grabalo con ESPHome y `reles_invertidos: "false"`. Lo que sigue es para
cambiar la receta o grabar sin navegador.

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools/flash.ps1 Nodos/Potencia/potencia.yaml COMn
```

Por USB, con la fuente de 5 V desconectada del nodo. Después, por OTA cambiando `COMn` por la IP. Antes del primer grabado,
la polaridad del módulo de relés (PUESTA-EN-MARCHA 1.0b).

Muchas placas devkit no entran solas en modo descarga: **mantener BOOT apretado** mientras esptool conecta
(ver [`comun/docs/HARDWARE.md`](comun/docs/HARDWARE.md) §1).

⚡ Los bornes de los relés llevan 220 V: todo cableado del lado de las cargas, con las térmicas bajas.

## Pendiente

- Lo que mide el autor, no el usuario: el nivel de los pines de relé antes del setup y el dim con un driver real
  ([DESARROLLO › Banco del autor](https://github.com/canopilot/canopilot/blob/main/docs/DESARROLLO.md#banco-del-autor)).
- Switch de puerta: confirmar que es NO y la lectura con 1 kΩ, en el banco.
