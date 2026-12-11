**Español** · [English](README.en.md)

# Guías prácticas

Lo que hace falta para armar una instalación: herramientas, compras, el armado de cada caja, montaje y seguridad.
Cada guía linkea a las docs y a las [lecciones](../aprender/README.md) donde se explica el porqué.

## ¿Qué querés lograr?

Cada recorrido contesta una pregunta: qué necesitás, probarlo en el simulador antes de comprar, armarlo, configurarlo en
el master y comprobar que anda. El primero es el camino principal: el master, un Clima y sus lecturas en Estado.

| Recorrido | Qué vas a lograr |
|---|---|
| [¿Cómo veo la temperatura y la humedad, y recibo avisos?](recorrido-clima-y-avisos.md) | el master, un Clima y Telegram |
| [¿Cómo controlo la humedad de mi sala?](recorrido-humedad.md) | la primera salida y el primer objetivo: el deshumidificador |
| [¿Cómo controlo la temperatura?](recorrido-temperatura.md) | calefactor y extractor, con la temperatura de la fase |
| [¿Cómo controlo el aire acondicionado de mi sala?](recorrido-aire.md) | el nodo Aire, que le manda la consigna por IR |
| [¿Cómo riego una zona?](recorrido-riego.md) | la bomba y una válvula por zona |
| [¿Cómo sumo CO₂ a mi sala?](recorrido-co2.md) | el Clima, su alarma, la electroválvula y la garrafa |
| [¿Cómo manejo las luces?](recorrido-luces.md) | el horario de la fase y el DIM |
| [¿Cómo veo la sala con una cámara?](recorrido-camara.md) | fotos a pedido y programadas |
| [¿Cómo armo una regla?](usar-reglas.md) | Cuando, Si y Hacer, y cómo probarla en el master |
| [¿Cómo freno todo cuando entro a la sala?](usar-atajos.md) | los atajos Estoy en la sala y Fumigar |
| [Usar el master, pantalla por pantalla](usar-el-master.md) | Estado, Fases, Gráficos, Tareas, Equipos y Ajustes: para qué sirve cada una y cómo usarla |
| [Avisos: qué significa cada uno y qué hacer](avisos.md) | cada aviso del master, su causa y qué revisar |
| [¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md) | el respaldo de los nodos y la vuelta del master |

## Tres recorridos cortos

- **Medir:** conectá un Clima, dalo de alta en Equipos y comprobá temperatura/humedad con fuente y antigüedad en Estado. Con eso ya podés usar Gráficos y Avisos; no hace falta crear un ambiente. [Paso a paso](recorrido-clima-y-avisos.md).
- **Controlar:** después de medir, registrá una salida con su rol y creá un ambiente en Control con fuente, objetivo y salida. Comprobá el pedido y lo informado por el nodo; revisá el efecto en la sala. Estar cerca del objetivo por sí solo no demuestra que el control actúe. [Ejemplo con humedad](recorrido-humedad.md).
- **Regar:** en Riego → Instalación, enlazá la válvula de la zona y la bomba si la usás; revisá el máximo del nodo. Probá una dosis manual y medí caudal antes de programar mililitros. En Hoy, revisá la corrida y su resultado. [Paso a paso](recorrido-riego.md).

**Entrada de puerta:** dónde va, en [Dónde va cada sensor](donde-va-cada-sensor.md#puerta); cómo se cablea, en [Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas). La señal sola no activa un atajo ni corta CO₂: se configura aparte.

## Las guías por tema

| Guía | Para qué |
|---|---|
| [Instalar Canopilot](instalar.md) | de la compra a la sala: los pasos grandes y su detalle |
| [Herramientas mínimas](herramientas.md) | lo que necesitás en la mesa para armar y probar |
| [Qué comprar y qué evitar](que-comprar.md) | placas, sensores, relés, fuentes y lo que no conviene |
| [Dónde va cada sensor](donde-va-cada-sensor.md) | ubicación de Clima, CO₂, puerta, riego y cámara |
| [Armar el master](armar-el-master.md) | la PC, la Raspberry Pi o el ESP32-S3 que decide por la sala, por etapas con su prueba |
| [Mantener el master](mantener-el-master.md) | clave olvidada, actualizar, mover a otra PC, desinstalar y restaurar un respaldo |
| [Entrar desde afuera](entrar-desde-afuera.md) | la web del master desde el celu, fuera de casa, con Tailscale |
| [Armar el tablero](armar-el-tablero.md) | la caja de la Potencia: materiales, distribución, etapas con su prueba y fotos de control |
| [Armar el Clima](armar-el-clima.md) | el nodo de clima: materiales, el tubo, etapas con su prueba y fotos de control |
| [Armar el nodo de riego](armar-el-riego.md) | relés, flotantes y cargas, por etapas |
| [Armar la Cámara](armar-la-camara.md) | la placa, la fuente, la altura y el alta en el master |
| [Armar el Aire](armar-el-aire.md) | el nodo que manda la consigna al aire acondicionado por IR, como un control remoto |
| [Enchufes WiFi: Shelly y Tasmota](enchufes-wifi.md) | sumar un humidificador o un ventilador sin electricista: qué conectar y qué pasa si se cae el master |
| [Qué pedirle al electricista](que-pedirle-al-electricista.md) | qué le pedís, qué le mostrás y qué tiene que medir en la Potencia y el Riego |
| [Montaje en una sala húmeda](montaje-sala-humeda.md) | cajas, prensacables, condensación y barniz |
| [La alarma de CO₂ independiente](alarma-co2.md) | por qué se recomienda, qué tiene que cumplir y cómo se cablea |
| [Checklist de puesta en marcha](checklist-puesta-en-marcha.md) | dos hojas A4 para imprimir y tildar en el banco |
| [Qué no hace Canopilot](que-no-hace.md) | los límites, antes de comprar |

Antes de cablear cualquier cosa de 220 V o de conectar la garrafa: [00 · Seguridad](../aprender/00-seguridad.md).
