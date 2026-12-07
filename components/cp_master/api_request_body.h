#pragma once

#include <cstddef>
#include <string>

namespace esphome::cp_master {

// HTTPD calls handleBody before handleRequest for non-empty POSTs.
inline std::string take_api_request_body(std::string &buffer, bool is_post, std::size_t content_length) {
  std::string body;
  if (is_post && content_length > 0) body.swap(buffer);
  buffer.clear();
  return body;
}

// CSRF: el navegador manda las credenciales Basic a cualquier sitio que postee al master. Un POST con
// Origin de otro host se rechaza; sin Origin (curl, scripts, navegadores sin CORS) pasa.
inline std::string origin_host_(const std::string &origin) {
  const auto scheme = origin.find("://");
  std::string host = scheme == std::string::npos ? origin : origin.substr(scheme + 3);
  const auto slash = host.find('/');
  if (slash != std::string::npos) host.resize(slash);
  return host;
}

inline std::string strip_default_port_(std::string host, bool https) {
  const std::string port = https ? ":443" : ":80";
  if (host.size() > port.size() && host.compare(host.size() - port.size(), port.size(), port) == 0)
    host.resize(host.size() - port.size());
  for (auto &c : host) c = static_cast<char>(c >= 'A' && c <= 'Z' ? c - 'A' + 'a' : c);
  return host;
}

inline bool api_origin_allowed(const std::string &origin, const std::string &host) {
  if (origin.empty()) return true;
  const bool https = origin.compare(0, 8, "https://") == 0;
  return strip_default_port_(origin_host_(origin), https) == strip_default_port_(host, https);
}

}  // namespace esphome::cp_master
