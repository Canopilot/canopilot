const hashReasignar = (id) => "#dispositivos?reasignar=" + encodeURIComponent(id);

function hashAncla(...partes) { return "#" + partes.map((p) => encodeURIComponent(p)).join("/"); }

function hashSalida(key) { return "#dispositivos?salida=" + encodeURIComponent(key); }

function hashControl(sub, id) { return "#control/" + sub + "/" + encodeURIComponent(id); }

const lugarDe = (key) => key.slice(0, Math.max(key.lastIndexOf("/"), 0));
