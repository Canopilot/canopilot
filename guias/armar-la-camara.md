**Español** · [English](armar-la-camara.en.md)

# Armar la Cámara

La Cámara saca una foto JPEG de la planta cuando el master se la pide, a pedido o programada. No hay video. Es una placa
ESP32 con la cámara incluida: sus pines son fijos y no hay nada que cablear salvo la alimentación
([Cámara](../Nodos/Camara/README.md)). Es el nodo más simple; si se cae, nada más del sistema depende de él.

Las capturas requieren el **master en PC**. En el master ESP32, la ruta Cámara explica que no está disponible.

**Estado:** la receta de la Cámara valida, pero todavía no se grabó ni se probó con una placa real. Si una prueba no
da, abrí un issue ([CONTRIBUTING](../CONTRIBUTING.md)).

**Antes de empezar:** [02 · Tensión, corriente y GND](../aprender/02-tension-corriente-gnd.md),
[04 · Multímetro](../aprender/04-multimetro.md), [14 · Unir cables](../aprender/14-unir-cables.md) y [13 · La web del master](../aprender/13-web-del-master.md).

## 1. Lista de materiales

- Una de las placas de la tabla de [Cámara › Placa](../Nodos/Camara/README.md#placa). La de fábrica es la AI-Thinker
  ESP32-CAM.
- Con la AI-Thinker, la base ESP32-CAM-MB para grabarla: la placa no trae USB
  ([Qué comprar](que-comprar.md#cámara)).
- Para la alimentación: cable de cobre de 0,5 mm² por polo y un capacitor de 1000 µF
  ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)); una bornera de tornillo soldada a una placa perforada, o un
  shield de borneras, para que la fuente entre a la placa ([14 · Unir cables](../aprender/14-unir-cables.md)).
- Una caja para la sala, con la lente libre ([Montaje](montaje-sala-humeda.md#los-nodos-en-la-sala)).

Las herramientas, en [Herramientas](herramientas.md).

## 2. Etapas de armado

Cada etapa termina con una prueba que se mide. **Si no da, no pasás a la siguiente.** USB y fuente nunca a la vez
([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).

**Si una prueba no da:** apagá y desenchufá, revisá la polaridad y cada cable, probá otro cable USB y, si sigue sin
dar, abrí un issue con la foto de esa etapa ([CONTRIBUTING](../CONTRIBUTING.md)).

### Etapa 1 · La placa, grabada

- **Qué se hace:**
  - Si tu placa no es la AI-Thinker, en `Nodos/Camara/camara.yaml` cambiá la línea `modelo: modelos/ai-thinker.yaml` por
    el archivo de tu placa, por ejemplo `modelo: modelos/wrover-kit.yaml`
    ([Cámara › Placa](../Nodos/Camara/README.md#placa)).
  - Grabarla con ESPHome: la Cámara todavía no se graba desde canopilot.com. Seguí
    [Instalar › Sin navegador](instalar.md#sin-navegador-grabar-con-esphome); el comando del paso 5 ya es el de la
    Cámara. La AI-Thinker, encajada en la base ESP32-CAM-MB, con un cable USB de datos. El log termina con la IP del
    nodo: anotala.
- **Prueba:** desde el celular, `http://<ip-del-nodo>:8080/` muestra una foto
  ([Cámara › Qué hace](../Nodos/Camara/README.md#qué-hace)).

### Etapa 2 · La fuente central

- **Qué se hace:**
  - Sacar la placa de la base, o desenchufar el USB.
  - +5 V y GND de la fuente al pin 5V y al GND de la placa, con cable de 0,5 mm² por polo hasta 10 m
    ([HARDWARE §3](../docs/HARDWARE.md#3-alimentación)).
  - El capacitor de 1000 µF entre 5V y GND, respetando la polaridad.
  - La fuente no va por Dupont: los cables entran a la bornera, soldada en una placa perforada, o a un shield de
    borneras ([14 · Unir cables › Del banco a la caja](../aprender/14-unir-cables.md#del-banco-a-la-caja)).
- **Prueba:** con el WiFi activo, pedí varias fotos seguidas y medí entre 5V y GND **en la placa**. Con la fuente en
  5,1-5,2 V tiene que dar 4,8 V o más (el criterio de [Armar el tablero](armar-el-tablero.md)).

### Etapa 3 · El lugar y la altura

- **Qué se hace:** elegir la altura con la cuenta del ángulo de la lente: con la común de 66°, a una distancia *h* el
  cuadro cubre ≈ 1,04 × *h* de ancho por 0,78 × *h* de alto
  ([Dónde va cada sensor](donde-va-cada-sensor.md#cámara)). Montarla en su caja, con la lente libre.
- **Prueba:** la foto de la etapa 1, pedida otra vez, muestra todo lo que querés ver de las plantas.

### Etapa 4 · Alta en el master

- **Qué se hace:**
  - En la web del master, **Más → Operar → Cámara → Agregar cámara**: un nombre y, en «IP o nombre de red», la IP
    del nodo seguida de `:8080`. Antes de crearla comprueba que
    `http://<IP>:8080/` entregue una foto; si falla, corregí la IP y reintentá.
  - Después, en la tarjeta de la cámara, **Configurar › Fotos por día** (de 0 a 48; arranca en 4) y **Guardar**. Las
    fotos programadas se toman sólo durante las horas de luz ([Cámara](../Nodos/Camara/README.md)).
- **Prueba:**
  - **Sacar foto** muestra la foto en la web.
  - Desenchufá la cámara: la web dice que está sin conexión y el resto de la sala sigue igual
    ([Cámara › Qué pasa ante fallas](../Nodos/Camara/README.md#qué-pasa-ante-fallas)).

## 3. Fotos de control

Una carpeta para la Cámara, con las fotos nombradas por etapa (por ejemplo `E2-capacitor.jpg`).

| Etapa | Qué fotografiar |
|---|---|
| 1 | La placa, del lado donde se lea el modelo. La pantalla con la IP del nodo. |
| 2 | El capacitor, donde se vea la polaridad. Los cables en 5V y GND. El multímetro en 5V con el número legible. |
| 3 | La cámara montada, y la primera foto completa. |
| 4 | La tarjeta de la cámara en la web del master. |

## Seguí en

- [Cámara](../Nodos/Camara/README.md): placas, pines y lo pendiente.
- [Dónde va cada sensor](donde-va-cada-sensor.md#cámara).
- [Montaje en una sala húmeda](montaje-sala-humeda.md).
- [Todas las guías](README.md).
