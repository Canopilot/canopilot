**Español** · [English](SECURITY.en.md)

# Seguridad

Canopilot maneja relés de 220 V y una válvula de CO₂. Hay dos tipos de problema que se reportan en privado:

- **Seguridad física:** una falla que puede abrir la válvula de CO₂, dejar prendida una carga cuando no debe o
  saltear un enclavamiento (riego, el guardián de la válvula de CO₂).
- **Seguridad informática:** acceso a la API o a la web del master sin la contraseña, ejecución de código en un nodo,
  fuga de claves (WiFi, Telegram, OTA).

## Cómo reportar

Usá **"Report a vulnerability"** en la pestaña *Security* del repositorio en GitHub o escribí a
**contacto@canopilot.com**. No abras un issue público.

Contá qué versión o commit usás, qué hardware, cómo se reproduce y qué puede pasar. Vas a tener respuesta en cuanto
sea posible, y el arreglo se publica junto con una nota que explica el riesgo.

## Antes de instalarlo

- Canopilot **no reemplaza** una alarma de CO₂ independiente ni una térmica: ver [Seguridad](README.md#seguridad) en
  el README.
- En una instalación nueva, el usuario es `admin` y la contraseña es `canopilot`, ya activa. Cambiala en
  Ajustes → Acceso antes de habilitar el acceso remoto. Las instalaciones existentes conservan su configuración
  de acceso, incluso si está apagada.
- La web del master va por HTTP. Para entrar de afuera, usá una VPN y mantené el master fuera de internet.
- La API del master rechaza los cambios que manda otra página: una web ajena abierta en el mismo navegador no puede
  manejar el master aunque el navegador tenga tu contraseña.
- El respaldo de configuración y la carpeta `estado\` del master de PC tienen el token de Telegram y la contraseña:
  guardalos en privado.

## La red de los nodos

Los nodos confían en la red WiFi donde están. Hasta que eso cambie, tratala como parte del equipo:

- **La web de cada nodo no pide clave.** Es la misma que usa el master para leer y mandar, así que cualquiera en
  esa red puede prender salidas, abrir la válvula de CO₂ y subir su «CO2 tope por hora» (hasta 3600 s). El pulso
  de 30 s como máximo y el tope que esté cargado siguen valiendo, pero cualquiera los puede cambiar desde esa web.
- **El firmware que se graba desde el sitio no tiene clave de actualización por red (OTA)**, porque una clave
  escrita en un binario público no protegería nada. Lo protege la firma: sólo acepta programas firmados por el
  proyecto, así que alguien en tu red puede, como mucho, grabarle otro programa publicado para el mismo chip: otra
  versión, también una vieja, o el de otro tipo de nodo, que maneja otros pines. Un firmware del sitio de
  antes del botón «Actualizar a» no verifica firmas: hasta que lo actualices, cualquiera en la red le puede grabar
  otro.
- **Si no conecta a tu WiFi, el nodo arma su propia red** para que le cargues otra. Con el firmware del sitio, la
  clave de esa red es `canopilot`, que está publicada: alguien cerca puede entrar a su web mientras dure.

Qué hacer: poné los nodos y el master en una WiFi sólo para el cultivo (la de invitados del router o una aparte),
con clave propia y sin puertos abiertos hacia internet. Y una alarma de CO₂ independiente, que no dependa de esta
red.
