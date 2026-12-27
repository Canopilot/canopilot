#include "../components/cp_clima/co2_probe.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include <tuple>
#include <utility>
#include <vector>
using co2::Family;
using Frame = std::vector<uint8_t>;

// Bus I2C scripteado: la respuesta depende de (dirección, último comando escrito, tamaño pedido).
struct FakeBus : clima::Bus {
  using Key = std::tuple<uint8_t, Frame, size_t>;
  std::map<Key, Frame> replies;
  Frame last;
  std::vector<std::pair<uint8_t, Frame>> writes;  // todas las escrituras, para la auditoría
  bool ack{true};
  int waits{0};
  uint32_t now{0};       // reloj: avanza con cada espera
  uint32_t ready_at{0};  // antes de esto el sensor todavía arranca y no contesta
  bool write(uint8_t address, const uint8_t *data, size_t size) override {
    last.assign(data, data + size);
    writes.push_back({address, last});
    return ack && now >= ready_at;
  }
  bool read(uint8_t address, uint8_t *data, size_t size) override {
    auto it = replies.find({address, last, size});
    if (it == replies.end()) return false;
    std::copy(it->second.begin(), it->second.end(), data);
    return true;
  }
  void wait(uint32_t ms) override { ++waits; now += ms; }
};

// Puerto UART scripteado: la respuesta sale de la trama de comando pedida. El 0x00 de despertar no es comando.
struct FakeSerial : co2::Serial {
  std::map<Frame, Frame> replies;
  std::vector<Frame> writes;  // todas las escrituras, para la auditoría
  Frame rx;
  void write(const uint8_t *data, size_t size) override {
    Frame frame(data, data + size);
    writes.push_back(frame);
    if (size > 1) {
      auto it = replies.find(frame);
      rx = it == replies.end() ? Frame{} : it->second;
    }
  }
  size_t read(uint8_t *data, size_t size, uint32_t) override {
    const size_t n = std::min(size, rx.size());
    std::copy(rx.begin(), rx.begin() + n, data);
    rx.erase(rx.begin(), rx.begin() + n);
    return n;
  }
  void flush() override { rx.clear(); }
  void wait(uint32_t) override {}
};

int passed = 0, failed = 0;
void check(bool ok, const char *name) {
  if (ok) ++passed;
  else {
    ++failed;
    std::cerr << "FAIL " << name << '\n';
  }
}

// Auditoría de lectura: lo único que puede salir al bus son las lecturas y los comandos que el driver ESPHome
// ya manda en su setup (stop de medición del SCD4x). Cualquier otra cosa, incluida la calibración, falla.
bool i2c_only_reads(const FakeBus &bus) {
  for (const auto &w : bus.writes) {
    const Frame &c = w.second;
    const bool allowed = c == Frame{0x3F, 0x86} || c == Frame{0x36, 0x82} || c == Frame{0xD1, 0x00};
    if (!allowed) return false;
  }
  return true;
}
bool uart_only_reads(const FakeSerial &port) {
  for (const auto &f : port.writes) {
    if (f.size() == 1 && f[0] == 0x00) continue;  // despertar del S8, no es comando
    const bool mhz19_read = f.size() == 9 && f[0] == 0xFF && f[1] == 0x01 && f[2] == 0x86;
    const bool s8_read = f.size() == 8 && f[0] == 0xFE && f[1] == 0x04;
    if (!mhz19_read && !s8_read) return false;
  }
  return true;
}

// Trama Sensirion de tres palabras (BE EF + CRC 0x92, repetido): vector publicado de Sensirion.
Frame sensirion9() { return {0xBE, 0xEF, 0x92, 0xBE, 0xEF, 0x92, 0xBE, 0xEF, 0x92}; }

// Trama S8 de respuesta con CRC-16 válido: se arma con crc16, que ya está validado contra el vector de Modbus.
Frame s8_reply(bool good_crc) {
  Frame r{0xFE, 0x04, 0x08, 0x00, 0x00, 0x01, 0x90, 0x00, 0x00, 0x00, 0x00};
  const uint16_t crc = co2::crc16(r.data(), r.size());
  r.push_back(static_cast<uint8_t>(crc & 0xFF));
  r.push_back(static_cast<uint8_t>(crc >> 8));
  if (!good_crc) r[12] ^= 0x01;
  return r;
}

int main() {
  // Vectores publicados, independientes del código bajo prueba.
  const uint8_t word[]{0xBE, 0xEF};
  check(clima::crc8(word, 2, 0xFF) == 0x92, "Sensirion CRC-8 vector publicado");
  const uint8_t modbus[]{0x01, 0x03, 0x00, 0x00, 0x00, 0x0A};
  check(co2::crc16(modbus, 6) == 0xCDC5, "Modbus CRC-16 vector publicado (C5 CD)");
  // La trama de lectura del S8 (constante de la sonda vieja) tiene que llevar su CRC correcto.
  const uint8_t s8_read_frame[]{0xFE, 0x04, 0x00, 0x00, 0x00, 0x04};
  check(co2::crc16(s8_read_frame, 6) == 0xC6E5, "trama S8 de lectura FE 04 00 00 00 04: CRC E5 C6");
  // MH-Z19: la trama de lectura lleva checksum 0x79; respuesta fija FF 86 01 F4 ... 85 (suma 0x17B, 0xFF-0x7B+1).
  const uint8_t mhz_req[]{0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00};
  check(co2::mhz19_checksum(mhz_req) == 0x79, "MH-Z19 checksum de la trama de lectura");
  const uint8_t mhz_fixed[]{0xFF, 0x86, 0x01, 0xF4, 0x00, 0x00, 0x00, 0x00, 0x85};
  check(co2::mhz19_checksum(mhz_fixed) == 0x85, "MH-Z19 checksum de respuesta fija");

  // I2C: bus vacío (todo NACK). Ninguna dirección de CO2 se reconoce.
  FakeBus empty;
  empty.ack = false;
  for (uint8_t a : {0x61, 0x62})
    check(co2::detect_i2c(empty, a) == Family::NONE, "bus vacío: sin sensor I2C");
  FakeBus untouched;
  check(co2::detect_i2c(untouched, 0x50) == Family::NONE && untouched.writes.empty(),
        "dirección fuera de catálogo: no se toca el bus");
  // BMP/BME no son de esta sonda: 0x76 y 0x77 no se leen (lo hace cp_clima).
  FakeBus chips;
  check(co2::detect_i2c(chips, 0x76) == Family::NONE && co2::detect_i2c(chips, 0x77) == Family::NONE &&
            chips.writes.empty(),
        "0x76/0x77 no se tocan: BMP/BME lo hace cp_clima");

  // ACK solo no es identidad.
  FakeBus ack_only;
  check(co2::detect_i2c(ack_only, 0x62) == Family::NONE, "ACK sin serial válido no es SCD4x");
  check(co2::detect_i2c(ack_only, 0x61) == Family::NONE, "ACK sin firmware válido no es SCD30");

  // SCD4x en 0x62: stop de medición y serial con CRC bueno.
  FakeBus scd4x;
  scd4x.replies[{0x62, {0x36, 0x82}, 9}] = sensirion9();
  check(co2::detect_i2c(scd4x, 0x62) == Family::SCD4X, "SCD4x serial con CRC");
  check(i2c_only_reads(scd4x), "SCD4x: sólo lectura más stop de medición");
  check(scd4x.waits == 2, "SCD4x: dos esperas (tras el stop y antes del serial)");
  FakeBus scd4x_bad = scd4x;
  scd4x_bad.replies[{0x62, {0x36, 0x82}, 9}][8] ^= 0x01;
  check(co2::detect_i2c(scd4x_bad, 0x62) == Family::NONE, "SCD4x con CRC malo se rechaza");
  // SCD4x ausente: el stop no tiene ACK, así que no hay espera ni lectura de serial.
  FakeBus scd4x_absent;
  scd4x_absent.ack = false;
  check(co2::detect_i2c(scd4x_absent, 0x62) == Family::NONE, "SCD4x ausente");
  check(scd4x_absent.writes.size() == 1 && scd4x_absent.waits == 0, "SCD4x ausente: sólo el stop, sin espera");

  // SCD30 en 0x61: firmware de 3 palabras como el driver; no responde en 0x62.
  FakeBus scd30;
  scd30.replies[{0x61, {0xD1, 0x00}, 9}] = sensirion9();
  check(co2::detect_i2c(scd30, 0x61) == Family::SCD30, "SCD30 firmware con CRC");
  check(co2::detect_i2c(scd30, 0x62) == Family::NONE, "SCD30 no aparece como SCD4x en 0x62");
  check(i2c_only_reads(scd30), "SCD30: sólo lectura");
  FakeBus scd30_bad = scd30;
  scd30_bad.replies[{0x61, {0xD1, 0x00}, 9}][2] ^= 0x01;
  check(co2::detect_i2c(scd30_bad, 0x61) == Family::NONE, "SCD30 con CRC malo se rechaza");

  // Vuelve la luz: el sensor no contesta durante los primeros 1500 ms.
  const auto boot = [](FakeBus &bus, uint8_t address) {
    Family found = Family::NONE;
    co2::probe_until_settled(bus, [&]() { return bus.now; }, [&]() {
      found = co2::detect_i2c(bus, address);
      return found != Family::NONE;
    });
    return found;
  };
  FakeBus slow_scd4x = scd4x;
  slow_scd4x.now = 100;
  slow_scd4x.ready_at = 1500;
  check(boot(slow_scd4x, 0x62) == Family::SCD4X, "SCD4x que tarda 1500 ms en arrancar: aparece igual");
  FakeBus slow_scd30 = scd30;
  slow_scd30.now = 100;
  slow_scd30.ready_at = 1500;
  check(boot(slow_scd30, 0x61) == Family::SCD30, "SCD30 que tarda 1500 ms en arrancar: aparece igual");
  FakeBus ready = scd30;
  ready.now = 100;
  check(boot(ready, 0x61) == Family::SCD30 && ready.now < 200, "sensor ya arrancado: no espera");
  FakeBus absent;
  absent.ack = false;
  absent.now = 100;
  check(boot(absent, 0x62) == Family::NONE && absent.now >= 3000 && absent.now < 3500,
        "sin sensor: se descarta a los 3 s");
  FakeBus late;
  late.ack = false;
  late.now = 5000;
  check(boot(late, 0x62) == Family::NONE && late.writes.size() == 1, "arranque ya lento: un solo sondeo");

  // UART: MH-Z19 con trama y checksum válidos.
  FakeSerial mhz;
  mhz.replies[{0xFF, 0x01, 0x86, 0x00, 0x00, 0x00, 0x00, 0x00, 0x79}] = {0xFF, 0x86, 0x01, 0xF4, 0x00, 0x00, 0x00, 0x00, 0x85};
  check(co2::detect_uart(mhz) == Family::MHZ19, "MH-Z19 con checksum");
  check(uart_only_reads(mhz), "MH-Z19: sólo lectura");

  FakeSerial mhz_bad = mhz;
  mhz_bad.replies.begin()->second[8] = 0x00;
  check(co2::detect_uart(mhz_bad) == Family::NONE, "MH-Z19 con checksum malo se rechaza");

  FakeSerial mhz_short = mhz;
  mhz_short.replies.begin()->second.resize(5);
  check(co2::detect_uart(mhz_short) == Family::NONE, "MH-Z19 con trama corta se rechaza");

  // UART: S8 con CRC-16 bueno y malo. El S8 no contesta a la trama del MH-Z19.
  FakeSerial s8;
  s8.replies[{0xFE, 0x04, 0x00, 0x00, 0x00, 0x04, 0xE5, 0xC6}] = s8_reply(true);
  check(co2::detect_uart(s8) == Family::S8, "S8 con CRC-16");
  check(uart_only_reads(s8), "S8: sólo lectura y despertar");
  FakeSerial s8_bad;
  s8_bad.replies[{0xFE, 0x04, 0x00, 0x00, 0x00, 0x04, 0xE5, 0xC6}] = s8_reply(false);
  check(co2::detect_uart(s8_bad) == Family::NONE, "S8 con CRC malo se rechaza");

  // UART vacío: ningún sensor, y lo que sale es sólo lectura.
  FakeSerial silent;
  check(co2::detect_uart(silent) == Family::NONE, "línea silenciosa: sin sensor UART");
  check(uart_only_reads(silent), "línea silenciosa: lo enviado es sólo lectura");

  std::cout << "CO2_PROBE passed=" << passed << " failed=" << failed << '\n';
  return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
