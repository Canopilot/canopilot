**Español** · [English](PLANTILLAS-CICLO.en.md)

# Compartir un plan de cultivo

En Fases → Compartir ciclo, **Exportar ciclo** descarga el plan guardado en
`canopilot-ciclo.json`. Guardá primero cualquier cambio del editor.

**Importar ciclo** valida el archivo en el master y muestra fases, duraciones y
siguientes fases. Sólo **Confirmar reemplazo del plan** aplica el reemplazo.
Si hay un ciclo en curso, se cierra hoy y queda en Ciclos anteriores. El plan queda sin fechas, historial ni transición programada. Elegí después la
fecha de inicio. Las reglas que usan una fase impiden borrarla al importar.

El formato v1 lleva `formato: "canopilot-ciclo"`, `version: 1`, `phases`,
`advanced`, `automatic`, `gradient`, `co2` e `irrigation` opcional.
Conserva horarios, porcentaje del dimmer, objetivos y finales de rampas.
No lleva equipos, direcciones, salidas, fechas, historial, cebado ni caudales.

`co2` contiene listas de objetivos por fase, día y noche, una por ambiente de
CO₂, en el orden de los ambientes del master. La cantidad debe coincidir en
origen y destino: revisá ese orden antes de confirmar. No crea ambientes.

`irrigation` contiene `programs_by_phase` y `phase_programs` con el formato de
la API de programas. Reemplaza los programas por fase y conserva el programa
general y la calibración local. Un programa activo en ml exige que el destino
ya tenga caudal calibrado; de lo contrario se rechaza el archivo entero.
Sin `irrigation`, conserva el riego actual. El porcentaje del dimmer se guarda
como parte de la receta aunque el destino aún no tenga luces regulables.

API: `GET /cp/api/cycle/template` exporta;
`POST /cp/api/cycle/template/validate` valida sin cambiar la configuración;
`POST /cp/api/cycle/template` vuelve a validar y aplica.
Formato, versión, rangos, cadena o riego inválidos no cambian el plan.
