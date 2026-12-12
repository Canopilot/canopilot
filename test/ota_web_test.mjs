// Con captive_portal, ESPHome suma solo la subida de firmware por la web (POST /update) y la deja abierta, sin clave:
// cualquiera en la red graba el equipo aunque tenga ota_password. Toda receta con portal la cierra fuera del rescate.
import { readFileSync, readdirSync, statSync } from 'node:fs';
import { join } from 'node:path';

const fallas = [];
const leer = (p) => readFileSync(p, 'utf8');

// Nodos: el web_server de la base lleva ota: false (la subida queda sólo con el portal del rescate activo).
const base = leer('recipes/packages/cp-node-base.yaml');
const bloque = base.match(/^web_server:\n((?:[ \t]+.*\n|\n)*)/m);
if (!bloque || !/^\s+ota:\s*false\s*$/m.test(bloque[1])) fallas.push('recipes/packages/cp-node-base.yaml: web_server sin «ota: false»');

// Master ESP32: no tiene web_server; el componente define lo mismo.
if (!/cg\.add_define\("USE_WEBSERVER_OTA_DISABLED"\)/.test(leer('components/cp_master/__init__.py')))
  fallas.push('components/cp_master/__init__.py: falta add_define("USE_WEBSERVER_OTA_DISABLED")');

// Ninguna receta suma un portal por fuera de la base o del master.
const recetas = [];
const recorrer = (dir) => {
  for (const n of readdirSync(dir)) {
    const p = join(dir, n);
    if (statSync(p).isDirectory()) { if (n !== 'comun' && !n.startsWith('.')) recorrer(p); }
    else if (n.endsWith('.yaml')) recetas.push(p.replace(/\\/g, '/'));
  }
};
recorrer('recipes');
recorrer('Nodos');
const permitidas = new Set(['recipes/packages/cp-node-base.yaml', 'recipes/master.yaml']);
for (const p of recetas) {
  if (permitidas.has(p)) continue;
  if (/^captive_portal:\s*$/m.test(leer(p))) fallas.push(`${p}: captive_portal fuera de la base, sin cerrar /update`);
}

if (fallas.length) {
  for (const f of fallas) console.error('FALLA  ' + f);
  process.exit(1);
}
console.log(`ota_web: ok (${recetas.length} recetas)`);
