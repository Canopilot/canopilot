// Lector exclusivo del host: descriptor propio, tamaño fijo y sin candados del escritor/ticker.
#pragma once
#include <cstdio>
#include <cstdint>
#include <memory>
#include <sys/stat.h>
#include "datalog.h"
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif
#ifdef __linux__
#include <filesystem>
#include <sys/sysmacros.h>
#endif

namespace pc {
// Junto al lector: FileLog la usa y las pruebas lo copian sin el resto de pc_services.h (test/extract-audit.sh).
// true si `dir` está en una tarjeta MMC/SD (en una Pi, la misma donde arranca el sistema). El disco de un
// directorio es st_dev; /sys/dev/block/MAYOR:MENOR apunta a .../mmcblk0/mmcblk0p2 cuando es la tarjeta.
inline bool dir_on_mmc(const std::string &dir) {
#ifdef __linux__
  struct stat st{};
  if (dir.empty() || stat(dir.c_str(), &st) != 0) return false;
  const std::string link = "/sys/dev/block/" + std::to_string(major(st.st_dev)) + ":" + std::to_string(minor(st.st_dev));
  std::error_code ec;
  const std::string real = std::filesystem::canonical(link, ec).string();
  return !ec && real.find("/mmcblk") != std::string::npos;
#else
  (void)dir;
  return false;
#endif
}

inline bool read_csv_snapshot(const std::string &path, const cp::DataLog::ReadCallback &callback) {
  uint64_t remaining = 0;
#ifdef _WIN32
  // fopen del CRT no permite borrar/renombrar el archivo abierto. La lectura debe pinnear el
  // archivo original, incluso si retención/rotación reemplaza el nombre mientras se consulta.
  const HANDLE handle = CreateFileA(path.c_str(), GENERIC_READ,
      FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING,
      FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
  if (handle == INVALID_HANDLE_VALUE) return false;
  LARGE_INTEGER size;
  if (GetFileType(handle) != FILE_TYPE_DISK || !GetFileSizeEx(handle, &size) || size.QuadPart < 0) {
    CloseHandle(handle); return false;
  }
  remaining = static_cast<uint64_t>(size.QuadPart);
  std::unique_ptr<void, decltype(&CloseHandle)> file(handle, &CloseHandle);
#else
  FILE *opened = std::fopen(path.c_str(), "rb");
  if (!opened) return false;
  struct stat info{};
  if (fstat(fileno(opened), &info) != 0 || !S_ISREG(info.st_mode) || info.st_size < 0) {
    std::fclose(opened); return false;
  }
  remaining = static_cast<uint64_t>(info.st_size);
  struct CerrarArchivo { void operator()(FILE *f) const { std::fclose(f); } };
  std::unique_ptr<FILE, CerrarArchivo> file(opened);
#endif
  // Misma gramática que stream_csv_file, pero jamás persigue appends más allá del tamaño abierto.
  std::string line;
  bool quoted = false, oversized = false;
  char buffer[16384];
  while (remaining) {
    const size_t wanted = remaining < sizeof(buffer) ? static_cast<size_t>(remaining) : sizeof(buffer);
#ifdef _WIN32
    DWORD count = 0;
    if (!ReadFile(file.get(), buffer, static_cast<DWORD>(wanted), &count, nullptr) || count == 0) return false;
#else
    const size_t count = std::fread(buffer, 1, wanted, file.get());
    if (count == 0 || std::ferror(file.get())) return false;
#endif
    remaining -= count;
    for (size_t i = 0; i < count; ++i) {
      const char c = buffer[i];
      if (c == '\n' && (!quoted || oversized)) {
        if (!oversized) {
          if (!line.empty() && line.back() == '\r') line.pop_back();
          callback(line);
        }
        line.clear(); quoted = false; oversized = false;
      } else if (!oversized) {
        if (c == '"') quoted = !quoted;
        if (line.size() < cp::kCsvRecordMaxBytes) line.push_back(static_cast<char>(c));
        else { line.clear(); oversized = true; }
      }
    }
  }
  // Una cola sin newline puede ser un append en curso. No se interpreta ni se espera su cierre.
  return true;
}
}  // namespace pc
