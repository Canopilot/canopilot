// Guardado atómico y durable de un archivo de estado (lo usan el almacén del master, main.cpp, y camaras.h).
// Escribe path.tmp, lo baja al disco y recién ahí lo renombra encima de path. Sin bajarlo, un corte de luz
// justo después del rename deja path con su tamaño nuevo y lleno de ceros: NTFS registra el rename en su
// journal pero no los datos (visto en una VM con Windows 11 cortándole la luz mientras guardaba views.json).
// Si algo falla, borra el temporal y path queda como estaba.
#pragma once
#include <cstdio>
#include <filesystem>
#include <string>
#include <system_error>
#ifdef _WIN32
#include <windows.h>
#else
#include <fcntl.h>
#include <unistd.h>
#endif

namespace archivo_atomico {

inline bool escribir(const std::filesystem::path &path, const std::string &data) {
  std::filesystem::path temporary = path;
  temporary += ".tmp";
#ifdef _WIN32
  // Win32 directo: el _commit del CRT queda oculto en MinGW con -std=c++17.
  const HANDLE h = CreateFileW(temporary.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
  bool written = h != INVALID_HANDLE_VALUE;
  for (size_t done = 0; written && done < data.size();) {
    DWORD chunk = 0;
    written = WriteFile(h, data.data() + done, static_cast<DWORD>(data.size() - done), &chunk, nullptr) != 0 && chunk > 0;
    done += chunk;
  }
  written = written && FlushFileBuffers(h) != 0;
  if (h != INVALID_HANDLE_VALUE && CloseHandle(h) == 0) written = false;
#else
  FILE *f = std::fopen(temporary.c_str(), "wb");
  bool written = f != nullptr && std::fwrite(data.data(), 1, data.size(), f) == data.size() && std::fflush(f) == 0 &&
                 fsync(fileno(f)) == 0;
  if (f != nullptr && std::fclose(f) != 0) written = false;
#endif
  bool replaced = false;
  if (written) {
#ifdef _WIN32
    replaced = MoveFileExW(temporary.c_str(), path.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    replaced = std::rename(temporary.c_str(), path.c_str()) == 0;
    // El rename vive en la carpeta: sin bajarla, tras un corte puede volver el archivo viejo (no uno roto).
    if (replaced) {
      const int dir = open(path.parent_path().empty() ? "." : path.parent_path().c_str(), O_RDONLY);
      if (dir >= 0) { fsync(dir); close(dir); }
    }
#endif
  }
  if (!replaced) {
    std::error_code ignored;
    std::filesystem::remove(temporary, ignored);
  }
  return replaced;
}

}  // namespace archivo_atomico
