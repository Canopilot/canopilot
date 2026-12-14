**Español** · [English](README.en.md)

# Guías prácticas

Lo que hace falta para armar una instalación: herramientas, compras, el armado de cada caja, montaje y seguridad.
Cada guía linkea a las docs y a las [lecciones](../aprender/README.md) donde se explica el porqué. Las palabras técnicas, en el
[Glosario](../aprender/glosario.md).

**Primera vez:** [Instalar Canopilot](instalar.md); después, el recorrido de lo que querés lograr.
**Algo no anda:** [Avisos: qué significa cada uno y qué hacer](avisos.md) y [12 · Diagnosticar](../aprender/12-diagnosticar.md).

Antes de cablear cualquier cosa de 220 V o de conectar la garrafa: [00 · Seguridad](../aprender/00-seguridad.md).

## ¿Qué querés lograr?

Cada recorrido contesta una pregunta: qué necesitás, probarlo en el simulador antes de comprar, armarlo, configurarlo en
el master y comprobar que anda. El primero es el camino principal: el master, un Clima y sus lecturas en Estado.

| Recorrido | Qué vas a lograr |
|---|---|
| [¿Cómo veo la temperatura y la humedad, y recibo avisos?](recorrido-clima-y-avisos.md) | el master, un Clima y Telegram |
| [¿Cómo controlo la humedad de mi sala?](recorrido-humedad.md) | la primera salida y el primer objetivo: el deshumidificador |
| [¿Cómo armo el plan de cultivo por fases?](recorrido-fases.md) | el horario de luz y los objetivos de cada fase |
| [¿Cómo controlo la temperatura?](recorrido-temperatura.md) | calefactor y extractor, con la temperatura de la fase |
| [¿Cómo riego una zona?](recorrido-riego.md) | la bomba y una válvula por zona |
| [¿Cómo manejo las luces?](recorrido-luces.md) | el horario de la fase y el DIM |
| [¿Cómo sumo CO₂ a mi sala?](recorrido-co2.md) | el Clima, la electroválvula y la garrafa, y la alarma recomendada |
| [¿Cómo controlo el aire acondicionado de mi sala?](recorrido-aire.md) | el nodo Aire, que le manda la consigna por IR |
| [¿Cómo veo la sala con una cámara?](recorrido-camara.md) | fotos a pedido y programadas |
| [¿Cómo armo una regla?](usar-reglas.md) | Cuando, Si y Hacer, y cómo probarla en el master |
| [¿Cómo freno las salidas cuando entro a la sala?](usar-atajos.md) | los atajos Estoy en la sala y Fumigar |
| [Leer los gráficos y afinar el control](leer-graficos-y-afinar.md) | qué muestran las curvas y qué ajustar con eso |
| [¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md) | el respaldo de los nodos y la vuelta del master |

### Para la primera sala, en este orden

Cada recorrido usa lo que armaste en los anteriores.

1. [Temperatura, humedad y avisos](recorrido-clima-y-avisos.md): el master, el primer Clima y Telegram. Todo lo que
   sigue los usa.
2. [Humedad](recorrido-humedad.md): suma la Potencia y su primera salida, que regula con las lecturas del Clima.
3. [Plan por fases](recorrido-fases.md): el horario de luz y los objetivos que toman los recorridos siguientes.
4. [Temperatura](recorrido-temperatura.md): otras salidas en la misma Potencia, con el objetivo de la fase. Si la sala
   tiene aire acondicionado, [Aire](recorrido-aire.md): su nodo, con el mismo Clima.
5. [Luces](recorrido-luces.md): las lámparas en la Potencia, con el horario de la fase.
6. [Riego](recorrido-riego.md): un nodo aparte; de lo anterior sólo usa el master.
7. [CO₂](recorrido-co2.md): un sensor de CO₂ en el Clima y la válvula en la Potencia; inyecta con las luces prendidas.
   Antes de la garrafa: [15 · Garrafa, regulador y caudal](../aprender/15-garrafa-regulador-caudal.md) y
   [la alarma de CO₂ independiente](alarma-co2.md), que se recomienda armar primero: es lo único que corta la válvula si
   falla el software o se pega el relé.
8. [Reglas](usar-reglas.md) y [atajos](usar-atajos.md): sobre las salidas que ya tenés.
9. [Leer los gráficos y afinar el control](leer-graficos-y-afinar.md): con unos días de datos.

La [Cámara](recorrido-camara.md) va cuando quieras, con el master en una PC o una Raspberry Pi.

## Las guías por tema

### Antes de empezar

| Guía | Para qué |
|---|---|
| [Instalar Canopilot](instalar.md) | de la compra a la sala: los pasos grandes y su detalle |
| [Qué no hace Canopilot](que-no-hace.md) | los límites, antes de comprar |

### Comprar

| Guía | Para qué |
|---|---|
| [Qué comprar y qué evitar](que-comprar.md) | placas, sensores, relés, fuentes y lo que no conviene |
| [Herramientas mínimas](herramientas.md) | lo que necesitás en la mesa para armar y probar |
| [Qué pedirle al electricista](que-pedirle-al-electricista.md) | qué le pedís, qué le mostrás y qué tiene que medir en la Potencia y el Riego |
| [Enchufes WiFi: Shelly y Tasmota](enchufes-wifi.md) | sumar un humidificador o un ventilador sin electricista: qué conectar y qué pasa si se cae el master |

### Armar

| Guía | Para qué |
|---|---|
| [Armar el master](armar-el-master.md) | la PC, la Raspberry Pi o el ESP32-S3 que decide por la sala, por etapas con su prueba |
| [Armar el Clima](armar-el-clima.md) | el nodo de clima: materiales, el tubo, etapas con su prueba y fotos de control |
| [Armar el tablero](armar-el-tablero.md) | la caja de la Potencia: materiales, distribución, etapas con su prueba y fotos de control |
| [Armar el Riego](armar-el-riego.md) | relés, flotantes, cargas y la parte hidráulica, por etapas |
| [Armar el Aire](armar-el-aire.md) | el nodo que manda la consigna al aire acondicionado por IR, como un control remoto |
| [Armar la Cámara](armar-la-camara.md) | la placa, la fuente y la altura |
| [Dónde va cada sensor](donde-va-cada-sensor.md) | ubicación de Clima, CO₂, puerta, riego y cámara |
| [Montaje en una sala húmeda](montaje-sala-humeda.md) | cajas, prensacables, condensación y barniz |
| [La alarma de CO₂ independiente](alarma-co2.md) | por qué se recomienda, qué tiene que cumplir y cómo se cablea |

La entrada de puerta: dónde va, en [Dónde va cada sensor](donde-va-cada-sensor.md#puerta); cómo se cablea, en
[Potencia › La puerta](../Nodos/Potencia/README.md#la-puerta-switch-de-microondas). La señal sola no activa un atajo ni
corta CO₂: se configura aparte.

### Poner en marcha

| Guía | Para qué |
|---|---|
| [Checklist de puesta en marcha (para imprimir)](checklist-puesta-en-marcha.md) | para imprimir y tildar en el banco |

### Usar

| Guía | Para qué |
|---|---|
| [Usar el master, pantalla por pantalla](usar-el-master.md) | Estado, Fases, Gráficos, Tareas, Equipos y Ajustes: para qué sirve cada una y cómo usarla |
| [Avisos: qué significa cada uno y qué hacer](avisos.md) | cada aviso del master, su causa y qué revisar, por tema: [Clima](avisos.md#3-clima), [CO₂](avisos.md#4-co₂), [Luces](avisos.md#5-luces), [Riego](avisos.md#6-riego), [Equipos y red](avisos.md#7-equipos-y-red), [Aire](avisos.md#8-aire) |

### Mantener

| Guía | Para qué |
|---|---|
| [Mantener el master](mantener-el-master.md) | [clave olvidada](mantener-el-master.md#me-olvidé-la-contraseña), [actualizar](mantener-el-master.md#actualizar-el-master), [mover a otra PC](mantener-el-master.md#mover-el-master-a-otra-pc), [desinstalar](mantener-el-master.md#desinstalar-el-master), [restaurar un respaldo](mantener-el-master.md#restaurar-un-respaldo), [cambiar la WiFi](mantener-el-master.md#cambié-el-router-o-la-clave-de-la-wifi) y [reemplazar un nodo](mantener-el-master.md#reemplazar-un-nodo-que-se-rompió) |
| [Entrar desde afuera de casa](entrar-desde-afuera.md) | la web del master desde el celular, fuera de casa, con Tailscale |
| [¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md) | el respaldo de los nodos y la vuelta del master |
