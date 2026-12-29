**Español** · [English](enchufes-wifi.en.md)

# Enchufes WiFi: Shelly y Tasmota

Un enchufe WiFi te deja sumar un humidificador, un ventilador o una luz chica sin abrir nada: él va en la pared, el equipo
va en el enchufe y el master lo prende y lo apaga. No hace falta electricista porque no hay nada que cablear.

Esta guía es sólo de enchufes. Un Shelly de riel o de caja se cablea adentro del tablero: eso lo hace un electricista
([Qué pedirle al electricista](que-pedirle-al-electricista.md)). Antes de enchufar cualquier carga grande:
[00 · Seguridad](../aprender/00-seguridad.md).

## 1. Qué enchufe sirve

- **Shelly de segunda generación o más nueva** (Gen2, Gen3). El master le habla por RPC, la API local que el Shelly
  sirve por HTTP en tu red. Un Shelly de primera generación (Gen1) no sirve.
- **Tasmota.** Con la versión 15.5 o más nueva hace falta además `SetOption128 1` (lo ves en «Ponelo en tu WiFi»).
- **Otra marca** no se agrega con esta guía.

El master los maneja directo por tu WiFi, sin pasar por la nube del fabricante.

## 2. Qué conectarle y qué no

Mirá los amperes o los watts impresos en el enchufe: lo que conectes no puede pasarlos.

| Equipo | ¿Va en un enchufe? | Por qué |
|---|---|---|
| Humidificador | Sí | Función **Humidificador**. Tiene que arrancar solo cuando le llega la tensión (uno con botón de encendido no prende) y cortarse solo sin agua. |
| Ventilador o extractor | Sí | Funciones **Ventilador** y **Extractor**. Que su corriente entre en lo que aguanta el enchufe. |
| Deshumidificador | Sí, si arranca solo al volver la tensión | Es un compresor: el master espera 3 min entre apagarlo y volver a prenderlo («Protección del compresor», tildada de fábrica). |
| Luz chica: un panel LED o una lámpara que entre en el enchufe | Sí | Función **Luz**. |
| Lámparas de cultivo que, sumadas, superan lo que aguanta el enchufe | No | Van en la Potencia, con contactor si hace falta ([Armar el tablero](armar-el-tablero.md)). |
| Calefactor sin su propio termostato ni corte térmico | No | Si el master se cae queda como estaba: si quedó prendido, nada lo corta. Con termostato y corte térmico propios, y dentro de lo que aguanta el enchufe, sí: el master te pide tildar «Confirmo que en … está conectado el calefactor». |
| Válvula de CO₂ | No | La función no se ofrece en un enchufe: la válvula necesita el tope de pulso y el tope por hora que lleva la Potencia ([¿Cómo sumo CO₂ a mi sala?](recorrido-co2.md)). |
| Aire acondicionado | No | La función «Aire» va sólo en un equipo que lo maneja por IR ([¿Cómo controlo el aire acondicionado de mi sala?](recorrido-aire.md)). |

## 3. Qué pasa si se cae el master o la WiFi

- **El enchufe queda como estaba:** si estaba prendido sigue prendido y si estaba apagado sigue apagado, hasta que el
  master vuelva. La web lo dice al revisar las salidas: «Si el master se apaga, la salida queda como está, sin tope de Canopilot.»
- **No tiene respaldo.** Un nodo Canopilot sigue solo con lo que hizo ayer y anteayer; un enchufe no repite nada
  ([¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md)).
- **Excepción: la bomba y la válvula de riego, con plazo.** En un Shelly se apagan solas al vencer el tope que el master
  les mandó con el ON. En un Tasmota el master deja ese tope en su `PulseTime` (según el código; sin probar con un equipo).
  Un riego a mano o una regla sin plazo no lleva tope.
- **No uses el `PulseTime` de un Tasmota para otra cosa:** el master lo pisa cada vez que lo prende y lo deja en 0 si la
  salida no es de riego.
- **Si el enchufe pierde la WiFi,** el master no puede mandarle órdenes y a los 5 min avisa, por ejemplo, «Enchufe 1 sin señal»
  ([Avisos](avisos.md)).
- **Cuando el master vuelve,** retoma el control. Si encuentra la salida prendida y nadie la pide (por ejemplo, después de
  un reinicio), la apaga.

Elegí para un enchufe sólo lo que no hace daño prendido ni apagado durante horas.

## 4. Ponelo en tu WiFi

1. **Enchufalo a la pared, sin nada conectado,** y dejalo en la misma WiFi que el master (no en la de invitados).
   - Un enchufe nuevo levanta su propia red WiFi. Conectate desde el celular y, en su página, cargá la WiFi de casa: el
     manual del enchufe dice el nombre de la red y la dirección de su página.
   - Mientras no tenga una WiFi cargada, un Shelly deja abierta esa red sólo 15 min después de prenderlo. Si se pasa,
     desenchufalo y enchufalo de nuevo.
   - Un Tasmota tiene que traer ese firmware: cargárselo a un enchufe que no lo trae es cosa de Tasmota, no de Canopilot.
2. **Anotá su IP:** está en la lista de equipos conectados del router. Pedile al router que se la dé siempre la misma
   (reserva de IP): si cambia, el master lo pierde.
3. **Sólo Tasmota 15.5 o más nuevo:** en la página del enchufe, en **Console**, escribí `SetOption128 1`. Sin eso no
   acepta órdenes.
4. **Comprobá que contesta.** En el navegador del celular, en la misma WiFi:
   - Shelly: abrí `http://<IP>/rpc/Shelly.GetStatus`.
   - Tasmota: abrí `http://<IP>/cm?cmnd=Status%2011`.
   - **Bien si:** muestra un texto con `"switch:0"` (Shelly) o con `"POWER"` (Tasmota).

## 5. Agregalo en el master

1. En **Más → Equipos**, un Shelly puede aparecer solo como **Nuevo** (el master los busca por mDNS): tocalo y seguí en
   «Asignale su función». Un Tasmota no se anuncia: se agrega por IP.
2. Si no aparece, abrí **Agregar equipo**:
   - **Tipo:** **Shelly** o **Tasmota**. Viene puesto ESPHome.
   - **IP:** la del enchufe. **Puerto:** 80, ya viene puesto.
   - **Nombre:** uno para reconocerlo, por ejemplo `humidificador1`. Si lo dejás vacío, el master le pone uno.
   - Tocá **Agregar**.
3. **Bien si:** dice «Conectado:» seguido de la IP y aparece la tarjeta con la etiqueta **Nuevo**.

## 6. Asignale su función

1. Abrí la tarjeta **Nuevo** y tocá **Configurar salidas**.
2. En «¿Para qué se usa este equipo?» tocá **Enchufe o relé: luz, extractor, deshumidificador…**
3. En la **Salida 1**, **Función**: elegí la del equipo. Un enchufe ofrece **Luz**, **Deshumidificador**,
   **Humidificador**, **Calefactor**, **Extractor**, **Ventilador** y **Otro**; también «Sólo manual y reglas» y «Nada
   conectado (queda apagada)». **Aire** y **Válvula de CO₂** no aparecen.
   - **Otro** pide además un nombre (obligatorio).
   - **Ventilador** habilita la ventilación automática al guardar.
4. Tocá **Revisar y guardar**. Mirá que cada salida diga lo que elegiste, y la línea sobre el master apagado.
   - En **Calefactor**, tildá «Confirmo que en … está conectado el calefactor».
5. Tocá **Guardar salidas**. Con eso el equipo queda dado de alta: no hace falta tocar **Dar de alta** antes. Si un ambiente
   ya pide esa función, el equipo puede prenderse enseguida.
6. **Para que se maneje solo,** armá su ambiente en Control con esa función
   ([¿Cómo controlo la humedad de mi sala?](recorrido-humedad.md), [¿Cómo controlo la temperatura?](recorrido-temperatura.md)).

## 7. Probalo

Con el equipo enchufado al enchufe:

1. En la tarjeta, tocá **Probar salida · Humidificador** (lleva el nombre de la función que elegiste): abre la salida. Tocá **ON**.
   **Bien si:** el equipo prende. Tocá **OFF**: **bien si** apaga. Tocá **AUTO** para que vuelva a mandar el ambiente.
2. Tocá **ON** otra vez, y cortá el master como en [Qué pasa si se corta la luz o la WiFi](cortes-de-luz-y-wifi.md#2-comprobar-que-anda):
   esperá 2 min. **Bien si:** el equipo sigue prendido.
3. Volvé a enchufar el master y, cuando abra su web, tocá **AUTO** en la salida.

## 8. Si no anda

- **«No responde en …»:** el enchufe tiene que estar prendido y en la misma WiFi que el master. Abrí en el celular la dirección de
  «Ponelo en tu WiFi»: si ahí tampoco abre, el problema es del enchufe.
- **«contesta algo que no es un Shelly» (o un Tasmota):** el **Tipo** está mal, o el Shelly es de primera generación.
- **Un Tasmota no responde:** revisá que ejecutaste `SetOption128 1` (en «Ponelo en tu WiFi»). La web del master también lo recuerda.
- **El enchufe tiene contraseña:** **Agregar equipo** no tiene dónde ponerla (sin probar con un enchufe con clave). Dalo
  de alta sin contraseña; si se la ponés después, cargala en su tarjeta, **Editar equipo → Conexión**: **Usuario**
  («admin») y **Contraseña**.
- **Le cambió la IP:** en su tarjeta, **Corregir dirección**. Conserva el nombre y las funciones.

## Seguí en

- [¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md).
- [Qué no hace Canopilot](que-no-hace.md#cuando-falta-el-master).
- [Qué comprar y qué evitar](que-comprar.md#equipos-de-clima).
- [Todos los recorridos](README.md#qué-querés-lograr).
