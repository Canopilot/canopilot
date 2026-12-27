**Español** · [English](PRUEBA-LARGA.en.md)

# Prueba larga: 15 días

Antes de publicar, el sistema armado corre 15 días seguidos en una instalación real. La pregunta no es sólo «¿se
cayó?», sino «¿funciona?»:

- ¿mantiene la sala donde tiene que estar?
- ¿se da cuenta cuando algo falla, y avisa?
- ¿vuelve solo?

Esta prueba usa el master de PC con Windows. En el producto, el master también puede ser un ESP32-S3: lo que acá se
mide del master vale para el de PC.

Lo marcado **[decisión]** lo define el dueño antes del día 1. Lo marcado **[verificar]** hay que confirmarlo en el
software o en la instalación.

## 0. Antes del día 1

Sin esto la prueba no arranca.

- [ ] **La puesta en marcha completa:** [PUESTA-EN-MARCHA](PUESTA-EN-MARCHA.md), con todos los equipos dados de alta y
  ninguno en **Nuevo**.
- [ ] **Con CO₂:** §1.8 cumplido (llave manual y tope por hora) y, si tenés alarma independiente, sus tres pruebas
  aprobadas. Si no, la garrafa queda desconectada y el CO₂ queda fuera de la prueba ([La alarma de CO₂ independiente](../guias/alarma-co2.md)).
- [ ] **Una sola versión:** la que deja `master,arranque` el día 1. Los nodos y el master no se actualizan durante la
  prueba (ver §5).
- [ ] **La PC no se reinicia ni se suspende sola:** actualizaciones de Windows en pausa o fuera de horario, y sin
  suspensión. En Windows Update, la pausa tiene que cubrir los 15 días; en las opciones de energía, suspender
  «Nunca» con la PC enchufada.
- [ ] **La PC se prende sola al volver la luz:** opción de la BIOS para encender al volver la alimentación.
  Suele llamarse «Restore on AC power loss», en *Power On*. [verificar en la placa madre] Sin esto, la falla F8 deja
  el master apagado.
- [ ] **Windows no se queda en «Reparación automática»:** si la luz se corta dos veces seguidas mientras Windows
  arranca, abre esa pantalla y espera que alguien apriete Enter: el master no vuelve. En PowerShell como
  administrador, `bcdedit /set "{current}" recoveryenabled No` y `bcdedit /set "{current}" bootstatuspolicy
  IgnoreAllFailures`, y reiniciar una vez para que quede guardado. Para deshacerlo: `recoveryenabled Yes`.
- [ ] **El master se relanza solo:** la tarea `Canopilot master` del Programador de tareas está habilitada
  ([master en PC](../recipes/master/README.md#sin-esp32-el-master-en-una-pc-con-windows)). Lanza el supervisor (`correr.ps1`) al prender la PC, sin esperar
  sesión, y lo relanza cada 1 min si murió. El supervisor relanza el master a los ~6 s si se cae, y si deja de
  contestar 1 min lo mata y lo relanza.
- [ ] **El aviso de afuera:** `latido.txt` en `%USERPROFILE%\canopilot-master\`, con la URL de un check de
  healthchecks.io que avise por Telegram ([master en PC](../recipes/master/README.md#sin-esp32-el-master-en-una-pc-con-windows)). El supervisor lo llama una vez
  por minuto mientras el master contesta. Sin eso, nadie avisa que se cayó el master, la PC, la luz o la red
  (F7, F8): al volver, el master no manda nada.
- [ ] **Telegram anda:** el aviso de prueba o el del Clima desenchufado ([Comprobar que anda](../guias/recorrido-clima-y-avisos.md#6-comprobar-que-anda))
  llegó.
- [ ] **Los avisos, de fábrica,** anotados en la bitácora: sin señal a los 5 min ([ARQUITECTURA](ARQUITECTURA.md)),
  sin lectura a los 10 min ([SISTEMA §5.10](SISTEMA.md)), y los límites de temperatura que hayas puesto.
- [ ] **El respaldo de configuración descargado** y guardado en privado ([PUESTA-EN-MARCHA §4](PUESTA-EN-MARCHA.md#4-primeras-comprobaciones)).
- [ ] **La carpeta de la prueba armada** (§4), y `tools/informe_prueba.py` corrido una vez sobre los CSV que haya, sin
  errores.
- [ ] **En la bitácora, la instalación:**
  - los equipos y las claves de sus sensores;
  - cada controlador, con su fuente y sus objetivos por fase;
  - el horario de luces y el programa de riego.

  Con eso se eligen las horas de las fallas.

## 1. Qué se mira

**El informe.** `python tools/informe_prueba.py <carpeta>` lee los CSV del master y resume:

- los **arranques** del master, y cuánto estuvo caído antes de cada uno;
- los **silencios** de más de 5 min con sensores llegando;
- la **cobertura** por minuto y los **huecos** de cada sensor;
- las **órdenes on/off** que a los 60 s no tenían el estado pedido;
- las **intervenciones:** órdenes manuales y cambios de configuración desde la web;
- los **avisos**.

**El CSV.** El master escribe uno por día: `ts,room,kind,id,value,cause,min,max,n`.

- Los sensores dejan una fila por minuto.
- Si un sensor deja de llegar o manda NaN, queda el evento `sensor:<clave>,gap`, con causa `expired`, `nan` o
  `unavailable`.
- Los binarios, como la puerta, publican sólo al cambiar: dejan fila en los minutos con cambios, con causa `binary`,
  y no vencen. El informe da sus cambios en vez de la cobertura.
- Cuando el sensor vuelve, queda `recovered`.
- Cada arranque del master deja `master,arranque` con la versión.

**Lo que el informe no mide:**

- **El % en banda del día de cada controlador.** Lo muestra la web del master ([SISTEMA §5.4](SISTEMA.md)). El master
  lo cuenta en memoria y no va al CSV: se anota a mano.
- **Que las luces prendan y apaguen en horario, y que los riegos programados se hagan.** El CSV tiene cada orden
  (`action`) y cada estado visto de las salidas (`state`), pero el informe no los compara con el horario: se mira
  en el historial de la web.
- **Lo físico:** plantas, cargas, garrafa, tanques (ver §2.2).

**El historial de avisos de la web vive en RAM:** se pierde al reiniciar el master ([API › Alertas](API.md#alertas)).
Lo que vale es el CSV.

## 2. Fallas a provocar

**Reglas para todas:**

- **Una falla por vez.** La siguiente, recién cuando el informe muestre todo recuperado.
- **Fuera de horarios delicados:** nunca a menos de 1 h de que prendan o apaguen las luces, ni durante un riego
  programado.
- **Antes de provocarla,** anotá en la bitácora la predicción: qué tiene que pasar y en cuánto tiempo, con las columnas
  de la tabla.
- **Anotá la hora exacta** de inicio y de fin, con el reloj de la PC del master.
- **Si algo sale distinto, no lo arregles en el momento:** anotalo. La excepción es la seguridad: si hace falta, cerrá
  la garrafa o bajá la térmica, y anotalo.
- **Nada de 220 V.** Las fallas se provocan en el lado de 5 V, en la red o en la PC. Ninguna pide abrir la caja de la
  Potencia.

### 2.1 La lista

| # | Falla | Cómo, sin riesgo | Duración |
|---|---|---|---|
| F1 | Un Clima sin luz | desenchufar sus 5 V | 15 min |
| F2 | La Potencia sin luz | desenchufar sus 5 V, **de noche** | 10 min |
| F3 | Un sensor I²C desenchufado | sacar la ficha I²C de un sensor que no sea la única fuente de un controlador | 15 min |
| F4 | El sensor de CO₂ del Clima apagado | desenchufar su alimentación, con luces prendidas | 10 min |
| F5a | Router apagado, corto | apagar el router | 2 min |
| F5b | Router apagado, largo | apagar el router | 15 min |
| F6 | El proceso del master muerto | Administrador de tareas → Finalizar tarea (o `Stop-Process`) | lo que tarde en volver |
| F7 | La PC del master reiniciada | Inicio → Reiniciar | lo que tarde en volver |
| F8 | La PC del master sin luz | desenchufarla. Con UPS: desenchufarla de la UPS | 2 min |
| F9 | Sin internet, con la red andando (opcional) | desconectar del router el cable que va a internet | 30 min |
| F10 | Tanque de solución vacío (opcional, con flotantes) | sacar el flotante CORTE del agua | 5 min |
| F11 | Garrafa cerrada (opcional, con CO₂) | cerrar la llave de la garrafa con las luces prendidas | 90 min |

#### F1 · Un Clima sin luz

- **Qué tiene que hacer:**
  - Las lecturas de ese nodo vencen en el master a los 180 s ([Clima › Qué pasa ante fallas](../Nodos/Clima/README.md#qué-pasa-ante-fallas)).
  - A los 5 min, el aviso «⚠️ … sin señal» ([API › Alertas](API.md#alertas), [ARQUITECTURA](ARQUITECTURA.md)).
  - El aviso de sin lectura de sus sensores no sale: lo tapa el de sin señal ([SISTEMA §5.10](SISTEMA.md)).
  - Los controladores siguen con los otros sensores, si la fuente es un promedio, que es lo de fábrica
    ([SISTEMA §5.4](SISTEMA.md)).
- **En el informe:** un `gap` por cada sensor del nodo, con causa `expired`; el aviso de sin señal; los `recovered`
  al volver; huecos de cobertura del largo del corte más el arranque. Ni arranques ni órdenes fallidas.
- **Recuperación:** desde que vuelve la luz hasta el primer `recovered`. [anotar el tiempo medido]

#### F2 · La Potencia sin luz (de noche)

- **Qué tiene que hacer** ([Potencia › Qué pasa ante fallas](../Nodos/Potencia/README.md#qué-pasa-ante-fallas)):
  - **Mientras dura:**
    - los relés se sueltan: lámparas, extracción, deshumidificador, calefacción y humidificación, apagados;
    - la válvula de CO₂, cerrada;
    - la ventilación (si va en NC), andando;
    - a los 5 min, el aviso de sin señal.
  - **Al volver:**
    - el nodo arranca;
    - las lámparas que estaban prendidas vuelven de a una, 60 s entre cada una (~3 min), y en oscuro hasta la orden de
      día ([PUESTA-EN-MARCHA §1.2](PUESTA-EN-MARCHA.md#paso-1-2) y [§1.5](PUESTA-EN-MARCHA.md#paso-1-5));
    - el master reafirma lo suyo.
- **Por qué de noche:** a oscuras, el dim ya está en 0 y la falla no corta luz a las plantas.
- **En el informe:** el aviso de sin señal. Si en ese rato el master mandó una orden a alguna salida, aparece como
  orden sin el estado pedido, y está bien que aparezca. Los sensores numéricos del nodo dejan un `gap` `expired`; la
  puerta no: es binaria, publica sólo al cambiar y no vence.
- **Recuperación:** que todas las salidas vuelvan al estado que pide el master. [anotar el tiempo medido]

#### F3 · Un sensor I²C desenchufado

- **Qué tiene que hacer:**
  - A los 15 s, el nodo publica `NA` en ese sensor y el resto sigue ([Clima › Qué pasa ante fallas](../Nodos/Clima/README.md#qué-pasa-ante-fallas)).
  - En el master, la lectura vence: «—» y «Sin lectura».
  - A los 10 min, el aviso «⚠️ … sin lectura hace 10 min» ([SISTEMA §5.10](SISTEMA.md)).
  - Al reconectar, vuelve en la misma entidad y el aviso se cierra solo.
- **Ojo con la fuente:** si es la única de un controlador, ese controlador queda sin dato y salta
  `sin-dato:<controlador>` ([API › Alertas](API.md#alertas)). Para esta prueba, elegí uno que esté en un promedio.
- **En el informe:** un `gap` de esa clave con causa `nan` (es el `NA` que publica el nodo), el aviso de sin lectura
  y el `recovered`. Nada más.
- **Recuperación:** desde que se reconecta hasta el `recovered`. [anotar el tiempo medido]

#### F4 · El sensor de CO₂ del Clima apagado (con luces prendidas)

- **Qué tiene que hacer** ([SISTEMA §5.4](SISTEMA.md) · [Nodo Clima](../Nodos/Clima/README.md)):
  - **Mientras dura:**
    - sin lectura de CO₂ no hay gas: la válvula no abre, ni en automático ni en manual;
    - a los 5 min, el aviso de sin señal; si el CO₂ no tiene otra fuente, también el `sin-dato` de su controlador;
    - el resto de los sensores del Clima sigue publicando;
    - el CO₂ de la sala baja, sin inyección.
  - **Al volver:** el CO₂ queda sin lectura hasta la primera lectura válida, y la válvula sólo vuelve a abrir con lectura vigente.
- **En el informe:**
  - el `gap` de CO₂ y el aviso de sin señal;
  - ninguna orden de gas pasa sin lectura vigente (la corta el master, [ARQUITECTURA](ARQUITECTURA.md));
  - el `recovered`.
- **Recuperación:** dos tiempos.
  1. Hasta la primera lectura válida de CO₂ después de volver. [anotar el tiempo medido]
  2. Hasta que el CO₂ vuelve a su banda. [anotar el tiempo medido]

#### F5 · Router apagado

- **Qué tiene que hacer:**
  - Ningún nodo llega al master.
  - Con 180 s sin latido y con hora válida, cada nodo entra en **respaldo**: repite lo que hizo cada salida en los
    últimos 2 días o, desde el tercero, en el último grabado, franja por franja ([ARQUITECTURA §5.2](ARQUITECTURA.md), [SISTEMA §5.8](SISTEMA.md)).
  - El dim, el IR y los números no se repiten.
  - La válvula de CO₂ no se repite: queda cerrada.
  - A los 5 min, los avisos de sin señal. Telegram no sale: el master reintenta a los 30, 60, 120 y 300 s (unos 8 min
    y medio) y después lo descarta. En F5b los avisos se pierden antes de que vuelva el router: quedan en la web.
- **F5a, 2 min:** queda por debajo de los 180 s. No debería haber respaldo, ni `gap`, ni avisos. Es la prueba de que
  un corte corto no da falsas alarmas. Sí baja la cobertura: el minuto sin recepciones no deja fila (unos 2 por
  sensor).
- **F5b, 15 min:**
  - Pasa todos los umbrales.
  - A los 10 min sin WiFi, cada nodo levanta su red de rescate (AP) ([PUESTA-EN-MARCHA §2](PUESTA-EN-MARCHA.md#2-grabar-los-otros-nodos)). La 8DI-8RO por WiFi, igual; la que va por cable, si el cable sigue con red, deja la WiFi apagada y no levanta la red de rescate. Anotá, para cada 8DI-8RO con cable, si el cable cayó durante el corte.
  - Al volver el router, el AP tendría que apagarse y el nodo reconectarse. Según el código, eso no está verificado en
    hardware: esta prueba lo verifica.
  - Si el AP ya subió una vez en ese arranque, un corte posterior no lo vuelve a levantar.
- **En el informe (F5b):** un `gap` con causa `expired` por cada sensor numérico, avisos de sin señal de todos los equipos y los
  `recovered` al volver. Las órdenes que el master haya mandado durante el corte, sin el estado pedido.
- **Recuperación:** por nodo, desde que el router tiene red hasta su primer `recovered`. Anotá el más lento. Si alguno
  no vuelve solo, es un hallazgo.

#### F6 · El proceso del master muerto

- **Qué tiene que hacer:**
  - El supervisor lo relanza a los ~6 s. Si quedó colgado, lo mata tras 1 min sin contestar y lo relanza (§0).
  - Si vuelve antes de 180 s, los nodos no llegan a entrar en respaldo.
  - Si se cae con la válvula abierta, la Potencia la cierra igual a los 30 s ([SISTEMA §5.8](SISTEMA.md)).
- **En el informe:** un `master,arranque`, con el tiempo caído antes. Si la caída pasa de 5 min, un silencio.
- **Recuperación:** el tiempo caído que da el informe. [decisión: cuánto se acepta]

#### F7 · La PC del master reiniciada

- **Qué tiene que hacer:**
  - Mientras la PC está caída, los nodos entran en respaldo a los 180 s y la válvula queda cerrada.
  - Al arrancar la PC, el master vuelve solo ([PUESTA-EN-MARCHA §4](PUESTA-EN-MARCHA.md#4-primeras-comprobaciones)).
  - Los nodos salen del respaldo y el master reafirma lo suyo.
- **El que avisa es el check de afuera** (`latido.txt`, §0): al volver, el master no manda nada por Telegram.
- **En el informe:** un `master,arranque` con el tiempo caído, y en ese rato la cobertura de todos los sensores en
  baja, sin `gap`: el master no estaba para anotarlo. Un silencio, si pasa de 5 min.
- **Recuperación:** desde que se pide el reinicio hasta el primer dato en el CSV.

#### F8 · La PC del master sin luz

- **Qué tiene que hacer:** lo mismo que en F7. Además:
  - la PC se prende sola al volver la luz (§0);
  - el CSV del día sigue legible: a lo sumo se pierde la última fila.
- **En el informe:** lo mismo que en F7, y el informe corre sin errores sobre el CSV cortado: descarta la fila cortada
  y la cuenta en la cabecera («N descartadas»).
- **Si la PC no se prende sola,** es un hallazgo: anotalo. Prenderla a mano se cuenta según §5.

#### F9 · Sin internet, con la red andando (opcional)

- **Qué tiene que hacer:** seguir controlando igual. La hora de los nodos sale del master ([PUESTA-EN-MARCHA §0](PUESTA-EN-MARCHA.md#0-una-sola-vez-antes-de-empezar)),
  así que no se pierde. Sólo Telegram se queda sin salida: el master sale a internet nada más que para eso
  ([SISTEMA §5.10](SISTEMA.md)).
- **En el informe:** sin `gap` ni arranques. Los avisos que no salieron se reintentan unos 8 min y medio y después se
  descartan (F5): quedan en la web y en el CSV.

#### F10 · Tanque de solución vacío (opcional)

- **Qué tiene que hacer:**
  - Con CORTE seco, la bomba de riego no arranca.
  - A los 60 s, el aviso «Riego trabado por tanque vacío» ([PUESTA-EN-MARCHA §3](PUESTA-EN-MARCHA.md#3-alta-en-equipos)).
  - Al volver el flotante al agua, se destraba sola ([Riego › Flotantes](../Nodos/Riego/README.md#flotantes-del-tanque-de-solución)).
- **Cuándo:** lejos de un riego programado.
- **En el informe:** el aviso, y el cierre al volver.

#### F11 · Garrafa cerrada (opcional)

- **Qué tiene que hacer:**
  - Los pulsos no suben el CO₂.
  - El master avisa, pero no bloquea, porque es una falla del lado seguro ([SISTEMA §5.4](SISTEMA.md)).
- **Cuándo:** con luces prendidas y la extracción quieta, más de 1 h. El aviso sale tras 1 h pidiendo CO₂, con al
  menos 3 pulsos, sin que suba 20 ppm. Es fijo (`co2_guard.h`), y cortar la demanda reinicia la hora.
- **En el informe:** el aviso. Al abrir la llave, el CO₂ vuelve a su banda.

### 2.2 Lo que el sistema no puede ver

Estas fallas no las detecta ningún sensor de Canopilot. Las cubre la ronda física diaria (§4) y, en algunos casos,
una regla.

| Falla | Por qué no la ve | Cómo se nota | Qué la puede cubrir |
|---|---|---|---|
| Una carga desenchufada, quemada o apagada desde su panel | El relé conmuta igual. Sólo un equipo que mide consumo avisa si prendió sin consumir ([SISTEMA §5.7](SISTEMA.md)) | El efecto no llega: la humedad no baja aunque el deshumidificador «esté prendido» | Una regla de duty, como «el deshumidificador está al 95 % hace 24 h → avisar» ([README](../README.md)) |
| Un relé soldado | La orden cambia, pero el contacto no | Por el efecto | Sólo para el CO₂: el guardián ve que sube con la válvula cerrada ([SISTEMA §5.4](SISTEMA.md)) |
| El cooler de un Clima parado | No tiene tacómetro | Ese Clima marca 1-2 °C más que los otros ([Clima](../Nodos/Clima/README.md#qué-pasa-ante-fallas)) | La ronda: mirar que giren |
| Un sensor de CO₂ que lee de menos, pero se mueve | No se distingue de uno sano ([SISTEMA §5.4](SISTEMA.md)) | — | La alarma independiente |
| El DIM abierto de noche | Las lámparas quedan al 100 % | Luz de noche | La regla de fuga de luz ([PUESTA-EN-MARCHA §3](PUESTA-EN-MARCHA.md#3-alta-en-equipos)) |
| Una lámpara quemada | El relé no mide | Menos lux en el BH1750 | La ronda |
| Una válvula de riego trabada o un gotero tapado | Sin sensor de flujo, no se mide ([PUESTA-EN-MARCHA §4](PUESTA-EN-MARCHA.md#4-primeras-comprobaciones)) | Sustrato seco, plantas | La ronda |
| Una pérdida de agua | No hay sensor | Agua en el piso | La ronda |

**Opcional, para ver el límite:** apagar el deshumidificador desde su panel durante 1 h, de día.

- **Qué tiene que pasar:** el relé sigue prendido y la humedad sube. El informe no muestra ninguna orden fallida: el
  estado del relé es el pedido.
- **Qué demuestra:** el límite, nada más. No cuenta para el aprobado.
- **Nada de abrir la caja:** se hace desde el panel del equipo.

## 3. Calendario

| Día | Qué |
|---|---|
| 1 a 4 | **Limpios:** la línea de base. Nada se toca salvo el mantenimiento (§4). |
| 5 | F3 a la mañana; F6 a la tarde, por lo menos 2 h después y con F3 ya recuperada. |
| 6 | F1. |
| 7 | F5a. F9 (opcional), en otro horario. |
| 8 | F4, con luces prendidas. |
| 9 | F5b. |
| 10 | F2, de noche. F10 (opcional), de día. |
| 11 | F7 a la mañana; F8 a la tarde, por lo menos 4 h después. |
| 12 a 15 | **Limpios:** sirven para comparar contra la línea de base y para ver si queda algo de las fallas. |

F11 y la prueba opcional del deshumidificador, si se hacen, van en el día 8 o el 10, separadas de la otra falla.
**Si una falla no se recupera sola,** se arregla, se anota y la siguiente se corre al otro día.

## 4. Rutina diaria

**Dónde:** una carpeta `prueba-larga\` en la PC del master, fuera del repo, con `BITACORA.md`, `informes\` y
`capturas\`. La bitácora tiene datos de la instalación: no se publica. [decisión: dónde guardarla]

**Todos los días, a la misma hora:**

1. Corré `python tools/informe_prueba.py %USERPROFILE%\canopilot-master\datos --desde AAAA-MM-DD` (la fecha del día 1)
   y guardá la salida en `informes\dia-NN.txt`.
2. En la web del master, anotá el **% en banda** de cada controlador y los avisos activos. Una captura de Estado va a
   `capturas\`.
3. **La ronda física** (5 min):
   - las lámparas, según el horario;
   - el deshumidificador anda, y su tanque;
   - la garrafa: llave y presión;
   - el tanque de solución;
   - los coolers de los Clima giran;
   - la alarma de CO₂ independiente, si la tenés, con alimentación;
   - las plantas.
4. Completá la entrada del día en `BITACORA.md`.

**El mantenimiento** se anota con la hora: llenar el tanque, vaciar el deshumidificador, cambiar la garrafa. Si no
pasa por la web, no es una intervención. [decisión]

**Cambios de configuración:** ninguno durante la prueba. Si hace falta uno, es una intervención (§5).

**La entrada de cada día:**

```text
## Día NN · AAAA-MM-DD
Versión (master,arranque): …
Informe: informes/dia-NN.txt
Arranques: N (provocados: N) · Silencios > 5 min: N · Órdenes sin estado a los 60 s: N (explicadas: N)
Intervenciones: N · Avisos: N
Cobertura más baja: <clave> NN % (por qué)
% en banda: <controlador> NN % · <controlador> NN % · …
Falla provocada: F? de HH:MM a HH:MM
  Predicción: …
  Resultado: …
  Recuperación medida: …
Mantenimiento: …
Ronda física: ok / qué no
Fuera de lo esperado: …
```

## 5. Criterio de aprobado

**[decisión]** Todo lo de esta sección lo define el dueño antes del día 1. Esto es una propuesta.

**Para aprobar hace falta todo esto:**

| # | Criterio | Cómo se comprueba |
|---|---|---|
| A | **Disponibilidad.** En los días limpios, ningún arranque ni silencio que no esté explicado. | El informe |
| B | **Datos.** En los días limpios, cada sensor con una cobertura de al menos [decisión: un umbral, o la de la línea de base] y cada hueco explicado. | El informe |
| C | **Fallas provocadas.** Cada una aparece en el informe y avisa como dice §2.1, y se recupera sola en [decisión: un tiempo por falla]. | El informe y la bitácora |
| D | **Órdenes.** Ninguna orden sin el estado pedido a los 60 s que no explique una falla provocada. | El informe |
| E | **Control.** El % en banda de cada controlador en los días 12 a 15 no es peor que en los días 1 a 4 [decisión: tolerancia]. Las luces cumplen el horario y los riegos programados se hacen. | La bitácora |
| F | **Intervenciones.** Ninguna fuera de las fallas provocadas. | El informe |

**Qué reinicia la cuenta: [decisión]**

Propuesta:

1. **Una intervención manual,** sea una orden o un cambio de configuración desde la web, que no sea parte de una falla
   provocada.
2. **Una falla real que el sistema no detectó o no avisó** cuando las docs dicen que tiene que avisar.

Para decidir:

- **¿Qué significa «reiniciar»?**
  - (a) volver al día 1;
  - (b) seguir hasta juntar 4 días limpios seguidos después del arreglo.
- **Una falla de la tabla 2.2 que aparece sola** (un cooler parado, por ejemplo). Propuesta: no reinicia. Se anota
  como límite conocido, porque el sistema no promete verla.
- **El master caído no avisa a nadie** (F7). Si pasa solo, ¿reinicia por el punto 2?
- **Un arreglo de firmware o del master** a mitad de la prueba. Propuesta: reinicia, porque cambia lo que se está
  probando.
- **Prender la PC a mano** si no arranca sola (F8). Propuesta: se cuenta como intervención.

**Se para la prueba,** sin esperar el criterio, si salta la alarma de CO₂ independiente, si hay olor a quemado o si un
relé o una carga calienta de más. Primero se pone a salvo, después se diagnostica
([12 · Diagnosticar](../aprender/12-diagnosticar.md)).

## 6. Al terminar

- **Los 15 informes y la bitácora.**
- **Una tabla de las fallas provocadas,** con la predicción, el resultado y el tiempo de recuperación medido. Esos
  tiempos pasan a las docs: hoy casi ninguno está medido.
- **El veredicto,** criterio por criterio (A a F), con lo que reinició la cuenta, si algo la reinició.
