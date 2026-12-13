**Español** · [English](15-garrafa-regulador-caudal.en.md)

# 15 · Garrafa, regulador y caudal

Antes, [00 · Seguridad](00-seguridad.md) y [La alarma de CO₂ independiente](../guias/alarma-co2.md). Esta lección no
reemplaza a la alarma, que es recomendada: es lo único que corta la válvula si falla el software o se pega el relé.

## Para qué te sirve en Canopilot

- **Antes de abrir la garrafa, la puesta en marcha pide dos números:** el caudal, que indica el caudalímetro del
  regulador, y el tope por hora, elegido con ese caudal ([PUESTA §1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas),
  [HARDWARE §6](../docs/HARDWARE.md#6-lo-que-decide-quien-lo-instala-antes-de-energizar)).
- **El tope por hora** («CO2 tope por hora», 120 s de fábrica) es cuánto puede estar abierta la válvula en cualquier
  hora, aunque el sensor lea de menos ([SISTEMA §5.8](../docs/SISTEMA.md#58-cuando-falta-el-master)).
- **El pulso y la espera de mezcla** dependen del caudal y del tamaño de la sala
  ([SISTEMA §5.4](../docs/SISTEMA.md)).

## Teoría mínima

**La cadena.** La garrafa, con su llave de mano. El regulador, que baja la presión de la garrafa a la de trabajo,
con su caudalímetro. La electroválvula de la Potencia (CH7 de fábrica), solenoide normal cerrada de resorte ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)). La manguera a la
sala.

**Cómo se une.** El orden es garrafa › regulador › válvula › manguera hasta la sala, con un tramo corto de manguera
entre el regulador y la válvula: la válvula sólo ve la presión de trabajo. La válvula tiene rosca NPT y la manguera
no: entre las dos va una espiga, un conector con rosca NPT del lado de la válvula y una púa para manguera del otro.
La rosca NPT es cónica y sella con cinta de teflón en la rosca; mirá si la rosca de tu válvula es hembra o macho
para comprar la espiga que enrosque. La manguera se calza en la púa y se asegura con una abrazadera. Al conectar, agua con jabón en cada unión.

![Garrafa sujeta a la pared con su llave manual, regulador con reloj y caudalímetro, tramo corto de manguera, electroválvula normal cerrada conectada a la salida CH7 de la Potencia a través del contacto de la alarma, espiga con rosca NPT y púa, y manguera con abrazadera hacia la sala](img/15-garrafa.svg)

**Caudal** es cuántos litros de gas pasan por minuto con la válvula abierta. Lo fija cómo ajustaste el regulador: si
lo tocás, cambia y hay que leerlo de nuevo.

**Cuánto sube la sala.** El volumen, en litros, es largo × ancho × alto en metros, por 1000. Por cada segundo de
válvula abierta, el CO₂ sube:

> ppm por segundo = caudal (L/min) ÷ 60 ÷ volumen (L) × 1.000.000

Es el peor caso: sala cerrada, sin pérdidas y sin plantas. **Redondeá el caudal para arriba y el volumen para
abajo:** los dos errores quedan del lado seguro.

**Ejemplo, con números inventados para la cuenta.** Sala de 2 × 2 × 2 m: 8000 L. Caudal de 4 L/min: 4 ÷ 60 ÷ 8000 ×
1.000.000 = **8,3 ppm por segundo**. Un pulso de 5 s sube unos 42 ppm. Los 120 s de fábrica, en una hora, suben unos
1000 ppm.

**El tope.** Elegilo para que una hora de tope no lleve la sala cerrada del aire de afuera (unas 430 ppm hoy,
[11](11-sensores.md)) a 2000 ppm. En el ejemplo: (2000 − 430) ÷ 8,3 = 189 s, y se redondea para abajo: los 120 s de
fábrica entran con margen. El tope se cambia en la web del master, en Más → Equipos, «Avanzado» de la tarjeta de la
Potencia: «CO2 tope por hora», en segundos, de 1 a 3600 ([13](13-web-del-master.md)). Queda guardado en la Potencia y
sobrevive al reinicio, igual que lo que ya se abrió en la última hora.

## Seguridad con la garrafa

| Qué | De dónde sale |
|---|---|
| Parada y sujeta a algo firme, para que no se caiga; la sujeción, a unos dos tercios de su altura | [Air Products, hoja de seguridad del CO₂ §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf); [Griffith, cambio de garrafa](https://www.griffith.edu.au/__data/assets/pdf_file/0032/327938/Gas-Cylinder-Change-Over-SOP.pdf), paso f |
| Donde está, la temperatura no pasa de 50 °C: lejos de lámparas y calefactores | [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| Un regulador hecho para CO₂ y para la presión de la garrafa | [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| La llave se abre despacio, parado al costado del regulador, nunca enfrente ni detrás | [Griffith](https://www.griffith.edu.au/__data/assets/pdf_file/0032/327938/Gas-Cylinder-Change-Over-SOP.pdf), paso k; [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| Pérdidas: agua con jabón en cada unión. Si hace burbujas, cerrás la llave, ajustás y probás de nuevo | [Griffith](https://www.griffith.edu.au/__data/assets/pdf_file/0032/327938/Gas-Cylinder-Change-Over-SOP.pdf), paso l |
| La llave se cierra cuando la garrafa se vacía, aunque siga conectada | [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| Se mueve con un carrito: ni arrastrada ni rodando | [Air Products §7](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf) |
| El CO₂ no tiene olor, pesa más que el aire y se junta abajo. Con 10 % o más, desmaya o mata | [Air Products §9 y §11](https://airproducts.co.za/wp-content/uploads/2021/06/MSDS-018A-APSAP-Carbon-Dioxide-GHS-2021-01.pdf); los límites, en [00](00-seguridad.md) |
| Si el master avisa que el CO₂ sube con la válvula cerrada, cerrás la llave de la garrafa: el software no la puede cerrar | [SISTEMA §5.4](../docs/SISTEMA.md) |

## Práctica: leer el caudal y calcular tu tope

**Necesitás:** el regulador con su caudalímetro, un metro, papel y la calculadora del celular. Para el último paso,
la garrafa, cuando la conectes: después de cumplir [PUESTA §1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas).

**Hacés:**

1. Medí la sala por dentro y calculá su volumen en litros. Redondeá para abajo.
2. Leé el caudal en el caudalímetro del regulador, ajustado como va a quedar. Redondeá para arriba.
3. Hacé la cuenta: ppm por segundo, cuánto sube un pulso y tu tope. Cargá el tope en «CO2 tope por hora».
4. Al conectar la garrafa: sujetala, abrí la llave despacio, parado al costado, y pasá agua con jabón por cada unión.

**Tenés que ver:**

- **Paso 2:** un número en L/min. Mirá en el manual del regulador que la escala del caudalímetro sea para CO₂.
- **Paso 3:** tres números anotados en la [checklist](../guias/checklist-puesta-en-marcha.md): el caudal, los ppm por
  segundo y el tope. Al volver a abrir Equipos, «CO2 tope por hora» muestra tu tope.
- **Paso 4:** ninguna burbuja. Si hay, cerrás, ajustás y repetís.

## Errores típicos

- **Leer el caudal y después tocar el regulador.** El número ya no vale.
- **Quedarse con los 120 s de fábrica sin hacer la cuenta.** En el ejemplo entran, pero en una sala de 1 × 1 × 2 m
  (2000 L) con el mismo caudal son unos 4000 ppm en una hora.
- **Redondear para el lado equivocado.** Caudal para arriba, volumen para abajo.
- **Creer que el tope protege a las personas.** Es un límite del software de la Potencia; a las personas las protege
  la [alarma independiente](../guias/alarma-co2.md).
- **La garrafa suelta o acostada.** Se cae y rompe la llave o el regulador.
- **Buscar pérdidas con el olfato.** El CO₂ no tiene olor: agua con jabón.
- **Una electroválvula con capacitor de cierre.** Acá no sirve
  ([HARDWARE §5](../docs/HARDWARE.md#5-trampas-que-ya-mordieron-o-pueden-morder)).

## Seguí en

- [PUESTA-EN-MARCHA §1.8](../docs/PUESTA-EN-MARCHA.md#1-banco-de-la-potencia-sin-cargas): los tres requisitos antes de conectar la garrafa.
- [La alarma de CO₂ independiente](../guias/alarma-co2.md).
- [SISTEMA §5.4](../docs/SISTEMA.md): el pulso, la espera de mezcla y el guardián.
- [Armar el Clima](../guias/armar-el-clima.md).
- [Todas las lecciones](README.md).
