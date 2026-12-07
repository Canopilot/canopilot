// Nombres visibles por clave: el historial y los enlaces siguen usando el literal original.
import assert from 'node:assert/strict';
import fs from 'node:fs';
import vm from 'node:vm';
import test from 'node:test';
import { fuenteGraficos } from '../fuente_graficos.mjs';
const context = vm.createContext({L: (es) => es, inicial: (s) => s.charAt(0).toUpperCase() + s.slice(1), nombreClave: (s) => s, nombreFabrica: (s) => s, variableDe: (s) => s.split('/').at(-1), lugarDe: (s) => s.split('/').slice(0, -1).join('/'), nombresPuntosGuardados: {}});
vm.runInContext(['estado-avisos', 'estado', 'estado-salidas', 'estado-ordenes', 'estado-tareas'].map((f) => fs.readFileSync('web/src/' + f + '.js', 'utf8')).join('\n'), context);
const outputs = [{key: 'CO₂/luz'}, {key: 'prefijo/antiguo/luz'}];
const devices = [{id: 'CO₂', label: 'Cuarto de floración', links: [{key: outputs[0].key, label: 'Lámparas 🌱'}]}, {id: 'otro', links: [{key: outputs[1].key}]}];
context.outputs = outputs; context.devices = devices;
const names = vm.runInContext('nombresSalidas(outputs, devices)', context);
assert.equal(names.get('CO₂/luz'), 'Lámparas 🌱');
assert.equal(outputs[0].key, 'CO₂/luz');
assert.equal(names.get('prefijo/antiguo/luz'), 'Luz');
console.log('rótulos web: nombres de salida y claves literales OK');

assert.equal(vm.runInContext('nombreEquipo({id: "CO₂", name: "mdns-anuncio"})', context), 'CO₂');
assert.equal(vm.runInContext('nombreEquipo({id: "CO₂", label: "Flores 🌱", name: "mdns-anuncio"})', context), 'Flores 🌱');
context.pairs = [{key: 'CO₂/luz'}, {key: 'otro/luz'}];
context.dupes = [{id:'CO₂', label:'Flores', links:[{key:'CO₂/luz', label:'Lámpara'}]}, {id:'otro', label:'Vegetativo', links:[{key:'otro/luz', label:'Lámpara'}]}];
assert.equal(vm.runInContext('nombresSalidas(pairs, dupes).get("CO₂/luz")', context), 'Lámpara (Flores)');
vm.runInContext('equiposRotulos = devices; nombresPuntosGuardados["CO₂"] = "Arriba"; slotsPuntosVisibles = {};', context);
assert.equal(vm.runInContext('nombrePunto("CO₂", ["CO₂"])', context), 'Arriba');
console.log('rótulos web: fallback, Unicode, repetidos y point-name OK');

context.other = [{id: 'a', links: [{key: 'a/rele', role: 'otro', label: 'Far Red'}]}, {id: 'b', links: [{key: 'b/rele', role: 'otro', label: 'Far Red'}]}];
context.otherOutputs = [{key: 'a/rele'}, {key: 'b/rele'}];
assert.equal(vm.runInContext('nombresSalidas(otherOutputs, other).get("a/rele")', context), 'Far Red');
console.log('Otro: títulos de salida sin entidad ni rol OK');
assert.equal(vm.runInContext('gruposDeSalidasOtro(otherOutputs, other).get("Far Red").length', context), 2);
vm.runInContext(['salidas', 'control'].map((f) => fs.readFileSync('web/src/' + f + '.js', 'utf8')).join('\n'), context);
assert.equal(vm.runInContext('nombresDeSalidasPorRol(otherOutputs, other).get("b/rele")', context), 'Far Red');
console.log('Otro: Control conserva títulos y agrupa miembros actuales OK');

const roleDevices = [{id: 'potencia', label: 'Flores', links: [
  {entity: 'switch/Salida 5', key: 'ajeno/canal5', role: 'deshumidificador', label: ''},
  {entity: 'switch/Salida 8', key: 'potencia/salida_8', role: 'ventilador', label: ''},
  {entity: 'switch/Salida 12', key: 'potencia/salida_12', role: 'ventilador', label: ''},
  {entity: 'switch/Salida 6', key: 'potencia/salida_6', role: 'aire', label: '  Aire del fondo 🌱  '},
  {entity: 'switch/Relé libre', key: 'potencia/salida_7', role: '', label: ''},
  {entity: 'switch/Salida 9', key: 'potencia/salida_9', role: 'otro', label: 'Far red'}
]}];
const roleOutputs = roleDevices[0].links.map(({key}) => ({key}));
const originalRoles = JSON.stringify(roleDevices), originalOutputs = JSON.stringify(roleOutputs);
context.roleDevices = roleDevices; context.roleOutputs = roleOutputs;
const expectedRoles = ['Deshumidificador', 'Ventilador · Salida 8', 'Ventilador · Salida 12', 'Aire del fondo 🌱', 'Relé libre', 'Far red'];
test('salidas: label > rol > entidad, sin cambiar enlaces ni claves', () => {
  const actual = vm.runInContext('nombresSalidas(roleOutputs, roleDevices)', context);
  assert.deepEqual(roleOutputs.map(({key}) => actual.get(key)), expectedRoles);
  assert.equal(JSON.stringify(roleDevices), originalRoles);
  assert.equal(JSON.stringify(roleOutputs), originalOutputs);
});
test('Control y Reglas comparten los nombres y la desambiguación de Estado', () => {
  const actual = vm.runInContext('nombresDeSalidasPorRol(roleOutputs, roleDevices)', context);
  assert.deepEqual(roleOutputs.map(({key}) => actual.get(key)), expectedRoles);
  const fans = vm.runInContext('salidasDeRoles({outputs: roleOutputs}, roleDevices)(["ventilador"])', context);
  assert.deepEqual(Array.from(fans, ({nombre}) => nombre), expectedRoles.slice(1, 3));
});
test('un label no obliga a numerar otra salida con el mismo rol', () => {
  context.namedFan = [{id: 'p', links: [
    {key: 'p/a', entity: 'switch/Salida 1', role: 'ventilador', label: 'Ventilador del techo'},
    {key: 'p/b', entity: 'switch/Salida 2', role: 'ventilador'}]}];
  assert.equal(vm.runInContext('nombresSalidas([{key:"p/a"}, {key:"p/b"}], namedFan).get("p/b")', context), 'Ventilador');
});
test('mismo rol y canal en dos equipos conserva una distinción estable', () => {
  context.sameChannels = ['a', 'b'].map((id) => ({id, links: [{key: id + '/rele', entity: 'switch/Salida 12', role: 'ventilador'}]}));
  const actual = vm.runInContext('nombresSalidas([{key:"a/rele"}, {key:"b/rele"}], sameChannels)', context);
  assert.equal(actual.get('a/rele'), 'Ventilador · Salida 12 (a)');
  assert.equal(actual.get('b/rele'), 'Ventilador · Salida 12 (b)');
});
context.RULE = new Proxy({}, {get: () => () => null});
vm.runInContext(fs.readFileSync('web/src/reglas.js', 'utf8'), context);
test('frases de reglas resuelven el rol con la clave literal', () => {
  vm.runInContext('equiposRotulos = roleDevices; CTX = {salidas: roleOutputs.map(o => o.key)}', context);
  assert.equal(vm.runInContext('nombreHumanoSalida("ajeno/canal5")', context), 'Deshumidificador');
  assert.equal(vm.runInContext('nombreHumanoSalida("potencia/salida_12")', context), 'Ventilador · Salida 12');
});
test('el nombre escrito conserva paréntesis que contienen la clave', () => {
  context.literalLabel = [{id: 'p', links: [{key: 'p/out', entity: 'switch/Salida 5', role: 'aire', label: 'Frío (p/out)'}]}];
  vm.runInContext('equiposRotulos = literalLabel; CTX = {salidas: ["p/out"]}', context);
  assert.equal(vm.runInContext('nombreHumanoSalida("p/out")', context), 'Frío (p/out)');
});
context.window = {addEventListener() {}};
// La fábrica desestructura los servicios al crearse: estos van antes de crearGraficos.
Object.assign(context, {p2: (n) => String(n).padStart(2, '0'), causa: () => '', segs: (s) => s, IDIOMA: 'es'});
// graficos.mjs es módulo: se evalúa la fábrica en el mismo contexto y sus servicios salen de los globales del contexto.
vm.runInContext(fuenteGraficos() +
  '\nglobalThis.__g = crearGraficos(__servicios);', Object.assign(context, {__servicios: new Proxy({}, {get: (_, k) => vm.runInContext(`typeof ${String(k)} === "undefined" ? undefined : ${String(k)}`, context)})}));
test('historial de una salida fuera del estado actual usa el enlace vigente', () => {
  vm.runInContext('equiposRotulos = roleDevices', context);
  const lanes = vm.runInContext('__g.utilidades.carrilesDe([[100, "ajeno/canal5", "on", "", "command"], [110, "potencia/salida_12", "off", "", "command"]], [], [], {from: 90, to: 120, hours: 6}, 0)', context);
  assert.deepEqual(Array.from(lanes, ([nombre]) => nombre), ['Deshumidificador (orden enviada)', 'Ventilador · Salida 12 (orden enviada)']);
});

test('Estado, selectores y Gráficos comparten los rótulos de equipo y virtual', () => {
  vm.runInContext(`nombresPuntosVisibles = {
    "clima-co2/clima": "Clima CO2", "max-canopy": "Máximo canopy"
  }; __g.sesion.meta = [{key:"clima-co2/clima/temp", point:"clima-co2/clima", label:"Temperatura del canopy"}];`, context);
  assert.equal(vm.runInContext('nombrePunto("clima-co2/clima", ["clima-co2/clima"])', context), 'Clima CO2');
  assert.equal(vm.runInContext('nombrePunto("max-canopy", ["max-canopy"])', context), 'Máximo canopy');
  assert.equal(vm.runInContext('__g.utilidades.nombreChip("clima-co2/clima", ["clima-co2/clima"])', context), 'Clima CO2');
  assert.equal(vm.runInContext('__g.utilidades.nombreChip("max-canopy", ["max-canopy"])', context), 'Máximo canopy');
});

test('las mediciones de terceros tienen nombre aunque su clave sea arbitraria', () => {
  context.terceros = [{id: 'tasmota', driver: 'tasmota', links: [
    {entity: 'SHT3X.Temperature', key: 'tasmota/t'},
    {entity: 'SHT3X.Humidity', key: 'tasmota/h', label: 'HR del cuarto'}
  ]}, {id: 'shelly', driver: 'shelly', links: [
    {entity: 'switch:0/apower', key: 'shelly/consumo'},
    {entity: 'switch:0/energy', key: 'shelly/energía'}
  ]}];
  assert.equal(vm.runInContext('nombreMedicion("tasmota/t", terceros)', context), 'Temperatura');
  assert.equal(vm.runInContext('nombreMedicion("tasmota/h", terceros)', context), 'HR del cuarto');
  assert.equal(vm.runInContext('nombreMedicion("shelly/consumo", terceros)', context), 'Potencia');
  assert.equal(vm.runInContext('nombreMedicion("shelly/energía", terceros)', context), 'Energía');
});

test('el arranque distingue una lectura que se perdió de la primera', () => {
  Object.assign(context, {h: (tag, attrs, ...text) => ({tag, attrs, text}), segs: (n) => n, hace: (n) => "hace " + n + " s",
    hashAncla: (...path) => path.join('/'), conUnidad: (n) => n + ' °C'});
  context.clima = [{id: 'clima', status: 'confirmed', kind: 'clima', silent: true, last_seen_age_s: 600, links: [{entity: 'sensor/T', key: 'clima/temp'}]}];
  context.estado = {room: 'cuarto', devices: {silent: ['clima']}, sensors: [{key: 'clima/temp', value: null, last_value: 23, last_value_age_s: 600}]};
  const paso = () => vm.runInContext('pasoArranque(estado, clima, [], () => false)', context);
  assert.match(paso()[1], /sin contacto/i);
  assert.match(paso()[2], /hace 600 s.*23 °C/);
  context.estado = {...context.estado, devices: {silent: []}, sensors: []};
  context.clima[0].silent = false;
  assert.match(paso()[1], /primera lectura/i);
});
