// Un cuarto simulado segundo a segundo, con fakes que anotan órdenes, avisos y registros.
#pragma once
#include <cstdint>
#include <functional>
#include <string>

#include "fakes.h"
#include "room.h"

namespace cptest {

constexpr int64_t H = 3600;
constexpr int64_t M = 60;

inline cp::RoomConfig irrigation_room() {
  cp::RoomConfig c;
  c.irrigation.pump = "riego1/bomba";
  c.irrigation.zone_valves = {"riego1/zona1", "riego1/zona2", "riego1/zona3", "riego1/zona4"};
  c.irrigation.flow_key = "riego1/flujo";
  return c;
}

struct Sim {
  FakeIo io;
  FakeNotifier notifier;
  FakeLog log;
  cp::Room room{&io, &notifier, &log};
  int64_t s{0};  // segundos desde el día 0 a las 00:00
  bool time_valid{true};
  bool est{false};  // hora estimada (última guardada + uptime) mientras time_valid
  std::function<void(Sim &)> each_second;  // p. ej. publicar sensores
  size_t applied_commands{0};

  cp::WallTime wall() const {
    cp::WallTime w = this->time_valid ? at_second(this->s) : no_time();
    w.est = this->est;
    return w;
  }
  uint32_t ms() const { return static_cast<uint32_t>(this->s * 1000); }

  // Los actuadores de riego ideales confirman el estado real después de aplicar la orden.
  void observe_irrigation() {
    while (this->applied_commands < this->io.sent.size()) {
      const auto &cmd = this->io.sent[this->applied_commands++];
      if (cmd.kind == cp::CommandKind::SWITCH)
        this->room.on_device_state(cmd.output, cmd.on, this->wall(), this->ms());
    }
    auto outputs = this->room.config().irrigation.zone_valves;
    if (!this->room.config().irrigation.pump.empty())
      outputs.push_back(this->room.config().irrigation.pump);
    for (const auto &out : outputs) {
      const auto commands = this->io.to(out);
      if (!commands.empty())
        this->room.on_device_state(out, commands.back().on, this->wall(), this->ms());
    }
  }

  // Pone el reloj en `second` y corre ese tick.
  void start_at(int64_t second) {
    this->s = second;
    if (this->each_second)
      this->each_second(*this);
    this->room.tick(this->wall(), this->ms());
    this->observe_irrigation();
  }
  void run_until(int64_t second) {
    while (this->s < second) {
      this->s++;
      if (this->each_second)
        this->each_second(*this);
      this->room.tick(this->wall(), this->ms());
      this->observe_irrigation();
    }
  }
  // Segundo del día (del día 0 en adelante) de la n-ésima orden a una salida; -1 si no hubo.
  int64_t when(const std::string &output, bool on, int nth = 0) const {
    int seen = 0;
    for (const auto &rec : this->log.records) {
      if (rec.kind == cp::LogKind::ACTION && rec.id == output && rec.value == (on ? "on" : "off")) {
        if (seen++ == nth)
          return static_cast<int64_t>(rec.ms / 1000U);
      }
    }
    return -1;
  }
  std::string cause_of(const std::string &output, bool on, int nth = 0) const {
    int seen = 0;
    for (const auto &rec : this->log.records) {
      if (rec.kind == cp::LogKind::ACTION && rec.id == output && rec.value == (on ? "on" : "off")) {
        if (seen++ == nth)
          return rec.cause;
      }
    }
    return "";
  }
};

}  // namespace cptest
