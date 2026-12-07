// Aire único: el IRHVAC de un Tasmota IR maneja el aire desde la página Aire.
// Cubre: pregunta Status 2, suma IRHVAC al inventario, admite el rol Aire en un Tasmota (confirm 400) y arma la orden IRHVAC.
#include <ArduinoJson.h>
#include <string>
#include <vector>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using cptest::at;

namespace {

struct Irhvac {
  Master m{nullptr, nullptr, nullptr};
  uint32_t ms{1000};
  int second{0};
  bool ir_firmware{true};
  int status2{0};  // pedidos de Status 2 recibidos
  std::vector<HttpRequest> commands;

  Irhvac() {
    this->m.begin();
    this->m.on_discovered(DriverKind::ESPHOME, "192.168.1.22", "cp-clima", false, this->ms);
    CHECK_EQ(post("devices/confirm",
                  R"({"id":"cp-clima","new_id":"clima1","kind":"clima","links":[{"entity":"sensor/Temperatura","key":"clima1/temp"}]})")
                 .status,
             200);
    CHECK_EQ(post("devices/add", R"({"driver":"tasmota","host":"192.168.1.40","id":"ir1"})").status, 200);
  }
  WallTime wall() const { return at(10, this->second / 60, this->second % 60); }
  ApiResponse post(const std::string &path, const std::string &body) {
    return this->m.api("POST", "/cp/api/" + path, "", body, wall(), this->ms);
  }
  JsonDocument get(const std::string &path) {
    JsonDocument d;
    CHECK(!deserializeJson(d, this->m.api("GET", "/cp/api/" + path, "", "", wall(), this->ms).body));
    return d;
  }
  // Un segundo: el clima informa, el master corre y el Tasmota contesta sus sondeos. Las órdenes quedan sin contestar
  // en `commands` (las contesta `answer`).
  void run(int seconds, float temp_c = 30.0f) {
    char value[96];
    snprintf(value, sizeof(value), R"({"id":"sensor/Temperatura","state":"%g °C","value":%g})",
             static_cast<double>(temp_c), static_cast<double>(temp_c));
    for (int s = 0; s < seconds; s++) {
      this->ms += 1000;
      this->second++;
      SseEvent e;
      e.event = "state";
      e.data = value;
      this->m.on_esphome_event("clima1", e, wall(), this->ms);
      this->m.tick(wall(), this->ms);
      for (const auto &r : this->m.take_outbox()) {
        if (r.device != "ir1") continue;
        if (r.purpose == HttpRequest::Purpose::COMMAND) {
          this->commands.push_back(r);
        } else if (r.purpose == HttpRequest::Purpose::PROBE && r.path.find("Status%202") != std::string::npos) {
          this->status2++;
          this->m.on_response(r, 200,
                              std::string(R"x({"StatusFWR":{"Version":"14.3.0()x") + (this->ir_firmware ? "ir" : "tasmota") +
                                  R"x()","Hardware":"ESP32"}})x",
                              wall(), this->ms);
        } else if (r.purpose == HttpRequest::Purpose::POLL && r.path.find("Status%2010") != std::string::npos) {
          this->m.on_response(r, 200, R"({"StatusSNS":{"Time":"2026-12-06T10:00:00"}})", wall(), this->ms);
        } else if (r.purpose == HttpRequest::Purpose::POLL) {
          this->m.on_response(r, 200, R"({"StatusSTS":{"POWER1":"OFF"}})", wall(), this->ms);
        }
      }
    }
  }
  // El Tasmota mandó el IR: contesta con lo que recibió, como el real.
  void answer(const HttpRequest &r) {
    const std::string decoded = command_json(r);
    this->m.on_response(r, 200, R"({"IRHVAC":)" + decoded + "}", wall(), this->ms);
  }
  static std::string command_json(const HttpRequest &r) {
    // /cm?cmnd=IRHVAC%20{...}: decodifica el porcentaje.
    const std::string q = r.path.substr(r.path.find("cmnd=") + 5);
    std::string out;
    for (size_t i = 0; i < q.size(); i++) {
      if (q[i] == '%' && i + 2 < q.size()) {
        out += static_cast<char>(std::stoi(q.substr(i + 1, 2), nullptr, 16));
        i += 2;
      } else {
        out += q[i];
      }
    }
    return out.compare(0, 7, "IRHVAC ") == 0 ? out.substr(7) : out;
  }
  std::vector<std::string> seen() {
    std::vector<std::string> out;
    const auto d = get("devices");
    for (JsonObjectConst x : d["devices"].as<JsonArrayConst>())
      if (x["id"] == "ir1")
        for (JsonVariantConst e : x["seen"].as<JsonArrayConst>()) out.push_back(e.as<std::string>());
    return out;
  }
  bool confirm() {
    return post("devices/confirm",
                R"({"id":"ir1","kind":"aire","links":[{"entity":"IRHVAC","key":"ir1/aire","role":"aire","protection":false}]})")
               .status == 200;
  }
};

bool has(const std::vector<std::string> &v, const std::string &x) {
  for (const auto &e : v)
    if (e == x) return true;
  return false;
}

}  // namespace

TEST_CASE("irhvac: un Tasmota IR suma IRHVAC al inventario y admite el rol Aire; uno común no") {
  Irhvac comun;
  comun.ir_firmware = false;
  comun.run(3);
  CHECK(comun.status2 >= 1);
  CHECK(!has(comun.seen(), "IRHVAC"));
  // Ya sabe que no es IR: no vuelve a preguntar.
  const int antes = comun.status2;
  comun.run(25);
  CHECK_EQ(comun.status2, antes);

  Irhvac ir;
  ir.run(3);
  CHECK(has(ir.seen(), "IRHVAC"));
  CHECK(ir.confirm());
  ir.run(2);
  const auto st = ir.get("state");
  CHECK_EQ(st["aire"]["output"].as<std::string>(), std::string("ir1/aire"));
  CHECK_EQ(st["aire"]["equipment"]["via"].as<std::string>(), std::string("irhvac"));
  CHECK(st["aire"]["equipment"]["assumed"].as<bool>());
  // Sin marca no está configurado y no sale nada.
  CHECK(!st["aire"]["equipment"]["configured"].as<bool>());
  CHECK(ir.commands.empty());
}

TEST_CASE("irhvac: con la marca, la página Aire manda IRHVAC en frío, ventilador Auto, y el 200 queda como estado asumido") {
  Irhvac ir;
  ir.run(3);
  CHECK(ir.confirm());
  CHECK_EQ(ir.post("aire/equipment", R"({"device":"ir1","protocol":"NO_EXISTE"})").status, 400);
  CHECK_EQ(ir.post("aire/equipment", R"({"device":"ir1","protocol":"MIDEA"})").status, 200);
  const auto vendors = ir.get("aire/vendors");
  CHECK(vendors["vendors"].size() >= 60U);
  CHECK_EQ(ir.post("settings", R"({"aire":{"mode":"fixed","fixed_day_c":24,"fixed_night_c":24}})").status, 200);
  ir.run(3);
  CHECK(!ir.commands.empty());
  if (ir.commands.empty()) return;
  const HttpRequest r = ir.commands.front();
  CHECK_EQ(Irhvac::command_json(r),
           std::string(R"({"Vendor":"MIDEA","Power":"On","Mode":"Cool","FanSpeed":"Auto","Temp":24})"));
  CHECK(r.assumed);
  CHECK(wants_response(r));
  const auto st = ir.get("state");
  CHECK(st["aire"]["equipment"]["configured"].as<bool>());
  CHECK_EQ(st["aire"]["equipment"]["vendor"].as<std::string>(), std::string("MIDEA"));
  ir.answer(r);
  ir.run(1);
  const auto st2 = ir.get("state");
  CHECK_NEAR(st2["aire"]["setpoint"].as<float>(), 24.0, 1e-4);
  bool on = false;
  for (JsonObjectConst o : st2["outputs"].as<JsonArrayConst>())
    if (o["key"] == "ir1/aire") on = o["reported"]["on"] | false;
  CHECK(on);
  // Con el estado asumido no se repite la orden.
  const size_t sent = ir.commands.size();
  ir.run(20);
  CHECK_EQ(ir.commands.size(), sent);
}

TEST_CASE("irhvac: Manual en calor sale por /manual; con un climate/ también, manda el climate/ y el aviso nombra al IRHVAC") {
  Irhvac ir;
  ir.run(3);
  CHECK(ir.confirm());
  CHECK_EQ(ir.post("aire/equipment", R"({"device":"ir1","protocol":"GREE"})").status, 200);
  CHECK_EQ(ir.post("manual", R"({"output":"ir1/aire","on":true,"mode":"heat","temp":21})").status, 200);
  ir.run(3);
  CHECK(!ir.commands.empty() && Irhvac::command_json(ir.commands.back()) ==
                                    R"({"Vendor":"GREE","Power":"On","Mode":"Heat","FanSpeed":"Auto","Temp":21})");
  CHECK_EQ(ir.post("manual", R"({"output":"ir1/aire","on":false})").status, 200);
  ir.run(3);
  CHECK(!ir.commands.empty() && Irhvac::command_json(ir.commands.back()) ==
                                    R"({"Vendor":"GREE","Power":"Off","Mode":"Off","FanSpeed":"Auto"})");

  ir.m.on_discovered(DriverKind::ESPHOME, "192.168.1.21", "cp-potencia", false, ir.ms);
  CHECK_EQ(ir.post("devices/confirm",
                   R"({"id":"cp-potencia","new_id":"potencia1","kind":"potencia","links":[{"entity":"climate/Aire","key":"potencia1/aire","role":"aire","protection":false}]})")
               .status,
           200);
  ir.run(2);
  const auto st = ir.get("state");
  CHECK_EQ(st["aire"]["output"].as<std::string>(), std::string("potencia1/aire"));
  std::string text;
  const auto alerts = ir.get("alerts");
  for (JsonObjectConst x : alerts["active"].as<JsonArrayConst>())
    if (x["key"] == "aire:varios") text = x["text"] | "";
  CHECK(text.find("Quedan sin control: «ir1/aire»") != std::string::npos);
}
