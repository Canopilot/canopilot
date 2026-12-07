// Ayudas compartidas por los tests: horas de pared armadas a mano y fakes que anotan todo.
#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "clock.h"
#include "io.h"

namespace cptest {

struct FakeIo : cp::DeviceIo {
  std::vector<cp::Command> sent;
  bool hw_timer{true};  // false: el equipo no aplica toggle_after/PulseTime (p. ej. ESPHome o Zigbee)
  cp::OutputReport expected_report(const cp::Command &command) const override {
    cp::OutputReport r = cp::DeviceIo::expected_report(command);
    r.hw_timer = this->hw_timer;
    return r;
  }
  bool send(const cp::Command &command, std::string &) override {
    this->sent.push_back(command);
    return true;
  }
  // Órdenes de encendido/apagado a una salida, en orden.
  std::vector<cp::Command> to(const std::string &output) const {
    std::vector<cp::Command> out;
    for (const auto &c : this->sent) {
      if (c.output == output)
        out.push_back(c);
    }
    return out;
  }
};

struct FakeNotifier : cp::Notifier {
  std::vector<std::string> texts;
  void notify(const std::string &text) override { this->texts.push_back(text); }
};

struct FakeLog : cp::DataLog {
  std::vector<cp::LogRecord> records;
  void append(const cp::LogRecord &record) override { this->records.push_back(record); }
};

// Hora local válida del día `day` a las hh:mm:ss.
inline cp::WallTime at(int32_t hh, int32_t mm, int32_t ss = 0, int32_t day = 0) {
  cp::WallTime w;
  w.valid = true;
  w.day = day;
  w.sec_of_day = hh * 3600 + mm * 60 + ss;
  w.epoch_s = 1757750400LL + static_cast<int64_t>(day) * 86400 + w.sec_of_day;  // base arbitraria, sólo crece
  return w;
}

inline cp::WallTime no_time() { return cp::WallTime{}; }

inline cp::WallTime at_second(int64_t second_since_day0) {
  const int32_t day = static_cast<int32_t>(second_since_day0 / 86400);
  const int32_t sod = static_cast<int32_t>(second_since_day0 % 86400);
  return at(sod / 3600, (sod / 60) % 60, sod % 60, day);
}

}  // namespace cptest
