// Parche para el MinGW de esta PC (GCC 16.1, winpthreads): su libstdc++ se compiló sin _GLIBCXX_ATOMIC_WORD_BUILTINS,
// así que cada cuenta de referencias de un shared_ptr pasa por UN mutex global de winpthreads
// (__gnu_cxx::__exchange_and_add con "atomic_mutex"). Ese mutex se colgaba una de cada ~17 corridas del arnés,
// con el host entero esperándolo. Acá se define la misma función con una operación atómica de verdad: el
// enlazador toma ésta y no arrastra la de libstdc++.a. Se incluye una vez por ejecutable, sólo en MinGW.
// Si libstdc++ ya la trae atómica en su cabecera, no hace falta: GCC 16 lo marca con _GLIBCXX_ATOMIC_WORD_BUILTINS
// y GCC 15 (el MinGW de GitHub Actions) con _GLIBCXX_ATOMIC_BUILTINS. Definirla otra vez no compila.
#pragma once
#include <bits/c++config.h>
#if defined(__MINGW32__) && !defined(_GLIBCXX_ATOMIC_WORD_BUILTINS) && !defined(_GLIBCXX_ATOMIC_BUILTINS)
namespace __gnu_cxx {
_Atomic_word __exchange_and_add(volatile _Atomic_word *mem, int val) noexcept {
  return __atomic_fetch_add(mem, val, __ATOMIC_ACQ_REL);
}
void __atomic_add(volatile _Atomic_word *mem, int val) noexcept { __atomic_fetch_add(mem, val, __ATOMIC_ACQ_REL); }
}  // namespace __gnu_cxx
#endif
