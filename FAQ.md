**Español** · [English](FAQ.en.md)

# Preguntas frecuentes

**¿Hace falta saber programar?**
No. Los nodos se graban desde el navegador, con el firmware ya hecho, y todo lo demás se configura desde la web del master, sin
recompilar ([README](README.md), [10 · Grabar y leer logs](aprender/10-grabar-y-logs.md)).

**¿Y saber electrónica?**
Tampoco de entrada. [Aprender](aprender/README.md) arranca de cero, en lecciones cortas, y te dice cuáles necesitás
para cada nodo.

**¿Puedo probarlo sin comprar nada?**
Sí. [La portada](https://canopilot.com/#muestra) trae la web del master manejando una sala simulada, y el simulador
también [corre en tu PC](https://canopilot.com/#como).

**¿Cuánto sale?**
Para empezar alcanza un Clima, con tu PC de master: desde unos US$ 15. Un nodo de cada uno, con fuente y master,
~US$ 105-290. Es sólo la electrónica: sin cargas, alarma, cajas ni herramientas ([portada › Cuánto sale](sitio/inicio.html#costo)).

**¿Anda sin internet?**
Sí: todo es local, sin nube. Internet se usa sólo para los avisos por Telegram
([SISTEMA §5.10](docs/SISTEMA.md#510-alertas)) y para que un nodo grabado desde el sitio vea si hay otra versión: sin
internet no aparece **Actualizar a**.

**¿Necesito una PC prendida todo el tiempo?**
El master, el que decide por la sala, es una PC con Windows siempre prendida. También va en una Raspberry Pi o en un ESP32-S3, todavía sin probar en la placa
([Portada › Un nodo para cada cosa](https://canopilot.com/#nodos)).

**¿Qué pasa si se cae el master o se corta la luz?**
Potencia y Riego repiten lo que hicieron en las últimas 48 horas. Las luces siguen su horario, el CO₂ se corta y el calefactor
queda apagado; los equipos de otras marcas, en general, quedan como estaban. Qué hace cada nodo, también si vuelve la luz sin red, en
[¿Qué pasa si se corta la luz o la WiFi?](guias/cortes-de-luz-y-wifi.md#1-qué-hace-cada-cosa).

**¿Me avisa si algo falla?**
Sí, por Telegram: un equipo sin señal, un sensor sin lectura y lo que armes con reglas
([SISTEMA §5.10](docs/SISTEMA.md#510-alertas)). Si se cae el propio master, no puede avisarlo él; con
el master en una PC, te avisa un check de afuera, si lo configurás
([README del master](recipes/master/README.md#sin-esp32-el-master-en-una-pc-con-windows)).

**¿Y si algo no anda?**
Cada aviso del master dice qué significa y qué revisar en [Avisos](guias/avisos.md). Si no hay aviso, [12 · Diagnosticar](aprender/12-diagnosticar.md) separa la falla con un tester y un log.

**¿Puedo usar los sensores que ya tengo?**
Clima reconoce los sensores de su catálogo. Uno que no esté ahí requiere agregarlo una vez al firmware común; el nombre
comercial no prueba que un clon sea compatible ([Clima › Qué mide](Nodos/Clima/README.md#qué-mide)). Los equipos
ESPHome, Shelly o Tasmota que ya tengas en la red se suman como están ([Portada › Todo queda en tu casa](https://canopilot.com/#como)).

**¿Hay que soldar?**
Casi todo lo que va en la caja de un nodo se suelda: resistencias, capacitores, puentes y transistores.
La lección de soldar arranca de cero ([05 · Soldar](aprender/05-soldar.md)).

**¿Hay que tocar 220 V?**
Sólo si armás la Potencia o el Riego con cargas de 220 V. Si nunca cableaste 220 V, esa parte la hace un electricista matriculado
([Armar el tablero](guias/armar-el-tablero.md), [00 · Seguridad](aprender/00-seguridad.md)).

**¿Es seguro con CO₂?**
Canopilot no es un dispositivo de seguridad. Con inyección de CO₂ y gente entrando a la sala se recomienda una alarma
de CO₂ independiente: es lo único que corta la válvula si falla el software o se pega el relé
([Portada › No es un dispositivo de seguridad](https://canopilot.com/#seguridad), [La alarma de CO₂ independiente](guias/alarma-co2.md)).

**¿Se corta el CO₂ si abro la puerta?**
Sí, si la Potencia tiene un sensor de puerta y tildás «Cortar el CO₂ con la puerta abierta»: viene apagado. También podés
saber cuánto gas queda en el tubo ([Recorrido del CO₂ › Configurarlo](guias/recorrido-co2.md#5-configurarlo-en-el-master)).

**¿Lo puedo ver desde afuera de casa?**
No directamente: la web del master es para tu red. Para entrar de afuera, usá una VPN: el paso a paso, con Tailscale,
está en [Entrar desde afuera de casa](guias/entrar-desde-afuera.md) ([README › Seguridad](README.md#seguridad)).

**¿Sirve para otros cultivos?**
Sí. Está pensado para cannabis primero, y sirve igual para otros cultivos, hongos y secado ([README](README.md)).

## ¿Dónde pido ayuda?

En los [Issues del repo en GitHub](https://github.com/canopilot/canopilot/issues): abrí uno con la plantilla
**Falla · Bug**. Una duda que no es una falla también va como issue: no hay foro. Pegá:

- lo de **Copiar diagnóstico**, en **Más → Ajustes** ([Diagnóstico](guias/usar-el-master.md#diagnóstico)):
  la versión, los equipos, los sensores y los avisos, sin claves;
- el log del nodo (`esphome logs`, [10 · Grabar y leer logs](aprender/10-grabar-y-logs.md)) o el `master.log` del
  master (en `%USERPROFILE%\canopilot-master\` en la PC, en `/var/lib/canopilot/` en la Pi), si los tenés;
- la versión, si no pudiste copiar el diagnóstico: abajo de todo en **Más → Ajustes**;
- qué esperabas ver y qué pasó.

Si la falla puede abrir la válvula de CO₂ o dejar prendida una carga, no abras un issue público: seguí
[SECURITY.md](SECURITY.md).
