"""Regresión del chequeo de idioma: identidades/selector no son prosa; un texto visible sigue fallando."""
import importlib.util
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location('idioma', ROOT / 'tools/idioma.py')
idioma = importlib.util.module_from_spec(spec)
spec.loader.exec_module(idioma)

(ROOT / '.build').mkdir(exist_ok=True)  # en una copia recién clonada no existe
with TemporaryDirectory(dir=ROOT / '.build') as tmp:
    idioma.MASTER = Path(tmp)
    source = '''const destino = $("#app .destino-ausente");
const valvula = "switch/Valvula CO2";
const puerta = "binary_sensor/Puerta";
const perfiles = ["Temperatura clima_", "Humedad clima_", "Presion clima_", "Luz clima_", "CO2 clima_"];
const id = h("p", {}, "ID: ");
const causa = L("Asignarla vuelve operativo el programa de la zona {zona}", "Assigning it makes zone {zona}'s program operational").replace("{zona}", 1);
const visible = h("p", {}, "Guardar cambios");
'''
    (Path(tmp) / 'casos.js').write_text(source, encoding='utf-8')
    actual = [row[3] for row in idioma.master_faltan()]
    assert actual == ['Guardar cambios'], actual
print('idioma_master_test: ok (selector, identidades, texto bilingue y control positivo)')
