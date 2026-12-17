**Español** · [English](glosario.en.md)

# Glosario

Las palabras técnicas de las lecciones y las guías, en una línea cada una. El link lleva a donde se explica bien.

- **1-Wire:** un solo cable de datos que va y viene, con un pull-up de 4,7 kΩ a 3,3 V. Lo usa el DS18B20. → [08](08-buses.md)
- **3V3:** 3,3 V. Es también el nombre del pin del devkit que entrega esos 3,3 V. → [03](03-5v-y-3v3.md)
- **ADC:** la parte del ESP32 que mide una tensión en un pin. Sirve para ver tendencias, no para medir fino. →
  [02](02-tension-corriente-gnd.md)
- **Alarma de CO₂ independiente:** un equipo aparte, con su propio sensor, que corta la válvula sin pasar por
  Canopilot. Con inyección de CO₂ y gente entrando a la sala, es recomendada. → [La alarma de CO₂ independiente](../guias/alarma-co2.md)
- **Autocalibración (ASC o ABC):** corrección automática de un sensor de CO₂ que supone que cada tanto ve aire de
  afuera. En una sala de cultivo lo corre, por eso el nodo la apaga. → [11](11-sensores.md)
- **Banco:** las pruebas en la mesa, antes de instalar. → [PUESTA §1](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas)
- **Bobina:** el electroimán que mueve el contacto de un relé. → [07](07-reles.md)
- **BOOT:** el botón del devkit que se aprieta para que arranque en modo descarga y se pueda grabar. →
  [10](10-grabar-y-logs.md)
- **BSS138:** módulo que pasa una señal de 5 V a 3,3 V y al revés. Lo usan los DHT. → [03](03-5v-y-3v3.md)
- **Buck:** regulador chico que, en cada nodo, baja los 12 V a 5 V. Es para tiradas de más de 10 m. →
  [02](02-tension-corriente-gnd.md)
- **Buscapolo:** destornillador con una lucecita que prende cuando tocás la fase. → [00](00-seguridad.md)
- **Capacitor:** guarda carga. El de 1000 µF cubre los picos de consumo. Si en el dibujo tiene un +, tiene polaridad:
  al revés, se calienta. → [01](01-leer-un-esquema.md)
- **COM, NA y NC:** los tres bornes del contacto de un relé: el común, el normal abierto y el normal cerrado. →
  [07](07-reles.md)
- **Contactor:** un relé grande, para cargas pesadas: el relé del módulo le prende la bobina y sus contactos pasan la
  corriente de la carga. → [16](16-cargas-grandes-contactor.md)
- **Continuidad:** el modo del multímetro que pita si dos puntos están unidos. → [04](04-multimetro.md)
- **Corriente (A, amperes):** lo que circula por un cable. La pide la carga. → [02](02-tension-corriente-gnd.md)
- **Dar de alta:** registrar un nodo en la web del master (Equipos), con su nombre y la Función de cada salida. →
  [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos)
- **Devkit:** la placa del ESP32 con USB, regulador y pines. → [01](01-leer-un-esquema.md)
- **DHCP:** lo que hace el router para darle una IP libre a cada equipo que se conecta. → [09](09-redes-en-casa.md)
- **DHT:** sensor de temperatura y humedad que va a 5 V, con un solo cable de datos. → [08](08-buses.md)
- **Diferencial:** la protección que corta cuando la corriente se va a tierra, por ejemplo por tu cuerpo. Protege a las
  personas. → [00](00-seguridad.md)
- **DIM:** el cable que les baja la intensidad a las lámparas. → [HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)
- **Diodo:** una pieza que deja pasar la corriente en un solo sentido. En una carga de continua va en paralelo, con la
  banda (el cátodo) del lado del +, y cuida el contacto del relé. → [07](07-reles.md)
- **Divisor de tensión:** dos resistencias en serie que dejan una parte de la tensión en el medio. →
  [02](02-tension-corriente-gnd.md)
- **DS18B20:** sensor de temperatura con un solo cable de datos. Es el sensor de salida del aire, opcional. →
  [Armar el aire](../guias/armar-el-aire.md#etapa-3--el-ds18b20-opcional)
- **Dupont:** cable con fichas en las puntas, para unir pines sin soldar. Se compran hechos. →
  [Herramientas mínimas](../guias/herramientas.md)
- **Electroválvula:** una válvula que una bobina abre o cierra. Las de Canopilot tienen que cerrar solas sin tensión.
  En el riego, una por zona. → [15](15-garrafa-regulador-caudal.md)
- **ESP32:** el chip con WiFi que es el cerebro de cada nodo. → [03](03-5v-y-3v3.md)
- **ESPHome:** el programa con el que se arma y se graba el firmware de los nodos. → [10](10-grabar-y-logs.md)
- **Falla segura:** que, si algo se corta o se apaga, todo quede del lado que no hace daño. →
  [06](06-gpio-pull-ups.md)
- **Fase (de cultivo):** cada período del cultivo, con su horario de luz y sus objetivos. Se cargan en Más → Cultivo →
  Fases. → [¿Cómo manejo las luces?](../guias/recorrido-luces.md)
- **Fase y neutro:** los dos cables de 220 V. La fase tiene tensión; el neutro es la vuelta. → [00](00-seguridad.md)
- **Faston:** terminal plano que se enchufa a presión en la pata de un switch, como el de la puerta. →
  [14](14-unir-cables.md)
- **Firmware:** el programa que corre adentro del ESP32. → [10](10-grabar-y-logs.md)
- **Flotante:** un interruptor que flota en un tanque y cierra o abre un contacto según el nivel del agua. El Riego lee dos:
  BAJO, que avisa, y CORTE, que traba la bomba. → [Riego › Flotantes](../Nodos/Riego/README.md#flotantes-del-tanque-de-solución)
- **Flux:** lo que trae adentro el estaño para que moje el metal. → [05](05-soldar.md)
- **Fusible:** una pieza que se funde y corta el circuito si pasa más corriente de la que aguanta el cable. Va antes de
  cada carga. → [Armar el tablero](../guias/armar-el-tablero.md)
- **GND (masa):** el negativo común. Las tensiones se miden contra GND. → [02](02-tension-corriente-gnd.md)
- **GPIO:** cada pin del ESP32 que el programa usa como entrada o como salida. → [06](06-gpio-pull-ups.md)
- **Grabar (flashear):** copiar el firmware al ESP32, por USB la primera vez y por WiFi después. →
  [10](10-grabar-y-logs.md)
- **HR (humedad relativa):** cuánta agua tiene el aire, comparada con lo máximo que admite a esa temperatura. →
  [11](11-sensores.md)
- **I²C:** bus de dos cables, SDA (datos) y SCL (reloj), con varios sensores colgados. Cada uno responde a su
  dirección, como `0x44`. → [08](08-buses.md)
- **IP:** la dirección de un equipo en la red: cuatro números del 0 al 255 separados por puntos. → [09](09-redes-en-casa.md)
- **IP65:** la protección de una caja: hermética al polvo y a prueba de chorros de agua a baja presión. No es para
  sumergir. → [Montaje en una sala húmeda](../guias/montaje-sala-humeda.md)
- **JD-VCC:** el pin del módulo de relés que alimenta las bobinas, separado de VCC. → [07](07-reles.md)
- **Log:** lo que el firmware va contando mientras anda. → [10](10-grabar-y-logs.md)
- **Lux:** cuánta luz ve el ojo humano. Lo mide el BH1750, y no es la luz que usa la planta. →
  [11](11-sensores.md)
- **MAC:** el número propio de la placa de red de cada equipo. Con ella se reserva una IP. → [09](09-redes-en-casa.md)
- **Master:** la PC, la Raspberry Pi o el ESP32-S3 que decide por la sala: junta los datos y les manda a los nodos. →
  [Portada](https://canopilot.com/#nodos)
- **Módulo de relés:** una placa con varios relés, cada uno con su entrada IN. → [07](07-reles.md)
- **Multímetro (tester):** el aparato que mide tensión, continuidad y resistencia. → [04](04-multimetro.md)
- **Nodo:** cada ESP32 con su trabajo: Clima, Potencia, Riego, Aire o Cámara. → [Portada](https://canopilot.com/#nodos)
- **Offset de hoja:** cuántos grados está la hoja respecto del aire (negativo = más fría). Viene en 0, que es el VPD del aire, y vale sólo con las luces prendidas. Se mide con un termómetro infrarrojo, que es opcional. → [11](11-sensores.md)
- **OTA:** grabar un nodo por WiFi, sin cable. → [10](10-grabar-y-logs.md)
- **PE (tierra de protección):** el cable de tierra: une las partes metálicas con la tierra de la casa y, ante una falla, hace que el diferencial corte. → [00](00-seguridad.md)
- **Placa perforada (perfboard):** placa con agujeros y un pad de cobre en cada uno, para soldar componentes. →
  [05](05-soldar.md)
- **PPFD:** la luz que usa la planta para crecer. El lux no la mide. → [11](11-sensores.md)
- **ppm:** partes por millón. Es cuánto CO₂ hay en el aire: afuera, unas 430 hoy; los sensores lo calibran como
  400. → [11](11-sensores.md)
- **Prensacables:** la pieza que sella el agujero por donde un cable entra a una caja. →
  [Montaje en una sala húmeda](../guias/montaje-sala-humeda.md)
- **Puerto serie (COM):** la conexión por USB entre la PC y la placa. → [10](10-grabar-y-logs.md)
- **Pull-up y pull-down:** una resistencia que deja una entrada en alto o en bajo cuando nadie la maneja. →
  [06](06-gpio-pull-ups.md)
- **PWM:** una señal que se prende y se apaga muy rápido: cuánto está prendida en cada ciclo fija la intensidad. El DIM de
  las lámparas la usa. → [HARDWARE §2.1](../docs/HARDWARE.md#21-potencia-mapa-de-canales)
- **Receta:** el archivo de configuración de cada nodo, listo para grabar. → [Portada](https://canopilot.com/#nodos)
- **Reed:** un interruptor que cierra con un imán. Los flotantes del Riego son de este tipo. → [06](06-gpio-pull-ups.md)
- **Regulador (de la garrafa):** baja la presión del gas de la garrafa a la de trabajo y trae el caudalímetro (L/min). →
  [15](15-garrafa-regulador-caudal.md)
- **Regulador (del devkit):** el componente del devkit que baja los 5 V a 3,3 V. Necesita ~4,3 V a la entrada. →
  [03](03-5v-y-3v3.md)
- **Relé:** un interruptor movido por un electroimán, la bobina. El ESP32 lo prende con muy poca corriente. →
  [07](07-reles.md)
- **Reserva de IP:** pedirle al router que le dé siempre la misma dirección a un equipo, para que la web del master no
  cambie de dirección. → [09](09-redes-en-casa.md)
- **Resistencia (Ω, ohmios):** cuánto se opone algo al paso de la corriente. Ley de Ohm: V = I × R. →
  [02](02-tension-corriente-gnd.md)
- **Serigrafía:** las letras impresas en la placa. Manda sobre cualquier dibujo. → [01](01-leer-un-esquema.md)
- **Shield de borneras:** una placa donde se enchufa el devkit, con una bornera de tornillo por pin: no se suelda. →
  [14](14-unir-cables.md)
- **Soldadura fría:** una soldadura que no mojó bien. Anda a veces sí y a veces no. → [05](05-soldar.md)
- **Tablero:** en las guías, la caja de la Potencia, con los relés y la fuente. El de la casa, con las térmicas y el
  diferencial, se nombra entero: tablero eléctrico de la casa. → [Armar el tablero](../guias/armar-el-tablero.md)
- **Tailscale:** una red privada entre tus equipos, para abrir la web del master desde afuera de casa sin abrir puertos
  en el router. → [Entrar desde afuera de casa](../guias/entrar-desde-afuera.md)
- **Tensión (V, voltios):** la diferencia entre dos puntos. «5 V» quiere decir 5 V contra GND. →
  [02](02-tension-corriente-gnd.md)
- **Térmica (termomagnética):** la llave del tablero eléctrico que corta si un cable se sobrecarga. Protege los cables,
  no a vos. → [00](00-seguridad.md)
- **Transistor:** un interruptor electrónico: una señal chica del ESP32 maneja una corriente más grande. Los módulos de
  relés y el del buzzer traen el suyo; el dim y el LED infrarrojo del Aire llevan un NPN, el 2N2222. → [07](07-reles.md)
- **UART:** dos cables cruzados, el TX de uno al RX del otro. Lo usa el MH-Z19. → [08](08-buses.md)
- **UTP (cable de red):** el cable de internet, de 4 pares trenzados.
- **VIN:** el pin por donde entran los 5 V al devkit. → [02](02-tension-corriente-gnd.md)
- **VPD:** cuánto «seca» el aire a la planta. El master lo calcula con la temperatura y la humedad del mismo punto. →
  [SISTEMA §5.4](../docs/SISTEMA.md)
- **Wago:** el conector de palanca para unir cables sin soldar: levantás la palanca, metés el cable pelado y la bajás.
  → [14](14-unir-cables.md)
- **Waveshare:** las placas ESP32-S3 con los relés incluidos (ESP32-S3-ETH-8DI-8RO y ESP32-S3-Relay-6CH), para la Potencia
  y el Riego. → [Qué comprar › Placas](../guias/que-comprar.md#placas)
