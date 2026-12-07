#!/usr/bin/env bash
# Compilado compartido de tools/test.sh, sim/build.sh y sim/recipes/run.sh. Se incluye con
# «source tools/lib/compilar.sh» desde la raíz del repo; no se ejecuta.
#   cp_cxx_elegir             CXX: el de $CXX; si no, C:\tools\mingw64 si existe; si no, el g++ del PATH. Deja CP_MINGW=1 o 0.
#   cp_compilar DIR FUENTE... compila a DIR sólo los objetos obsoletos, en paralelo. Usa CP_FLAGS.
#   cp_objeto DIR FUENTE      imprime la ruta del objeto de una fuente, para enlazar.
# CP_FLAGS (array) la fija quien llama; -MMD -MP los agrega la lib. Si cambian CXX o las flags,
# se borran los objetos de DIR (stamp en DIR/.stamp).

# En la PC del master, compilar con todos los núcleos lo dejaba sin contestar 1 min y el vigía lo
# mataba (2026-12-04). En prioridad Idle el shell y sus hijos (que la heredan) ceden CPU, disco y memoria.
if [ -r /proc/$$/winpid ]; then
  powershell.exe -NoProfile -Command "(Get-Process -Id $(cat /proc/$$/winpid)).PriorityClass = 'Idle'" 2>/dev/null || true
fi

cp_cxx_elegir() {
  if [ -z "${CXX:-}" ]; then
    if [ -f /c/tools/mingw64/bin/g++.exe ]; then CXX=/c/tools/mingw64/bin/g++.exe; else CXX="$(command -v g++ || echo g++)"; fi
  fi
  # Sólo con ruta: «g++» daría «.» y pondría el directorio actual en el PATH.
  # El binario de MinGW necesita las DLL de su runtime al lado del compilador.
  case "$CXX" in */*) PATH="$(dirname "$CXX"):$PATH"; export PATH ;; esac
  case "$("$CXX" -dumpmachine 2>/dev/null || true)" in
    *mingw*) CP_MINGW=1 ;;
    *) CP_MINGW=0 ;;
  esac
}

cp_objeto() { # dir fuente -> dir/test_test_x.o para test/test_x.cpp
  local o="$1/${2//\//_}"
  printf '%s\n' "${o%.cpp}.o"
}

# Dependencias de un .d, una por línea: sin el «objeto:» inicial ni los «\» de continuación.
# Las líneas «header:» que deja -MP llevan dos puntos al final.
cp_deps() {
  sed -e 's/\\$//' "$1" | tr '\n' ' ' | sed -e 's/^[^:]*://' | tr ' ' '\n' | sed -e 's/:$//' -e '/^$/d'
}

# Recompilar si falta el objeto, si el .cpp es más nuevo, o si un header de su .d es más nuevo o ya no existe.
cp_obsoleto() { # fuente objeto
  local s="$1" o="$2" d dep
  d="${o%.o}.d"
  [ -e "$o" ] || return 0
  [ "$s" -nt "$o" ] && return 0
  [ -e "$d" ] || return 0
  while IFS= read -r dep; do
    [ -e "$dep" ] || return 0
    [ "$dep" -nt "$o" ] && return 0
  done < <(cp_deps "$d")
  return 1
}

cp_compilar() { # dir fuente...
  local dir="$1" s o p fallos=0 N
  local -a pids=()
  shift
  local -a flags=("${CP_FLAGS[@]}" -MMD -MP)
  local stamp="$CXX ${flags[*]}"
  mkdir -p "$dir"
  # Si cambian el compilador o las flags, los objetos viejos no sirven: se borran todos.
  if [ "$(cat "$dir/.stamp" 2>/dev/null || true)" != "$stamp" ]; then
    rm -f "$dir"/*.o "$dir"/*.d
    printf '%s\n' "$stamp" > "$dir/.stamp"
  fi
  # CP_JOBS limita los hilos: en la PC que corre el master, compilar con todos los núcleos lo deja sin contestar.
  N="${CP_JOBS:-$(nproc 2>/dev/null || echo "${NUMBER_OF_PROCESSORS:-2}")}"
  for s in "$@"; do
    o="$(cp_objeto "$dir" "$s")"
    cp_obsoleto "$s" "$o" || continue
    # Se espera por PID: «wait -n» también puede volver por la sustitución de proceso de cp_obsoleto y dejar
    # una compilación corriendo mientras se enlaza.
    if [ "${#pids[@]}" -ge "$N" ]; then
      wait "${pids[0]}" || fallos=$((fallos + 1))
      pids=("${pids[@]:1}")
    fi
    ( rm -f "$o"; "$CXX" "${flags[@]}" -c "$s" -o "$o" ) &
    pids+=("$!")
  done
  for p in "${pids[@]}"; do
    wait "$p" || fallos=$((fallos + 1))
  done
  if [ "$fallos" -gt 0 ]; then
    echo "$0: fallaron $fallos compilaciones" >&2
    return 1
  fi
}
