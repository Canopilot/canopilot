// Las líneas de diagnóstico que el master de PC escribe a stdout (el arranque lo deja en master.log) llevan la hora
// local de la PC por delante: sin ella, una línea suelta no dice cuándo pasó.
#pragma once
#include <cstdio>
#include <ctime>
#include <string>

namespace pc {

// «AAAA-MM-DD HH:MM:SS» en la hora local de la PC. Es la del reloj del sistema, no la del master: el master puede
// estar sin hora o acelerado, y la línea tiene que decir cuándo pasó de verdad.
inline std::string hora_local(std::time_t t = std::time(nullptr)) {
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &t);
#else
  localtime_r(&t, &local);
#endif
  char text[24];
  std::strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &local);
  return text;
}

// Una línea de log a stdout, con la hora por delante.
inline void log_stdout(const std::string &linea) { std::printf("%s %s\n", hora_local().c_str(), linea.c_str()); }

}  // namespace pc
