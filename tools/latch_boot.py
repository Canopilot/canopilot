"""Deja en modo descarga una placa ESP32 que no entra sola (el auto-reset de esptool no alcanza): con BOOT
apretado a mano, pulsa EN por RTS cada 2 s hasta que el banner dice DOWNLOAD_BOOT. El modo se decide en el flanco
de reset, así que después de "LATCH OK" se suelta BOOT y se flashea sin volver a resetear.

Uso: .venv/Scripts/python.exe tools/latch_boot.py COMn [segundos=60]
  sale 0 con "LATCH OK" y el banner; sale 1 con "LATCH TIMEOUT".
Después: esptool --before no-reset ... (o el flasheo de siempre, si no resetea la placa).

Probado en el primer Clima (WROOM-32 con CP210x, 26-10-2026).
"""
import re
import sys
import time

import serial

port = sys.argv[1]
limite = float(sys.argv[2]) if len(sys.argv) > 2 else 60.0

s = serial.Serial()
s.port = port
s.baudrate = 115200
s.timeout = 0.1
s.dtr = False
s.rts = False
s.open()
s.read(10000)
t0 = time.time()
n = 0
while time.time() - t0 < limite:
    n += 1
    s.rts = True
    time.sleep(0.1)
    s.rts = False
    data = b""
    t = time.time()
    while time.time() - t < 1.5:
        data += s.read(4096)
    # El banner es "boot:0x3 (DOWNLOAD_BOOT(UART0/UART1/SDIO_REI_REO_V2))": el modo lleva paréntesis adentro,
    # así que se toma la palabra y no se espera el cierre.
    m = re.search(rb"boot:0x\w+ \((\w+)", data)
    modo = m.group(1).decode() if m else "sin banner"
    print(f"{time.strftime('%H:%M:%S')} intento {n}: {modo}", flush=True)
    if modo == "DOWNLOAD_BOOT":
        print(data.decode("utf-8", "replace"), flush=True)
        s.close()
        print("LATCH OK")
        sys.exit(0)
    time.sleep(0.5)
s.close()
print("LATCH TIMEOUT")
sys.exit(1)
