// Hora civil del master. Quien guarda la hora la entrega al crearla; este módulo no la nombra.
export function crearReloj({ leerAncla, ahoraMs, parsear }) {
  const ahora = () => {
    const ancla = leerAncla();
    const t = ancla?.time || {};
    const m = parsear(t);
    const f = /^(\d{4})-(\d\d)-(\d\d) /.exec(t.local || '');
    if (!ancla || !m || !f) return null;
    const avance = Math.max(0, Math.floor((ahoraMs() - ancla.recibido) / 1000));
    return Date.UTC(Number(f[1]), Number(f[2]) - 1, Number(f[3])) + (Number(m[1]) * 3600 + Number(m[2]) * 60 + Number(m[3] || 0) + avance) * 1000;
  };
  // El día sale del instante ya avanzado. Si se lee el texto del ancla, pasado midnight «Hoy» queda en el día viejo.
  const fecha = () => {
    const ms = ahora();
    return ms === null ? null : new Date(ms).toISOString().slice(0, 10);
  };
  return { ahora, fecha };
}
