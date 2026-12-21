// Lo que el master en la PC hace distinto del ESP32 (ARQUITECTURA §4): datos en un directorio en vez de
// la SD, Telegram por curl.exe (cpp-httplib no tiene TLS sin OpenSSL), hora para los nodos por UDP/123 y
// descubrimiento por mDNS con preguntas "legacy unicast". Se incluye después de httplib.h (winsock).
#pragma once
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include <sys/stat.h>

#include "datalog.h"
#include "master.h"
#include "mdns_packet.h"
#include "sntp_packet.h"

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#else
#include <arpa/inet.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netdb.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <unistd.h>
#endif
#ifdef __linux__
#include <sys/timex.h>
#endif

#include "history_reader.h"

namespace pc {

// ---- Linux: microSD y reloj --------------------------------------------------------------------------

// true cuando el kernel da el reloj por sincronizado (NTP de systemd-timesyncd, chrony...). Es lo que lee
// timedatectl; consultar no pide permisos. Una Pi sin pila arranca con la hora vieja de fake-hwclock: hasta
// sincronizar, el master no la toma por buena ni se la pasa a los nodos.
inline bool system_clock_synced() {
#ifdef __linux__
  struct timex t{};
  return ntp_adjtime(&t) != TIME_ERROR;
#else
  return true;
#endif
}

// ---- datos: un CSV por día en `dir`, como la SD del ESP32 --------------------------------------------

struct FileLog : cp::DataLog {
  std::string dir;           // vacío = sin datos en disco (el simulador)
  std::string room{cp::kFactoryRoomId};
  std::deque<std::string> lines;  // lo último, para /sim/log; acotado porque el master corre meses
  static constexpr size_t kKeep = 500;
  std::atomic<bool> write_failed{false};  // latcheado hasta reiniciar: no se oculta pérdida de historia
  std::string prepared_path;  // el archivo diario se revisa una sola vez por apertura/reinicio
  // Revisa el CSV de ese día antes de arrancar los hilos (relee el archivo entero para cerrar una fila cortada):
  // así la primera escritura del tick no lo hace con el mutex tomado.
  void prepare_day(int32_t day) {
    if (this->dir.empty() || this->write_failed) return;
    const std::string path = cp::daily_file_name(day, this->dir);
    if (!cp::prepare_csv_append(path)) { this->write_failed = true; return; }
    this->prepared_path = path;
  }
  // Log de eventos (estado, evento, acción) en <dir>/log/master.log; al llegar al tope rota a .1..N.
  static constexpr std::uintmax_t kMasterLogMaxBytes = 10 * 1024 * 1024;
  static constexpr int kMasterLogBackups = 3;
  bool master_log_failed{false};  // latcheado: el error se avisa una vez a stdout
  void set_room(const std::string &value) override { this->room = value; }
  bool read_day(int32_t day, const ReadCallback &callback) override {
    // dir es configuración inmutable tras arrancar; no lee room, flags ni cachés del escritor.
    return !this->dir.empty() && pc::read_csv_snapshot(cp::daily_file_name(day, this->dir), callback);
  }

  // Rota base -> base.1 -> ... -> base.N, descartando el más viejo. rename no reemplaza en Windows: se borra antes.
  bool rotate_master_log(const std::string &base) {
    for (int i = kMasterLogBackups; i >= 1; --i) {
      const std::string from = i == 1 ? base : base + "." + std::to_string(i - 1);
      const std::string to = base + "." + std::to_string(i);
      std::remove(to.c_str());
      std::error_code ec;
      if (std::filesystem::exists(from, ec) && std::rename(from.c_str(), to.c_str()) != 0) return false;
    }
    return true;
  }
  void append_master_log(const std::string &line) {
    if (this->master_log_failed) return;
    const std::string logdir = this->dir + "/log";
    const std::string base = logdir + "/master.log";
    std::error_code ec;
    std::filesystem::create_directory(logdir, ec);  // sólo log/: si dir no existe, no lo creamos (ready() sigue en falso)
    std::uintmax_t size = std::filesystem::file_size(base, ec);
    if (ec) size = 0;
    bool ok = true;
    if (size > 0 && size + line.size() + 1 > kMasterLogMaxBytes) ok = this->rotate_master_log(base);
    if (ok) {
      if (FILE *f = std::fopen(base.c_str(), "ab")) {
        ok = std::fprintf(f, "%s\n", line.c_str()) >= 0;
        ok = std::fclose(f) == 0 && ok;
      } else {
        ok = false;
      }
    }
    if (!ok) {
      this->master_log_failed = true;
      std::printf("[error] no se pudo escribir %s; el log de eventos queda cortado hasta reiniciar\n", base.c_str());
      std::fflush(stdout);
    }
  }

  void append(const cp::LogRecord &record) override {
    const std::string line = cp::csv_line(record, this->room);
    this->remember(record, line);
    if (!this->dir.empty()) this->write_line(record.kind, cp::record_file_name(record, this->dir), line);
  }
  void remember(const cp::LogRecord &record, const std::string &line) {
    if (record.kind == cp::LogKind::SENSOR) return;
    if (this->dir.empty()) {  // simulador sin --data: stdout, como antes
      std::printf("[log] %s\n", line.c_str());
      std::fflush(stdout);
    }
    this->lines.push_back(line);
    if (this->lines.size() > kKeep)
      this->lines.pop_front();
  }
  // Lo único que toca el disco: con LogEnHilo (log_en_hilo.h) corre fuera del mutex del master.
  void write_line(cp::LogKind kind, const std::string &path, const std::string &line) {
    if (kind != cp::LogKind::SENSOR) this->append_master_log(line);
    if (this->write_failed) return;
    FILE *probe = std::fopen(path.c_str(), "rb");
    const bool exists = probe != nullptr;
    if (probe)
      std::fclose(probe);
    if (this->prepared_path != path) {
      if (!cp::prepare_csv_append(path)) { this->write_failed = true; return; }
      this->prepared_path = path;
    }
    FILE *f = std::fopen(path.c_str(), "ab");
    if (f == nullptr) {
      this->write_failed = true;
      return;
    }
    bool ok = exists || std::fprintf(f, "%s\n", cp::kCsvHeader) >= 0;
    if (std::fprintf(f, "%s\n", line.c_str()) < 0) ok = false;
    if (std::fclose(f) != 0) ok = false;
    if (!ok) this->write_failed = true;
  }
  const char *storage_kind() const override { return this->dir.empty() ? "none" : "disk"; }
  std::string last_error() const override {
    if (this->write_failed) return "Error al escribir el historial en disco";
    return this->dir.empty() || this->ready() ? "" : "Directorio de historial no disponible";
  }
  bool ready() const override {
    struct stat st{};
    return !this->write_failed && !this->dir.empty() && stat(this->dir.c_str(), &st) == 0 &&
           (st.st_mode & S_IFDIR) != 0;
  }
  bool on_system_card() const override { return pc::dir_on_mmc(this->dir); }
};

// ---- Telegram por curl.exe ---------------------------------------------------------------------------

inline std::string temp_dir() {
#ifdef _WIN32
  char buf[MAX_PATH];
  const DWORD n = GetTempPathA(MAX_PATH, buf);
  std::string dir = n > 0 ? std::string(buf, n) : std::string(".\\");
#else
  const char *t = std::getenv("TMPDIR");  // si no está, /tmp
  std::string dir = t != nullptr && *t != '\0' ? std::string(t) : std::string("/tmp");
  if (dir.back() != '/')
    dir += '/';
#endif
  for (auto &c : dir)
    c = c == '\\' ? '/' : c;  // el config de curl toma "\" como escape
  return dir;
}

// Manda el pedido HTTPS con curl y devuelve el status (-1 si no hubo respuesta). La URL lleva el token del
// bot: va en un archivo de config que se borra al terminar, no en la línea de comando.
inline int https_via_curl(const cp::HttpRequest &r, std::string &body_out) {
  static std::atomic<unsigned> seq{0};
  const std::string base = temp_dir() + "cp_tg_" + std::to_string(seq++);
  const std::string cfg = base + ".cfg", body = base + ".json";
  {
    FILE *b = std::fopen(body.c_str(), "wb");
    if (b == nullptr)
      return -1;
    std::fwrite(r.body.data(), 1, r.body.size(), b);
    std::fclose(b);
    FILE *c = std::fopen(cfg.c_str(), "wb");
    if (c == nullptr) {
      std::remove(body.c_str());
      return -1;
    }
    std::fprintf(c, "url = \"https://%s%s\"\n", r.host.c_str(), r.path.c_str());
    if (r.method == "POST") {
      std::fprintf(c, "header = \"Content-Type: application/json\"\n");
      std::fprintf(c, "data-binary = \"@%s\"\n", body.c_str());
    }
    std::fprintf(c, "silent\nmax-time = 15\nwrite-out = \"\\n%%{http_code}\"\n");
    std::fclose(c);
  }
#ifdef _WIN32
  // cmd /c saca las comillas de afuera: el comando entero va entre un par más.
  const std::string cmd = "\"\"C:\\Windows\\System32\\curl.exe\" -K \"" + cfg + "\"\"";
  FILE *p = _popen(cmd.c_str(), "rb");
#else
  const std::string cmd = "curl -K '" + cfg + "'";
  FILE *p = popen(cmd.c_str(), "r");
#endif
  std::string out;
  if (p != nullptr) {
    char chunk[512];
    size_t n;
    while ((n = std::fread(chunk, 1, sizeof(chunk), p)) > 0)
      out.append(chunk, n);
#ifdef _WIN32
    _pclose(p);
#else
    pclose(p);
#endif
  }
  std::remove(cfg.c_str());
  std::remove(body.c_str());
  const size_t nl = out.rfind('\n');
  const std::string code = nl == std::string::npos ? out : out.substr(nl + 1);
  body_out = nl == std::string::npos ? "" : out.substr(0, nl);
  const int status = std::atoi(code.c_str());
  return status > 0 ? status : -1;
}

// ---- sockets UDP -------------------------------------------------------------------------------------

#ifdef _WIN32
using sock_t = SOCKET;
constexpr sock_t kBadSock = INVALID_SOCKET;
inline void close_sock(sock_t s) { closesocket(s); }
inline void recv_timeout(sock_t s, int ms) {
  DWORD t = static_cast<DWORD>(ms);
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, reinterpret_cast<const char *>(&t), sizeof(t));
}
#else
using sock_t = int;
constexpr sock_t kBadSock = -1;
inline void close_sock(sock_t s) { close(s); }
inline void recv_timeout(sock_t s, int ms) {
  timeval t{ms / 1000, (ms % 1000) * 1000};
  setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, &t, sizeof(t));
}
#endif

// ---- hora para los nodos: SNTP en UDP/123, como el master ESP32 (§4.8) --------------------------------

// Corre para siempre en su hilo. false si no pudo abrir el puerto (los nodos usan su segundo servidor).
// `bind_ip` es el --bind del master: 0.0.0.0 atiende a toda la LAN.
inline bool serve_sntp(const std::string &bind_ip, const std::function<bool(int64_t &, uint32_t &)> &now_unix) {
  const sock_t s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  sockaddr_in addr{};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(123);
  if (s == kBadSock || inet_pton(AF_INET, bind_ip.c_str(), &addr.sin_addr) != 1 ||
      bind(s, reinterpret_cast<sockaddr *>(&addr), sizeof(addr)) != 0) {
    if (s != kBadSock)
      close_sock(s);
    return false;
  }
  uint8_t in[64];
  uint8_t out[cp::kSntpPacketSize];
  for (;;) {
    sockaddr_in from{};
    socklen_t from_len = sizeof(from);
    const int n = static_cast<int>(recvfrom(s, reinterpret_cast<char *>(in), sizeof(in), 0,
                                            reinterpret_cast<sockaddr *>(&from), &from_len));
    cp::SntpRequest request;
    if (n <= 0 || !cp::sntp_parse_request(in, static_cast<size_t>(n), request))
      continue;
    int64_t unix_s = 0;
    uint32_t ms = 0;
    if (!now_unix(unix_s, ms))
      continue;  // sin hora válida no se responde
    cp::sntp_build_response(request, unix_s, ms, 3, out);
    sendto(s, reinterpret_cast<const char *>(out), sizeof(out), 0, reinterpret_cast<sockaddr *>(&from), from_len);
  }
}

// ---- descubrimiento por mDNS -------------------------------------------------------------------------

// IPv4 locales, para mandar la pregunta por cada interfaz (la PC puede tener varias). Fuera de Windows salen
// de getifaddrs: el nombre del equipo resuelve a 127.0.1.1 en Debian y Raspberry Pi OS, y la pregunta saldría
// sólo por loopback.
inline std::vector<in_addr> local_ipv4() {
  std::vector<in_addr> out;
#ifndef _WIN32
  ifaddrs *list = nullptr;
  if (getifaddrs(&list) != 0)
    return out;
  for (ifaddrs *i = list; i != nullptr; i = i->ifa_next) {
    if (i->ifa_addr == nullptr || i->ifa_addr->sa_family != AF_INET)
      continue;
    if ((i->ifa_flags & IFF_UP) == 0 || (i->ifa_flags & IFF_LOOPBACK) != 0)
      continue;
    out.push_back(reinterpret_cast<sockaddr_in *>(i->ifa_addr)->sin_addr);
  }
  freeifaddrs(list);
#else
  char name[256];
  if (gethostname(name, sizeof(name)) != 0)
    return out;
  addrinfo hints{};
  hints.ai_family = AF_INET;
  addrinfo *res = nullptr;
  if (getaddrinfo(name, nullptr, &hints, &res) != 0)
    return out;
  for (addrinfo *a = res; a != nullptr; a = a->ai_next)
    out.push_back(reinterpret_cast<sockaddr_in *>(a->ai_addr)->sin_addr);
  freeaddrinfo(res);
#endif
  return out;
}

struct MdnsHit {
  cp::Master::MdnsService service;
  cp::MdnsInstance instance;
};

// Una pasada por un servicio: pregunta por cada interfaz y junta respuestas durante `wait_ms`. Las respuestas
// llegan a `bind_ip` (el --bind del master): con 127.0.0.1 no llega ninguna, pero tampoco se abre nada a la LAN.
inline std::vector<MdnsHit> mdns_browse(cp::Master::MdnsService kind, const std::string &service,
                                        const std::string &only_ip, const std::string &bind_ip, int wait_ms) {
  std::vector<MdnsHit> hits;
  const sock_t s = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
  if (s == kBadSock)
    return hits;
  sockaddr_in local{};
  local.sin_family = AF_INET;
  local.sin_port = 0;  // puerto efímero: legacy unicast (RFC 6762 §6.7)
  if (inet_pton(AF_INET, bind_ip.c_str(), &local.sin_addr) != 1 ||
      bind(s, reinterpret_cast<sockaddr *>(&local), sizeof(local)) != 0) {
    close_sock(s);
    return hits;
  }
  sockaddr_in group{};
  group.sin_family = AF_INET;
  group.sin_port = htons(cp::kMdnsPort);
  inet_pton(AF_INET, cp::kMdnsGroup, &group.sin_addr);
  const auto query = cp::mdns_build_query(service, static_cast<uint16_t>(std::rand() & 0xFFFF));
  std::vector<in_addr> ifaces;
  if (!only_ip.empty()) {
    in_addr a{};
    if (inet_pton(AF_INET, only_ip.c_str(), &a) == 1)
      ifaces.push_back(a);
  } else {
    ifaces = local_ipv4();
  }
  for (const auto &ifa : ifaces) {
    setsockopt(s, IPPROTO_IP, IP_MULTICAST_IF, reinterpret_cast<const char *>(&ifa), sizeof(ifa));
    sendto(s, reinterpret_cast<const char *>(query.data()), static_cast<int>(query.size()), 0,
           reinterpret_cast<sockaddr *>(&group), sizeof(group));
  }
  const auto until = std::chrono::steady_clock::now() + std::chrono::milliseconds(wait_ms);
  uint8_t buf[1500];
  while (std::chrono::steady_clock::now() < until) {
    recv_timeout(s, 250);
    const int n = static_cast<int>(recv(s, reinterpret_cast<char *>(buf), sizeof(buf), 0));
    if (n <= 0)
      continue;
    std::vector<cp::MdnsInstance> found;
    cp::mdns_parse_response(buf, static_cast<size_t>(n), service, found);
    for (const auto &f : found)
      hits.push_back({kind, f});
  }
  close_sock(s);
  return hits;
}

}  // namespace pc
