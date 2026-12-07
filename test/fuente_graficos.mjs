// Fuente de Gráficos como la arma el build: graficos-*.mjs y graficos.mjs concatenados en el orden de
// web/src/ORDEN.txt, sin `export`. Los tests que evalúan Gráficos fuera del navegador la cargan de acá.
import { readFileSync } from 'node:fs';

const src = new URL('../web/src/', import.meta.url);

export function fuenteGraficos() {
  const orden = readFileSync(new URL('ORDEN.txt', src), 'utf8').split(/\r?\n/).map((l) => l.trim());
  const archivos = orden.filter((f) => /^graficos(-[a-z]+)?\.mjs$/.test(f));
  if (!archivos.includes('graficos.mjs')) throw new Error('ORDEN.txt no lista graficos.mjs');
  return archivos.map((f) => readFileSync(new URL(f, src), 'utf8').replace(/^export (?=(async )?function )/gm, '')).join('\n');
}

// Módulo ES con crearGraficos exportado, para `import()`.
export async function importarGraficos() {
  const codigo = fuenteGraficos() + '\nexport { crearGraficos };\n';
  return import('data:text/javascript;charset=utf-8,' + encodeURIComponent(codigo));
}
