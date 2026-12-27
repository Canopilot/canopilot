**Español** · [English](cortes-de-luz-y-wifi.en.md)

# ¿Qué pasa si se corta la luz o la WiFi?

Si el master deja de estar disponible, los nodos Canopilot con salidas repiten su actividad reciente como respaldo,
salvo las luces, el CO₂ y los calefactores. Los equipos ajenos quedan como estaban, salvo la bomba y la válvula de riego en un Shelly o
un Tasmota, que se apagan solas al vencer el tope que el master les mandó con el ON
([Enchufes WiFi](enchufes-wifi.md#3-qué-pasa-si-se-cae-el-master-o-la-wifi)). No hay nada para activar: viene así.

## 1. Qué hace cada cosa

![Sin master, Potencia y Riego repiten ayer y anteayer, las luces siguen su horario, la válvula de CO₂ cierra, el Clima mide sin entregar, la Cámara levanta su red de rescate y el enchufe WiFi queda como estaba](img/sin-master.svg)

- **Potencia y Riego:** con 3 minutos sin el master, repiten el prendido/apagado de cada salida en las últimas 48
  horas, por franjas de 15 minutos: en cada franja, lo que hizo ayer y anteayer a esa hora. Desde el tercer día sin
  master repiten el último día grabado, sin límite de días. Si el master vuelve unos minutos y se cae otra vez, esa
  franja a medias no borra lo grabado. Una franja sin nada grabado (un nodo recién grabado, o con menos de un día con el
  master) deja la salida apagada. Un toque manual en el nodo dura hasta la franja siguiente.
- **Luces:** la Potencia termina la franja de luz en curso y después sigue el horario sola, contando con su reloj
  interno, hasta que vuelva el master. Si la Potencia se reinicia sin el master, las luces quedan apagadas. Si apagás
  «Lámparas» desde la web del nodo en horario de luz, queda apagada hasta que vuelva el master o la prendas ahí. Cuando
  vuelva, fijate en Estado: si el corte fue todo de día, el master no la prende solo. Si te avisa que la luz quedó en
  mantenimiento, tocá «Reanudar alimentación»; si a los 10 min avisa que sigue sin prender, prendela desde la web del
  nodo.
- **Calefactor:** queda apagado. Sólo si en el master esa salida tiene la Función Calefactor, y desde el primer latido
  con el master y el nodo actualizados: hasta entonces, se repite como las demás.
- **CO₂:** la válvula queda cerrada en respaldo, porque el nodo no sabe si hay luces y extracción seguras. Si se corta
  el master con la válvula abierta, el nodo la cierra al vencer el pulso máximo configurado (30 s de fábrica).
- **Clima:** sigue midiendo, pero sin el master no puede entregarle las lecturas. La Cámara no toma fotos sin pedidos
  del master; si pierde WiFi, levanta su punto de acceso de rescate.
- **Si vuelve la tensión sin red:** el nodo sigue con la hora que estima (la última guardada más lo que lleva
  prendido), corrida en lo que duró el corte. Las luces quedan apagadas hasta que vuelva el master. El riego sigue su
  perfil; el CO₂ queda cerrado y las otras salidas repiten su duty promedio. Sin ninguna hora, el riego queda apagado.

Cuando el master vuelve, retoma el control y los nodos dejan de repetir.

## 2. Comprobar que anda

Con un Clima andando y el master prendido hace al menos 10 minutos:

1. Anotá la IP del Clima: **Más → Equipos**, en su tarjeta, **Conexión**.
2. Desenchufá la PC del master de la pared. En una notebook, que sigue con la batería: apagala con Inicio → Apagar y
   desenchufala.
3. Esperá 5 minutos. En el celular, conectado a la WiFi de casa, abrí `http://<ip-del-Clima>/`. **Bien si:** la web del
   Clima abre y sigue mostrando temperatura y humedad.
4. Enchufá la PC sin tocar nada más. **Bien si:** prende sola y, a los 2 minutos, la web del master abre en la misma
   dirección y Estado vuelve con lecturas.

## 3. Si no anda

- **La PC no prendió sola.** Entrá al BIOS: al prender, apretá varias veces F2, F10 o Supr (depende de la marca).
  Buscá la opción de encender cuando vuelve la corriente, «Restore on AC power loss» o parecida, y ponela en
  **Power On**. Si tu PC no la tiene (pasa en muchas notebooks), después de un corte que agote la batería el master no
  vuelve hasta que la prendas vos.
- **No vuelven las tareas con horario.** Mirá si la web del master dice «Sin hora»: si no tiene internet, toma la hora
  del celular cuando abrís la web. La hora estimada del nodo no reemplaza la del master. Sin hora, la luz encendida
  completa su franja según el tiempo transcurrido y queda apagada hasta recuperar la hora; las reglas por hora y los
  cambios de fase programados quedan en pausa.
- **La Cámara no aparece.** Revisá su WiFi. Su punto de acceso de rescate no tiene página para cargar otra red: si
  cambió la WiFi, regrabala por USB ([Cámara](../Nodos/Camara/README.md#qué-pasa-ante-fallas)).

## Seguí en

- [Armar el master](armar-el-master.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
