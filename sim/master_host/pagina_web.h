// La página del master de PC: web/index.html del disco, releída sólo cuando cambia, con ETag. Si el disco trae lo
// mismo que el gzip embebido (el del ESP32), al navegador que lo acepta le va ese: 1.3 MB pasan a ser 0.4.
// No comprime por su cuenta (no hay zlib en el build de Windows): con otro archivo en el disco manda el HTML plano.
#pragma once
#include <array>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <utility>

namespace pc {

// CRC-32 de gzip (RFC 1952). El trailer del gzip embebido trae el de su contenido: alcanza para saber si es el
// mismo archivo que el del disco sin descomprimirlo.
inline uint32_t crc32_gzip(const std::string &datos) {
  static const std::array<uint32_t, 256> tabla = [] {
    std::array<uint32_t, 256> t{};
    for (uint32_t i = 0; i < 256; i++) {
      uint32_t c = i;
      for (int k = 0; k < 8; k++)
        c = (c & 1U) ? 0xEDB88320U ^ (c >> 1) : c >> 1;
      t[i] = c;
    }
    return t;
  }();
  uint32_t c = 0xFFFFFFFFU;
  for (const char b : datos)
    c = tabla[(c ^ static_cast<uint8_t>(b)) & 0xFFU] ^ (c >> 8);
  return c ^ 0xFFFFFFFFU;
}

inline bool gzip_contiene(const uint8_t *gz, size_t n, uint32_t crc, size_t largo) {
  if (gz == nullptr || n < 18)
    return false;
  const auto le32 = [](const uint8_t *p) {
    return static_cast<uint32_t>(p[0]) | static_cast<uint32_t>(p[1]) << 8 | static_cast<uint32_t>(p[2]) << 16 |
           static_cast<uint32_t>(p[3]) << 24;
  };
  return le32(gz + n - 8) == crc && le32(gz + n - 4) == static_cast<uint32_t>(largo);
}

// Accept-Encoding con gzip y sin «q=0».
inline bool acepta_gzip(const std::string &accept) {
  std::stringstream partes(accept);
  std::string parte;
  while (std::getline(partes, parte, ',')) {
    std::string limpia;
    for (const char c : parte)
      if (c != ' ' && c != '\t')
        limpia += c;
    if (limpia == "gzip" || (limpia.rfind("gzip;q=", 0) == 0 && limpia.find_first_of("123456789") != std::string::npos))
      return true;
  }
  return false;
}

// If-None-Match trae una lista de ETag, o «*».
inline bool etag_coincide(const std::string &if_none_match, const std::string &etag) {
  std::stringstream partes(if_none_match);
  std::string parte;
  while (std::getline(partes, parte, ',')) {
    const size_t a = parte.find_first_not_of(" \t");
    const size_t b = parte.find_last_not_of(" \t");
    if (a == std::string::npos)
      continue;
    const std::string v = parte.substr(a, b - a + 1);
    if (v == "*" || v == etag)
      return true;
  }
  return false;
}

struct Pagina {
  std::string html;
  std::string etag;
  bool embebida{false};  // el disco trae lo mismo que el gzip embebido
};

class PaginaWeb {
 public:
  PaginaWeb(std::string ruta, const uint8_t *gz, size_t gz_n) : ruta_(std::move(ruta)), gz_(gz), gz_n_(gz_n) {}

  std::shared_ptr<const Pagina> leer() {
    std::error_code e1, e2;
    const auto ruta = std::filesystem::u8path(this->ruta_);
    const auto mtime = std::filesystem::last_write_time(ruta, e1);
    const auto largo = std::filesystem::file_size(ruta, e2);
    std::lock_guard<std::mutex> lock(this->mutex_);
    if (!e1 && !e2 && this->pagina_ && mtime == this->mtime_ && largo == this->largo_)
      return this->pagina_;
    auto p = std::make_shared<Pagina>();
    std::ifstream f(ruta, std::ios::binary);
    std::stringstream ss;
    ss << f.rdbuf();
    p->html = ss.str();
    const uint32_t crc = crc32_gzip(p->html);
    p->embebida = gzip_contiene(this->gz_, this->gz_n_, crc, p->html.size());
    char etag[48];
    std::snprintf(etag, sizeof(etag), "W/\"%08lx-%zu\"", static_cast<unsigned long>(crc), p->html.size());
    p->etag = etag;
    // Sin fecha o con el largo distinto del leído (lo estaban escribiendo), no queda en memoria: el próximo pedido relee.
    if (!e1 && !e2 && f && p->html.size() == largo) {
      this->pagina_ = p;
      this->mtime_ = mtime;
      this->largo_ = largo;
    } else {
      this->pagina_.reset();
    }
    return p;
  }

 private:
  std::string ruta_;
  const uint8_t *gz_;
  size_t gz_n_;
  std::mutex mutex_;
  std::shared_ptr<const Pagina> pagina_;
  std::filesystem::file_time_type mtime_{};
  uintmax_t largo_{0};
};

}  // namespace pc
