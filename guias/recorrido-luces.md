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
| 1 | Potencia: una Waveshare ESP32-S3-ETH-8DI-8RO, que trae el ESP32 y 8 relés: una lámpara por canal, CH2 y CH3, o hasta CH5 con cuatro | [Placas](que-comprar.md#placas) |
| 1 a 4 | Lámparas, cada una con una corriente que entre en su relé; si no entra, un contactor | [Luces y DIM](que-comprar.md#luces-y-dim) |

**Lo que se olvida**

| Cant. | Qué | Dónde se elige |
|---|---|---|
| 1 | Fuente central de 5 V y 5 A, ajustable a 5,1-5,2 V | [Fuentes](que-comprar.md#fuentes) |
| 1 | Fuente de 12 o 24 V y 1 A o más, para la placa de la Potencia | [Fuentes](que-comprar.md#fuentes) |
| — | Conectores de palanca tipo Wago 221 para unir los cables de la fuente | [Fuentes](que-comprar.md#fuentes) |
| 1 | Caja IP65 con prensacables, con su diferencial y su térmica: con el DIM abierto, las 4 lámparas tiran ~18 A | [Cajas](que-comprar.md#cajas), [Qué pedirle al electricista](que-pedirle-al-electricista.md) |

**Opcional:** el DIM, para regular el brillo: un 2N2222 con una de 1 kΩ y una de 10 kΩ, o un módulo MOSFET doble, hasta
los drivers que acepten PWM por su entrada DIM ([Luces y DIM](que-comprar.md#luces-y-dim)). Un sensor de luz BH1750 en el Clima,
para que el master siga a las luces medidas en lugar del horario ([Sensores de clima](que-comprar.md#sensores-de-clima)).

**Quizás ya tenés:** las lámparas y el tester.

## 3. Probalo antes de comprar

En el [simulador del sitio](../web/index.html):

1. En Estado, la barra del ciclo de 24 horas dice a qué hora prenden y a qué hora se apagan las luces.
2. En Más → Configurar → Fases, cambiá **Prenden a las** y **Horas de luz** de la fase activa y guardá. Volvé a Estado:
   la barra sigue al horario nuevo.
3. Pensá qué pasa con **Luz continua (24 horas)**: no se apagan, y las reglas que miran el inicio del día usan la
   referencia diaria.

## 4. Armarlo

- La Potencia y el DIM: [Armar el tablero](armar-el-tablero.md). Lo de 220 V: [Qué pedirle al electricista](que-pedirle-al-electricista.md).

## 5. Configurarlo en el master

1. En Más → Configurar → Fases, **Prenden a las** y **Horas de luz** de cada fase.
2. En Más → Cultivo → Luces, en **Modo**, que las luces vayan «Por horario» (las manda el master) o con un sensor de
   luz.
3. Con DIM: en Más → Configurar → Equipos, en la Potencia, la luz regulable con la tilde **Regulable**. En su
   **Avanzado**, «Rampa luces» (de 5 a 3600 s, 60 s de fábrica) y «Espera entre lámparas» (de 0,5 a 120 s, 60 s de
   fábrica).

## 6. Comprobar que anda

En Fases, poné **Prenden a las** dos minutos después de la hora del master y guardá. A esa hora prenden de a una, con
la espera entre lámparas, y en Estado la barra del ciclo marca las luces prendidas. Volvé a poner tu horario.

## 7. Si no anda

- **Dice «Sin hora».** Si las luces estaban prendidas por horario, el master las deja
  completar la franja en curso y después las apaga. Tras reiniciar sin hora, quedan apagadas. Con luz continua,
  sin un fin de franja programado, también quedan apagadas. Revisá la etapa de la hora en [Armar el master](armar-el-master.md).
- **Prenden pero el brillo no cambia.** Falta la tilde **Regulable**, o el DIM no llega a los drivers: mirá el cableado en
  [Armar el tablero](armar-el-tablero.md).

## Seguí en

- [Armar el tablero](armar-el-tablero.md).
- [Todos los recorridos](README.md#qué-querés-lograr).
