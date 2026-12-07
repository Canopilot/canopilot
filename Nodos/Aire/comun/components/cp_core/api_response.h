// Respuesta portable de la API, compartida por Master y servicios de consulta.
#pragma once
#include <string>

namespace cp {
struct ApiResponse {
  int status{200};
  std::string body;
  std::string content_type{"application/json"};
};
}  // namespace cp
