// mDNS del master en la PC (mdns_packet): pregunta PTR y lectura de la respuesta de un ESPHome.
#include "harness.h"
#include "mdns_packet.h"

using namespace cp;

namespace {

struct Packet {
  std::vector<uint8_t> b;
  void u16(uint16_t v) {
    this->b.push_back(static_cast<uint8_t>(v >> 8));
    this->b.push_back(static_cast<uint8_t>(v & 0xFF));
  }
  // Devuelve el offset donde empieza el nombre, para apuntarle con compresión.
  size_t name(const std::string &n) {
    const size_t at = this->b.size();
    size_t start = 0;
    while (start < n.size()) {
      size_t dot = n.find('.', start);
      if (dot == std::string::npos)
        dot = n.size();
      this->b.push_back(static_cast<uint8_t>(dot - start));
      this->b.insert(this->b.end(), n.begin() + static_cast<std::ptrdiff_t>(start), n.begin() + static_cast<std::ptrdiff_t>(dot));
      start = dot + 1;
    }
    this->b.push_back(0);
    return at;
  }
  void pointer(size_t at) { this->u16(static_cast<uint16_t>(0xC000 | at)); }
  void rr_head(uint16_t type, uint16_t rdlen) {
    this->u16(type);
    this->u16(0x8001);  // IN con cache-flush
    this->u16(0);
    this->u16(120);  // TTL
    this->u16(rdlen);
  }
};

// Respuesta como la de un ESPHome: PTR en answers; SRV, TXT y A en additional, con compresión.
std::vector<uint8_t> esphome_answer() {
  Packet p;
  p.u16(0x1234);
  p.u16(0x8400);  // respuesta autoritativa
  p.u16(0);
  p.u16(1);
  p.u16(0);
  p.u16(3);
  const size_t service = p.name("_esphomelib._tcp.local");
  p.rr_head(12, 11);  // PTR -> "cp-riego" + puntero al servicio
  const size_t instance = p.b.size();
  p.b.push_back(8);
  const std::string label = "cp-riego";
  p.b.insert(p.b.end(), label.begin(), label.end());
  p.pointer(service);
  // SRV: prioridad, peso, puerto 6053, target "cp-riego.local" (local va por puntero)
  p.pointer(instance);
  p.rr_head(33, 6 + 1 + 8 + 2);
  p.u16(0);
  p.u16(0);
  p.u16(6053);
  const size_t host = p.b.size();
  p.b.push_back(8);
  p.b.insert(p.b.end(), label.begin(), label.end());
  p.pointer(service + 1 + 11 + 1 + 4);  // "local" dentro de "_esphomelib._tcp.local"
  // TXT
  p.pointer(instance);
  const std::string t1 = "version=2026.8.2", t2 = "platform=ESP32";
  p.rr_head(16, static_cast<uint16_t>(2 + t1.size() + t2.size()));
  p.b.push_back(static_cast<uint8_t>(t1.size()));
  p.b.insert(p.b.end(), t1.begin(), t1.end());
  p.b.push_back(static_cast<uint8_t>(t2.size()));
  p.b.insert(p.b.end(), t2.begin(), t2.end());
  // A
  p.pointer(host);
  p.rr_head(1, 4);
  p.b.insert(p.b.end(), {192, 168, 1, 51});
  return p.b;
}

}  // namespace

TEST_CASE("mdns: la pregunta PTR lleva el servicio en labels, clase IN y QR = 0") {
  const auto q = mdns_build_query("_esphomelib._tcp.local", 0xBEEF);
  const std::vector<uint8_t> head = {0xBE, 0xEF, 0, 0, 0, 1, 0, 0, 0, 0, 0, 0};
  CHECK(std::vector<uint8_t>(q.begin(), q.begin() + 12) == head);
  const std::vector<uint8_t> tail = {5, 'l', 'o', 'c', 'a', 'l', 0, 0, 12, 0, 1};
  CHECK(std::vector<uint8_t>(q.end() - static_cast<std::ptrdiff_t>(tail.size()), q.end()) == tail);
  CHECK_EQ(q[12], 11);  // "_esphomelib"
}

TEST_CASE("mdns: arma la instancia con nombre, IP del A, puerto del SRV y claves del TXT") {
  const auto pkt = esphome_answer();
  std::vector<MdnsInstance> found;
  CHECK(mdns_parse_response(pkt.data(), pkt.size(), "_esphomelib._tcp.local", found));
  CHECK_EQ(found.size(), 1U);
  if (found.size() == 1) {
    CHECK_EQ(found[0].name, std::string("cp-riego"));
    CHECK_EQ(found[0].host, std::string("192.168.1.51"));
    CHECK_EQ(found[0].port, 6053);
    CHECK_EQ(found[0].txt_keys.size(), 2U);
    CHECK_EQ(found[0].txt_keys[0], std::string("version"));
  }
}

TEST_CASE("mdns: otro servicio, una pregunta o un paquete cortado no dan instancias") {
  const auto pkt = esphome_answer();
  std::vector<MdnsInstance> found;
  CHECK(mdns_parse_response(pkt.data(), pkt.size(), "_http._tcp.local", found));
  CHECK_EQ(found.size(), 0U);
  const auto q = mdns_build_query("_esphomelib._tcp.local", 1);
  CHECK(!mdns_parse_response(q.data(), q.size(), "_esphomelib._tcp.local", found));
  for (size_t cut = 12; cut < pkt.size(); cut += 7) {
    std::vector<MdnsInstance> partial;
    mdns_parse_response(pkt.data(), cut, "_esphomelib._tcp.local", partial);  // no se cae ni lee afuera
    CHECK(partial.size() <= 1U);
  }
  CHECK_EQ(found.size(), 0U);
}

TEST_CASE("mdns: el target SRV no se completa fuera de RDLENGTH") {
  Packet p;
  p.u16(0); p.u16(0x8400); p.u16(1); p.u16(2); p.u16(0); p.u16(0);
  const size_t service = p.name("_esphomelib._tcp.local");
  p.u16(12); p.u16(1);  // Pregunta PTR que también sirve como destino de compresión.
  p.pointer(service); p.rr_head(12, 11);
  const size_t instance = p.b.size();
  p.b.push_back(8); p.b.insert(p.b.end(), {'g','m','-','r','i','e','g','o'}); p.pointer(service);
  p.pointer(instance); p.rr_head(33, 7);  // El RDATA cubre sólo el largo del target.
  p.u16(0); p.u16(0); p.u16(6053);
  p.b.push_back(4);  // Longitud del target dentro del RDATA.
  p.b.insert(p.b.end(), {'h','o','s','t',0});  // Datos y fin del nombre, fuera del RDATA.
  std::vector<MdnsInstance> found;
  CHECK(mdns_parse_response(p.b.data(), p.b.size(), "_esphomelib._tcp.local", found));
  CHECK(found.empty());
}

TEST_CASE("mdns: el nombre PTR no se completa fuera de RDLENGTH") {
  Packet p;
  p.u16(0); p.u16(0x8400); p.u16(1); p.u16(3); p.u16(0); p.u16(0);
  const size_t service = p.name("_esphomelib._tcp.local");
  p.u16(12); p.u16(1);
  p.pointer(service); p.rr_head(12, 1); p.b.push_back(9);  // Falta el resto del label en este RDATA.

  // El parser viejo termina el label PTR con bytes del siguiente RR y luego lo
  // empareja con este SRV. El RR raíz tiene un RDATA vacío.
  p.name("");
  p.rr_head(257, 0);
  const std::string leaked_label({static_cast<char>(0), static_cast<char>(1), static_cast<char>(1),
                                  static_cast<char>(0x80), static_cast<char>(1), static_cast<char>(0),
                                  static_cast<char>(0), static_cast<char>(0), static_cast<char>(120)});
  p.name(leaked_label);
  p.rr_head(33, 18);
  p.u16(0); p.u16(0); p.u16(6053);
  p.name("host.local");

  std::vector<MdnsInstance> found;
  CHECK(mdns_parse_response(p.b.data(), p.b.size(), "_esphomelib._tcp.local", found));
  CHECK(found.empty());
}

TEST_CASE("mdns: el puntero PTR completo debe quedar dentro de RDLENGTH") {
  Packet p;
  p.u16(0); p.u16(0x8400); p.u16(2); p.u16(2); p.u16(0); p.u16(0);
  p.name("canopilotnode.local");
  p.u16(1); p.u16(1);  // Pregunta que también sirve como destino de compresión.
  const size_t service = p.name("_esphomelib._tcp.local");
  p.u16(12); p.u16(1);
  p.pointer(service); p.rr_head(12, 1); p.b.push_back(0xC0);  // El segundo octeto queda fuera del RDATA.
  p.name("canopilotnode.local");
  p.rr_head(33, 18);
  p.u16(0); p.u16(0); p.u16(6053);
  p.name("host.local");

  std::vector<MdnsInstance> found;
  CHECK(mdns_parse_response(p.b.data(), p.b.size(), "_esphomelib._tcp.local", found));
  CHECK(found.empty());
}

TEST_CASE("mdns: un puntero que se apunta a sí mismo no cuelga el parser") {
  std::vector<uint8_t> loop = {0, 0, 0x84, 0, 0, 0, 0, 1, 0, 0, 0, 0, 0xC0, 12};
  std::vector<MdnsInstance> found;
  CHECK(!mdns_parse_response(loop.data(), loop.size(), "_esphomelib._tcp.local", found));
}
