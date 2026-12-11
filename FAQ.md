**Español** · [English](FAQ.en.md)

# Preguntas frecuentes

**¿Hace falta saber programar?**
No. Los nodos se graban con un script que ya viene hecho, y todo lo demás se configura desde la web del master, sin
recompilar ([README](README.md), [10 · Grabar](aprender/10-grabar-y-logs.md)).

**¿Y saber electrónica?**
Tampoco de entrada. [Aprender](aprender/README.md) arranca de cero, en dieciséis lecciones cortas, y te dice cuáles necesitás
para cada nodo.

**¿Puedo probarlo sin comprar nada?**
Sí. La portada trae la web del master manejando una sala simulada, y el simulador también corre en tu PC
([README › Probalo sin hardware](README.md#probalo-sin-hardware)).

**¿Cuánto sale?**
Para empezar alcanza un Clima, con tu PC de master: desde unos US$ 15. Un nodo de cada uno, con fuente y master,
~US$ 105-255. Es sólo la electrónica: sin cargas, alarma, cajas ni herramientas ([portada › Cuánto sale](sitio/inicio.html#costo)).

**¿Anda sin internet?**
Sí: todo es local, sin nube. Internet se usa sólo para los avisos por Telegram
([SISTEMA §5.10](docs/SISTEMA.md#510-alertas)).

**¿Necesito una PC prendida todo el tiempo?**
El master, el que decide por la sala, es una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 (todavía sin probar en placa)
([README › Cómo está armado](README.md#cómo-está-armado)).

**¿Qué pasa si se cae el master?**
Cada nodo propio repite lo que venía haciendo en las últimas 48 horas, y la válvula de CO₂ queda cerrada. Los equipos de
otras marcas quedan como estaban ([SISTEMA §5.8](docs/SISTEMA.md#58-cuando-falta-el-master)).

**¿Y si se corta la luz?**
Si vuelve la luz pero no la red, el nodo sigue con la hora estimada, corrida en lo que duró el corte: el riego
sigue su perfil con esa hora, las luces quedan apagadas hasta que vuelva el master, el CO₂ queda cerrado y el resto
repite su ciclo promedio hasta sincronizar. Sin ninguna hora guardada, el riego queda apagado
([SISTEMA §5.8](docs/SISTEMA.md#58-cuando-falta-el-master)).

**¿Me avisa si algo falla?**
Sí, por Telegram: un equipo sin señal, un sensor sin lectura y lo que armes con reglas
([SISTEMA §5.10](docs/SISTEMA.md#510-alertas)). Si se cae el propio master, no puede avisarlo él; con
el master en una PC, te avisa un check de afuera, si lo configurás
([README del master](recipes/master/README.md#sin-esp32-el-master-en-una-pc-con-windows)).

**¿Puedo usar los sensores que ya tengo?**
Clima reconoce los sensores de su catálogo. Uno que no esté ahí requiere agregarlo una vez al firmware común; el nombre
comercial no prueba que un clon sea compatible ([Clima › Qué mide](Nodos/Clima/README.md#qué-mide)). Los equipos
ESPHome, Shelly o Tasmota que ya tengas en la red se suman como están ([README › Qué hace](README.md#qué-hace)).

**¿Hay que soldar?**
Casi todo lo que va en la caja de un nodo se suelda: resistencias, capacitores, puentes y transistores.
La lección de soldar arranca de cero ([05 · Soldar](aprender/05-soldar.md)).

**¿Hay que tocar 220 V?**
Sólo si armás la Potencia o el Riego con cargas de 220 V. Si nunca cableaste 220 V, esa parte la hace un electricista matriculado
([Armar el tablero](guias/armar-el-tablero.md), [00 · Seguridad](aprender/00-seguridad.md)).

**¿Es seguro con CO₂?**
Canopilot no es un dispositivo de seguridad. Con inyección de CO₂ y gente entrando a la sala se recomienda una alarma
de CO₂ independiente: es lo único que corta la válvula si falla el software o se pega el relé
([README › Seguridad](README.md#seguridad), [La alarma de CO₂](guias/alarma-co2.md)).

**¿Lo puedo ver desde afuera de casa?**
No directamente: la web del master es para tu red. Para entrar de afuera, usá una VPN: el paso a paso, con Tailscale,
está en [Entrar desde afuera de casa](guias/entrar-desde-afuera.md) ([README › Seguridad](README.md#seguridad)).

**¿Sirve para otros cultivos?**
Sí. Está pensado para cannabis primero, y sirve igual para otros cultivos, hongos y secado ([README](README.md)).
