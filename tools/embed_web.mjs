// Comprime web/index.html con gzip y lo deja como header C++ en components/cp_master/web_index_gz.h.
// También embebe los assets públicos PWA en web_pwa_gz.h, compartido con el master PC.
// Uso: node tools/embed_web.mjs [--pwa-only] [--check]
//      --pwa-only  no toca el header del index.
//      --check     no escribe: descomprime cada embebido y lo compara con su fuente. Sale 1 si no coincide.
import { existsSync, readFileSync, writeFileSync } from 'node:fs';
import { dirname, join } from 'node:path';
import { fileURLToPath } from 'node:url';
import { constants, gunzipSync, gzipSync } from 'node:zlib';

const root = join(dirname(fileURLToPath(import.meta.url)), '..');
const source = join(root, 'web', 'index.html');
const target = join(root, 'components', 'cp_master', 'web_index_gz.h');
const pwaTarget = join(root, 'components', 'cp_master', 'web_pwa_gz.h');

const conocidos = new Set(['--check', '--pwa-only']);
const raros = process.argv.slice(2).filter((a) => !conocidos.has(a));
if (raros.length) {
  console.error(`embed_web: opción desconocida: ${raros.join(', ')}`);
  process.exit(2);
}
const check = process.argv.includes('--check');
const pwaOnly = process.argv.includes('--pwa-only');

// gzip con header canónico: mtime 0 y byte de OS fijo (3 = Unix). Node escribe el OS de la plataforma
// donde se compiló zlib (Windows escribe 10), así que sin esto el .h cambia según el sistema.
function gzipCanonico(buf) {
  const gz = gzipSync(buf, { level: constants.Z_BEST_COMPRESSION });
  gz.writeUInt32LE(0, 4); // MTIME
  gz[9] = 3; // OS: Unix
  if (!gunzipSync(gz).equals(buf)) {
    console.error('embed_web: el gzip canónico no reproduce la fuente');
    process.exit(2);
  }
  return gz;
}

function filas(gz) {
  const rows = [];
  for (let i = 0; i < gz.length; i += 20)
    rows.push('    ' + [...gz.subarray(i, i + 20)].join(', ') + ',');
  return rows.join('\n');
}

function headerIndex(gz) {
  return `// Generado por tools/embed_web.mjs desde web/index.html. No editar a mano.
#pragma once
#include <cstdint>

namespace esphome::cp_master {

constexpr uint8_t CP_WEB_INDEX_GZ[${gz.length}] = {
${filas(gz)}
};

}  // namespace esphome::cp_master
`;
}

const assets = [
  ['manifest.webmanifest', 'application/manifest+json'],
  ['icono-192.png', 'image/png'],
  ['icono-512.png', 'image/png'],
  ['icono-180.png', 'image/png'],
  ['icono.svg', 'image/svg+xml'],
];

function nombreArray(file) {
  return 'CP_WEB_' + file.toUpperCase().replace(/[^A-Z0-9]/g, '_') + '_GZ';
}

function headerPwa(partes) {
  const arrays = partes.map((p) =>
    `constexpr uint8_t ${p.name}[${p.gz.length}] = {\n${filas(p.gz)}\n};`);
  const entries = partes.map((p) =>
    `    {"/cp/${p.file}", "${p.type}", ${p.name}, sizeof(${p.name})},`);
  return `// Generado por tools/embed_web.mjs desde web/manifest.webmanifest e icono-*.png. No editar a mano.
#pragma once
#include <cstddef>
#include <cstdint>

namespace esphome::cp_master {

${arrays.join('\n\n')}

struct CpWebAsset {
  const char *path;
  const char *content_type;
  const uint8_t *data;
  size_t size;
};

constexpr CpWebAsset CP_WEB_PWA_ASSETS[] = {
${entries.join('\n')}
};

}  // namespace esphome::cp_master
`;
}

function extraer(texto, nombre) {
  const re = new RegExp(`constexpr uint8_t ${nombre}\\[(\\d+)\\]\\s*=\\s*\\{([\\s\\S]*?)\\};`);
  const m = texto.match(re);
  if (!m) return { error: `${nombre} no está` };
  const nums = m[2].split(',').map((s) => s.trim()).filter((s) => s.length > 0);
  if (nums.some((s) => !/^\d+$/.test(s))) return { error: `${nombre} tiene un byte que no es número` };
  const values = nums.map((s) => Number(s));
  if (values.length !== Number(m[1]))
    return { error: `${nombre} declara ${m[1]} bytes y tiene ${values.length}` };
  if (values.some((n) => n > 255)) return { error: `${nombre} tiene un byte fuera de rango` };
  return { bytes: Buffer.from(values) };
}

function canonico(gz) {
  return gz.length >= 10 && gz[0] === 0x1f && gz[1] === 0x8b &&
    gz[4] === 0 && gz[5] === 0 && gz[6] === 0 && gz[7] === 0 && gz[9] === 3;
}

// Compara el gzip embebido, ya descomprimido, con la fuente. No mira el texto del header:
// el flujo deflate puede variar entre versiones de zlib y el contrato es el contenido.
function revisar(etiqueta, texto, nombre, fuente, fuenteNombre) {
  const got = extraer(texto, nombre);
  if (got.error) return { rc: 2, msg: `${etiqueta}: ${got.error}` };
  if (!canonico(got.bytes))
    return { rc: 1, msg: `${etiqueta}: ${nombre} no tiene gzip canónico (magic, mtime 0, OS 3)` };
  let plano;
  try {
    plano = gunzipSync(got.bytes);
  } catch {
    return { rc: 1, msg: `${etiqueta}: ${nombre} no se puede descomprimir` };
  }
  if (!plano.equals(fuente)) {
    return {
      rc: 1,
      msg: `${etiqueta}: el contenido descomprimido no coincide con ${fuenteNombre} (${plano.length} B embebidos, ${fuente.length} B fuente)`,
    };
  }
  return { rc: 0, gz: got.bytes.length, plano: plano.length };
}

function leerHeader(ruta, etiqueta) {
  if (!existsSync(ruta)) {
    console.error(`${etiqueta} no existe: correr node tools/embed_web.mjs${pwaOnly ? ' --pwa-only' : ''}`);
    return null;
  }
  return readFileSync(ruta, 'utf8');
}

let rc = 0;
function peor(n) { if (n > rc) rc = n; }

if (!pwaOnly) {
  const html = readFileSync(source);
  if (check) {
    const texto = leerHeader(target, 'components/cp_master/web_index_gz.h');
    if (texto === null) {
      peor(1);
    } else {
      const r = revisar('components/cp_master/web_index_gz.h', texto, 'CP_WEB_INDEX_GZ', html, 'web/index.html');
      if (r.rc !== 0) {
        console.error(`${r.msg}: correr node tools/embed_web.mjs`);
        peor(r.rc);
      } else {
        console.log(`web_index_gz.h al día (${r.plano} B, gzip ${r.gz} B)`);
      }
    }
  } else {
    const gz = gzipCanonico(html);
    writeFileSync(target, headerIndex(gz));
    console.log(`web: ${html.length} B -> gzip ${gz.length} B (${(gz.length / 1024).toFixed(1)} KB)`);
  }
}

const partes = assets.map(([file, type]) => {
  const bytes = readFileSync(join(root, 'web', file));
  return { file, type, bytes, name: nombreArray(file), gz: check ? null : gzipCanonico(bytes) };
});

if (check) {
  const texto = leerHeader(pwaTarget, 'components/cp_master/web_pwa_gz.h');
  if (texto === null) {
    peor(1);
  } else {
    let mal = 0;
    for (const p of partes) {
      const r = revisar('components/cp_master/web_pwa_gz.h', texto, p.name, p.bytes, `web/${p.file}`);
      if (r.rc !== 0) {
        console.error(`${r.msg}: correr node tools/embed_web.mjs`);
        peor(r.rc);
        mal += 1;
      }
    }
    if (mal === 0) console.log(`web_pwa_gz.h al día (${partes.length} assets)`);
  }
  process.exit(rc);
}

for (const p of partes)
  console.log(`${p.file}: ${p.bytes.length} B -> gzip ${p.gz.length} B`);
writeFileSync(pwaTarget, headerPwa(partes));
if (pwaOnly) process.exit(0);
