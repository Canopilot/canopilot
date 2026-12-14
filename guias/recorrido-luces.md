**Español** · [English](recorrido-luces.en.md)

# ¿Cómo manejo las luces?

La Potencia prende las lámparas con el horario de la fase y, con el DIM, les baja y sube el brillo con una rampa. Los
números de ejemplo son para aprender a usarlo, no una recomendación de cultivo.

## 1. Qué vas a lograr

Que las luces prendan y apaguen solas a la hora de la fase, de a una, y que el brillo suba y baje con una rampa.

## 2. Qué necesitás

**Necesario**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | El master: una PC con Windows o una Raspberry Pi siempre prendidas, o un ESP32-S3 | [Placas](que-comprar.md#placas) |
| 1 | La Potencia Waveshare (ESP32-S3-ETH-8DI-8RO), la recomendada: trae el ESP32 y 8 relés; una lámpara por canal, CH1 y CH2, o hasta CH4 con cuatro | [Placas](que-comprar.md#placas) |
| 1 a 4 | Lámparas, mejor con un contactor o un SSR cada una, que prende su relé; directo al relé, sólo si el pico de arranque (inrush) de sus drivers entra | [Luces y DIM](que-comprar.md#luces-y-dim), [16 · Cargas grandes](../aprender/16-cargas-grandes-contactor.md#teoría-mínima) |

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Fuente de 12 o 24 V y 1 A o más para la Potencia (acepta de 7 a 36 V): va aparte, por bornera | [Fuentes](que-comprar.md#fuentes) |
| 1 | Opcional, con la 8DI-8RO: cable de red de la Potencia al router; sin él, va por WiFi, con su antena | [Placas](que-comprar.md#placas) |
| — | Conectores de palanca tipo Wago 221 para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |
| 1 | Caja IP65 con prensacables, con su diferencial y su térmica: con el DIM abierto, las 4 lámparas tiran ~18 A | [Cajas](que-comprar.md#cajas), [Qué pedirle al electricista](que-pedirle-al-electricista.md) |

**Opcional:** el DIM, para regular el brillo: un 2N2222 con una de 1 kΩ y una de 10 kΩ, o un módulo MOSFET doble, hasta
los drivers que acepten PWM por su entrada DIM ([Luces y DIM](que-comprar.md#luces-y-dim)). Un sensor de luz BH1750 en
un Clima: con el DIM, las lámparas quedan prendidas de noche con el brillo en cero y una regla las corta si el dim
falla; sin él, el master las corta de noche con el relé ([Sensores de clima](que-comprar.md#sensores-de-clima)).

**Quizás ya tenés:** las lámparas y el tester.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html):

1. En Estado, la barra del ciclo de 24 horas dice a qué hora prenden y a qué hora se apagan las luces.
2. En Más → Cultivo → Fases, cambiá **Prenden a las** y **Horas de luz** de la fase activa y guardá. Volvé a Estado:
   la barra sigue al horario nuevo.
3. Pensá qué pasa con **Luz continua (24 horas)**: no se apagan, y las reglas que miran el inicio del día usan la
   referencia diaria.

## 4. Armarlo

- La Potencia y el DIM: [Armar el tablero](armar-el-tablero.md). Las lámparas, o el contactor o el SSR que las
  prende, van al contacto NA (normal abierto; en la placa dice NO). Lo de 220 V: [Qué pedirle al electricista](que-pedirle-al-electricista.md).
- Grabá la Potencia como en [Armar el tablero](armar-el-tablero.md): §5 con la Waveshare, §6.2 con el devkit.

## 5. Configurarlo en el master

1. En Más → Cultivo → Fases, **Prenden a las** y **Horas de luz** de cada fase.
2. En Más → Cultivo → Luces, en **Modo**, que las luces vayan «Por horario» (las manda el master) o con un sensor de
   luz.
3. En Más → Equipos, la Potencia aparece como **Nuevo**: dala de alta con
   [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#alta-potencia-riego). En **Configurar salidas**, en el bloque **Luz**, la sección **Lámparas** trae CH1-CH4 con el
   devkit y CH1 y CH2 con la Waveshare; para sumar CH3 o CH4, **Agregar lámpara**.
4. «Espera entre lámparas», en Más → Cultivo → Luces, «Alimentación y dimmer»: en la 8DI-8RO, 2 s de fábrica (de 0,5
   a 30 s); en la Potencia con devkit ESP32-WROOM-32 y en la Relay-6CH, 60 s (de 0,5 a 120 s). Sin BH1750 o sin DIM, «Alimentación» queda en **Automática** (viene así): el master usa el grupo Lámparas, las prende
   con el horario y de noche las corta con el relé al terminar la rampa. Con los dos, manda la regla del paso 6.
5. Con DIM: en **Configurar salidas**, dejá tildado **Regulable** en la luz (viene tildado), y en Más → Cultivo → Luces,
   «Rampa luces» (de 5 a 3600 s, 60 s de fábrica).
6. Con DIM y BH1750, en Control → Reglas, activá las dos reglas de fábrica, que vienen **pausadas** (tildá su casilla: pasa de
   «Pausada» a «Activa»; [PUESTA §3](../docs/PUESTA-EN-MARCHA.md#3-alta-en-equipos)): «Lámparas antes del día», que
   prende las lámparas 5 min antes de la luz y las vuelve a prender al otro día después de un corte de la fuga, y «Fuga
   de luz» (si el dim falla de noche, las lámparas van al 100 %: la regla las apaga). Con «Lámparas antes del día»
   activa, «Alimentación» en Automática no las maneja: manda la regla. «Fuga de luz» aparece cuando existen la Potencia y el Clima con su BH1750
   `bh1750_23`; si tu BH1750 es otro, no aparece y se arma con **Agregar regla**.

## 6. Sumar lámparas, NA o NC, y qué pasa al reiniciar

**Sumar lámparas.** El grupo «Lámparas» llega a cuatro, CH1-CH4. Con el devkit vienen las cuatro; en la
Waveshare, CH1 y CH2, y CH3 y CH4 se suman con **Agregar lámpara** (§5, paso 3), que marca **Salida 3 en Lámparas** o
**Salida 4 en Lámparas** en el nodo. También se marcan desde la web del nodo.

- Un canal del grupo es sólo de «Lámparas»: no acepta órdenes sueltas ni otra Función. Para usarlo en otra cosa,
  **Quitar de Lámparas** y elegile la Función; al salir del grupo queda apagado.
- Para dejar una lámpara apagada un tiempo sin descablearla: en Más → Cultivo → Luces, **Lámparas una por una**,
  destildala y guardá. Vuelve cuando la tildás.

**NA o NC.** El contacto dice qué hace la carga cuando el relé se queda sin corriente: en NA (en la placa, NO) se
desconecta; en NC queda conectada. Si se corta la fuente de la Potencia y los 220 V siguen, una lámpara en NC queda
prendida, de día o de noche, y Canopilot no la puede apagar; en NA se apaga. Por eso las lámparas van en NA, y la web
no deja sumar un canal en NC: dice «Pasá CH3 a NA antes de agregarlo». Se cambia en **Configurar salidas**, en la fila
del canal, **Configurar CH3**: destildá **Normalmente cerrado (NC)**. La tilde tiene que coincidir con el borne donde
está el cable, COM–NA o COM–NC.

**Al reiniciar:**

- **La Potencia** arranca con las lámparas apagadas, nunca prendidas. Si es hora de luz, el master las vuelve a
  prender de a una, con la «Espera entre lámparas».
- **El master** las mantiene según el horario todo el tiempo: si se reinicia a mitad del día, las vuelve a prender.
- **La Potencia sin el master** termina la franja en curso y sigue el horario sola. Si además se reinicia, quedan
  apagadas hasta que vuelva el master con hora. Más en [¿Qué pasa si se corta la luz o la WiFi?](cortes-de-luz-y-wifi.md).

## 7. Comprobar que anda

En Fases, poné **Prenden a las** dos minutos después de la hora del master y guardá. A esa hora prenden de a una, con
la «Espera entre lámparas», y en Estado la barra del ciclo marca las luces prendidas. Volvé a poner tu horario.

## 8. Si no anda

- **Dice «Sin hora».** Si las luces estaban prendidas por horario, el master las deja
  completar la franja en curso y después las apaga. Tras reiniciar sin hora, quedan apagadas. Con luz continua,
  sin un fin de franja programado, también quedan apagadas. Revisá la etapa de la hora en [Armar el master](armar-el-master.md).
- **Prenden pero el brillo no cambia.** Falta la tilde **Regulable**, o el DIM no llega a los drivers: mirá el cableado en
  [Armar el tablero](armar-el-tablero.md).

## Seguí en

- [¿Cómo riego una zona?](recorrido-riego.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
