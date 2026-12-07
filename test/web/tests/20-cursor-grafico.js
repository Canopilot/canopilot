// El cursor del gráfico toma el balde que contiene el instante, no el más cercano.
await test("gráfico: a las 12:03 el cursor muestra el balde de las 12:00", async () => {
  const bucket = 300;
  const t1200 = Date.parse("2026-11-18T15:00:00Z") / 1000;
  const t1205 = t1200 + bucket;
  const samples = [[t1200, 1], [t1205, 2]];
  const aLas1203 = graficosApp.utilidades.muestraEn(samples, t1200 + 180, bucket);
  assert(aLas1203 && aLas1203[0] === t1200 && aLas1203[1] === 1, "12:03 dio " + JSON.stringify(aLas1203));
  const justo = graficosApp.utilidades.muestraEn(samples, t1205, bucket);
  assert(justo && justo[0] === t1205, "el inicio del balde siguiente dio " + JSON.stringify(justo));
  assert(graficosApp.utilidades.muestraEn(samples, t1200 - 1, bucket) === null, "antes del primer balde no tiene que prestar el vecino");
});
