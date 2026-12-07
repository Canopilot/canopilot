// ESLint mínimo para web/src y para el programa que tools/build_web.mjs concatena en el orden
// de web/src/ORDEN.txt. Cada archivo comparte globals con los otros, así que sobre un archivo
// suelto no-undef y no-unused-vars van apagados: un nombre definido en otra pantalla sería un
// falso positivo. Las dos reglas corren sobre el programa entero (los .js y los scripts inline)
// en tools/nombres_js.mjs. El resto, por archivo, es eslint:recommended.
import js from '@eslint/js';
import globals from 'globals';

// Nombres del navegador que el programa usa de verdad. El valor lo da globals.browser.
// tools/nombres_js.mjs rechaza una clave que no esté ahí, y también una que el programa no usa.
export const NOMBRES_EXTERNOS_WEB = [
  'AbortController',
  'Blob',
  'CSS',
  'Element',
  'Event',
  'FormData',
  'MutationObserver',
  'Node',
  'ResizeObserver',
  'TextEncoder',
  'URL',
  'URLSearchParams',
  'addEventListener',
  'clearInterval',
  'clearTimeout',
  'document',
  'fetch',
  'getComputedStyle',
  'history',
  'innerHeight',
  'innerWidth',
  'localStorage',
  'location',
  'matchMedia',
  'navigator',
  'performance',
  'queueMicrotask',
  'requestAnimationFrame',
  'scrollTo',
  'scrollX',
  'scrollY',
  'setInterval',
  'setTimeout',
  'window',
];

export function configProgramaWeb(otrasPantallas = {}) {
  const externos = {};
  for (const nombre of NOMBRES_EXTERNOS_WEB) {
    if (Object.hasOwn(globals.browser, nombre)) externos[nombre] = globals.browser[nombre];
  }
  return {
    languageOptions: {
      ecmaVersion: 2022,
      sourceType: 'script',
      globals: { ...externos, ...otrasPantallas },
    },
    rules: {
      'no-undef': 'error',
      // El default de la regla: un parámetro anterior al último que se usa no es un error,
      // porque el callback necesita ese lugar. Una declaración que nadie lee sí lo es.
      'no-unused-vars': 'error',
    },
  };
}

export default [
  js.configs.recommended,
  {
    files: ['web/src/**/*.mjs'],
    languageOptions: {
      ecmaVersion: 2022,
      sourceType: 'module',
      globals: globals.browser,
    },
  },
  {
    files: ['web/src/**/*.js'],
    languageOptions: {
      ecmaVersion: 2022,
      sourceType: 'script',
      globals: globals.browser,
    },
    rules: {
      'no-undef': 'off',
      'no-unused-vars': 'off',
    },
  },
  {
    // El master falso de la muestra (tools/sitio.mjs los pone uno detrás del otro en master.html).
    files: ['sitio/simu/**/*.js'],
    languageOptions: {
      ecmaVersion: 2023,
      sourceType: 'script',
      globals: { ...globals.browser, GRABADO: 'readonly', module: 'readonly' },
    },
  },
  { files: ['sitio/simu/master.js'], languageOptions: { globals: { Cuarto: 'readonly' } } },
  {
    // Excepción de archivo (error real encontrado en h3, no se arregla acá):
    // graficos.js:486 tiene un catch vacío a propósito, porque setPointerCapture puede
    // lanzar si el puntero ya no existe. Sólo se permite el catch vacío en ese archivo.
    files: ['web/src/graficos.js'],
    rules: {
      'no-empty': ['error', { allowEmptyCatch: true }],
    },
  },
];
