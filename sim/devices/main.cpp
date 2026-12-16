// Canopilot — equipos falsos para el simulador.
//   ESPHome: REST (switch, light, climate) + SSE /events con volcado inicial y ping, y cp_node emulado
//            con el mismo respaldo de 48 h de cp_core (latido POST /cp/hb, modo en GET /cp/node).
//   Shelly:  GET /rpc/Shelly.GetStatus, /rpc/Switch.GetStatus?id=N y /rpc/Switch.Set?id=N&on=true.
//   Tasmota: GET /cm?cmnd=Status%2010 | Status%2011 | PowerN%20On|Off.
//   Cámara:  GET / devuelve un JPEG por pedido (FakeCamera).
// Control del simulador en cada equipo: POST /sim/set?entity=sensor/Humedad%20clima_sht4x_44&value=80 y GET /sim/state.
// Firmware (ESPHome): entidad update «Firmware» como la del firmware de fábrica, en 0.10.0 y al día. POST
// /sim/update?version=X pone otra versión en el sitio; POST /update/Firmware/install la instala y el nodo se reinicia.
// Con &fail=1, la próxima instalación falla como un md5 viejo: vuelve a UPDATE AVAILABLE sin reiniciarse.
// --deriva SEMILLA: los equipos de clima se mueven solos (ver FakeEsphome::derivar); sin el flag quedan fijos,
// que es lo que esperan los tests.
//
// Uso: cp_fake_devices --esphome riego1:9101:riego --esphome clima1:9102:clima --shelly enchufe1:9201
//                      --tasmota tasmota1:9301 [--speed N] [--bind 0.0.0.0] [--latido-adelanto-ms N] [--deriva N]
//                      --camera cam1:9401 [--state DIR_EXISTENTE]
// Perfiles de --esphome: clima, clima-co2 (un Clima con SCD41 y buzzer), riego, potencia-s3, potencia-tiempos y, si no se nombra otro,
// potencia.
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstdio>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <random>
#include <set>
#include <string>
#include <thread>
#include <vector>

#include <ArduinoJson.h>

#include "clock.h"
#include "profile.h"
#include "proto_esphome.h"
#include "../mingw_atomicity.h"

#include "httplib.h"
#include "zigbee.h"

namespace {

double g_speed = 1.0;
std::filesystem::path g_state;  // preferencias persistentes opcionales, separadas por puerto
std::string g_bind = "0.0.0.0";  // --bind: el e2e usa 127.0.0.1 para que Windows no pregunte por el firewall
uint32_t g_latido_adelanto_ms = 0;  // --latido-adelanto-ms N: el latido queda N ms por delante del próximo tick (0 = como antes)
bool g_deriva = false;              // --deriva SEMILLA: clima que se mueve solo, reproducible con la misma semilla
uint32_t g_semilla = 0;
const auto g_start = std::chrono::steady_clock::now();

uint32_t sim_millis() {
  const double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - g_start).count() * g_speed;
  return static_cast<uint32_t>(static_cast<uint64_t>(s * 1000.0));
}

cp::WallTime sim_wall() {
  cp::WallTime w;
  const int64_t epoch = static_cast<int64_t>(std::time(nullptr)) + static_cast<int64_t>(sim_millis() / 1000U);
  const std::time_t t = static_cast<std::time_t>(epoch);
  std::tm local{};
#ifdef _WIN32
  localtime_s(&local, &t);
#else
  localtime_r(&t, &local);
#endif
  w.valid = true;
  w.epoch_s = epoch;
  w.sec_of_day = local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
  w.day = cp::days_from_civil(local.tm_year + 1900, static_cast<uint32_t>(local.tm_mon + 1),
                              static_cast<uint32_t>(local.tm_mday));
  return w;
}

std::string url_decode(const std::string &s) {
  std::string out;
  for (size_t i = 0; i < s.size(); i++) {
    if (s[i] == '%' && i + 2 < s.size()) {
      out.push_back(static_cast<char>(std::stoi(s.substr(i + 1, 2), nullptr, 16)));
      i += 2;
    } else {
      out.push_back(s[i] == '+' ? ' ' : s[i]);
    }
  }
  return out;
}

// ---- ESPHome falso -----------------------------------------------------------------------------

struct Entity {
  std::string domain;  // switch, binary_sensor, sensor, light, climate, number
  std::string name;
  float value{0.0f};  // sensor y number: valor; switch/light/binary: 0/1
  int brightness{255};
  std::string mode{"OFF"};  // climate
  float target{24.0f};
  float min_value{0.0f}, max_value{0.0f};  // number
  float step{1.0f};                        // number: paso por entidad (Espera entre lámparas va de a 0,5)
  std::string unit;                        // number y sensor
  bool config{false};                      // switch/number con entity_category config (un ajuste, no una salida)
  bool irrigation_zone{false};
  bool zone_cut{false};
  uint32_t zone_opened_ms{0};
  std::string text;
  std::vector<std::string> options;
};

class FakeEsphome {
 public:
  FakeEsphome(std::string id, int port, const std::string &profile)
      : id_(std::move(id)), port_(port), rng_(g_semilla ^ static_cast<uint32_t>(std::hash<std::string>{}(id_))) {
    this->project_ = profile == "aire" ? "canopilot.aire" : profile == "riego" ? "canopilot.riego"
                     : profile == "clima" || profile == "clima-co2" ? "canopilot.clima" : "canopilot.potencia";
    if (profile == "aire") {
      this->add("switch", "Aire");
      this->add("sensor", "Salida del aire", 18.5f, "\xC2\xB0" "C");
      this->add_number("Consigna", 24, 18, 28, "\xC2\xB0" "C");
      // Sin flash: cada arranque vuelve en «Sin elegir», como un nodo real cortado antes de grabar (~70 s).
      this->add("select", "Protocolo");
      this->entities_.back().text = "Sin elegir";
      this->entities_.back().options = {"Sin elegir", "BGH", "Midea IR", "Coolix"};
      this->add("select", "Tipo");
      this->entities_.back().text = "Frío";
      this->entities_.back().options = {"Frío", "Frío y calor"};
      for (const char *name : {"Prender", "Apagar", "Mínima", "Máxima", "Calor", "Buscar", "¡Ese!", "Cancelar"})
        this->add("button", name);
      this->add("text_sensor", "Candidatos");
      this->entities_.back().text = R"({"estado":"idle","candidatos":[],"protocolo":"","paso":0,"total":3})";
    } else if (profile == "riego") {
      this->add("switch", "Bomba");
      this->add("switch", "Zona 1");
      this->entities_.back().irrigation_zone = true;
      this->add("switch", "Zona 2");
      this->entities_.back().irrigation_zone = true;
      this->add("binary_sensor", "Flujo");
      if (!g_state.empty()) this->zone_max_path_ = g_state / ("riego-" + std::to_string(port) + ".txt");
      const float maximum = this->read_zone_max();
      this->add_number("Zona max abierta", maximum, 0.0f, 604800.0f, "s");
      this->add_number("Zona min abierta", 30.0f, 30.0f, 3600.0f, "s");
      this->add_number("Bomba max", 600.0f, 1.0f, 3600.0f, "s");
      this->add_number("Bomba descanso", 1440.0f, 0.0f, 7200.0f, "s");
      // Como Nodos/Riego/riego.yaml: tilde de configuración, apagada de fábrica.
      this->add("switch", "Flotantes instalados");
      this->entities_.back().config = true;
    } else if (profile == "clima" || profile == "clima-co2") {
      this->add("sensor", "Temperatura clima_sht4x_44", 24.0f, "\xC2\xB0" "C");
      this->add("sensor", "Humedad clima_sht4x_44", 55.0f, "%");
      this->add("sensor", "Luz clima_bh1750_23", 30000.0f, "lx");
      if (profile == "clima-co2") {
        // Como Nodos/Clima con un SCD41 y el buzzer, sin el botón de calibrar: la lectura con el nombre del catálogo y
        // la alarma de evacuación, que decide el nodo.
        this->add("sensor", "CO2 clima_scd4x_62", 900.0f, "ppm");
        this->add("binary_sensor", "Alarma CO2");
      }
    } else if (profile == "potencia-s3") {
      // Espejo de Nodos/Potencia/potencia-s3.yaml: tres salidas nombradas, dos relés numerados y el escalonado de lámparas
      // (un tilde de configuración, prendido de fábrica, y la espera entre lámparas, de a medio segundo).
      this->add("switch", "Luces");
      this->add("switch", "Escalonar l\xC3\xA1mparas", 1.0f);
      this->entities_.back().config = true;
      this->add("switch", "L\xC3\xA1mparas");
      this->add("switch", "Valvula CO2");
      this->add("switch", "Salida 6");
      this->add("switch", "Salida 8");
      this->add_number("Espera entre l\xC3\xA1mparas", 2.0f, 0.5f, 30.0f, "s", 0.5f);
      this->add_number("CO2 tope por hora", 120.0f, 1.0f, 3600.0f, "s");  // como potencia-s3.yaml
      this->add_number("CO2 pulso m\xC3\xA1ximo", 30.0f, 1.0f, 600.0f, "s");
      // Salida 6 = compresor (piso de 180 s), como la Salida 1 del perfil potencia; Salida 8 = libre, como la Salida 2.
      this->add_number("Salida 6 min apagado", 300.0f, 180.0f, 7200.0f, "s");
      this->add_number("Salida 6 min prendido", 300.0f, 0.0f, 7200.0f, "s");
      this->add_number("Salida 6 max prendido", 0.0f, 0.0f, 86400.0f, "s");
      this->add_number("Salida 6 descanso", 900.0f, 0.0f, 7200.0f, "s");
      this->add_number("Salida 8 min apagado", 0.0f, 0.0f, 7200.0f, "s");
      this->add_number("Salida 8 min prendido", 0.0f, 0.0f, 7200.0f, "s");
      this->add_number("Salida 8 max prendido", 0.0f, 0.0f, 86400.0f, "s");
      this->add_number("Salida 8 descanso", 0.0f, 0.0f, 7200.0f, "s");
    } else if (profile == "potencia-tiempos") {
      // Dos salidas con todos los ajustes de cp-salida.yaml: contacto, los cuatro tiempos y el piso apagado que los carga.
      for (const std::string n : {"5", "6"}) {
        this->add("switch", "Salida " + n);
        this->add("switch", "Salida " + n + " NC");
        this->entities_.back().config = true;
        this->add_number("Salida " + n + " piso apagado", 0.0f, 0.0f, 180.0f, "s", 180.0f);
        this->add_number("Salida " + n + " min prendido", 0.0f, 0.0f, 7200.0f, "s");
        this->add_number("Salida " + n + " min apagado", 0.0f, 0.0f, 7200.0f, "s");
        this->add_number("Salida " + n + " max prendido", 0.0f, 0.0f, 86400.0f, "s");
        this->add_number("Salida " + n + " descanso", 0.0f, 0.0f, 7200.0f, "s");
      }
    } else {
      this->add("switch", "Salida 1");
      this->add("switch", "Salida 2");
      this->add("switch", "Valvula CO2");  // como potencia.yaml: la válvula sólo se confirma en esta entidad
      this->add("light", "Luces dim");
      this->add("climate", "Aire");
      this->add_number("Rampa luces", 60.0f, 5.0f, 3600.0f, "s");  // como Nodos/Potencia/potencia.yaml
      this->add_number("CO2 tope por hora", 120.0f, 1.0f, 3600.0f, "s");  // ídem
      this->add_number("CO2 pulso m\xC3\xA1ximo", 30.0f, 1.0f, 600.0f, "s");
      // Salida 1 = compresor del deshumidificador (piso de 180 s); Salida 2 = libre, sin protecciones.
      this->add_number("Salida 1 min apagado", 300.0f, 180.0f, 7200.0f, "s");
      this->add_number("Salida 1 min prendido", 300.0f, 0.0f, 7200.0f, "s");
      this->add_number("Salida 1 max prendido", 0.0f, 0.0f, 86400.0f, "s");
      this->add_number("Salida 1 descanso", 900.0f, 0.0f, 7200.0f, "s");
      this->add_number("Salida 2 min apagado", 0.0f, 0.0f, 7200.0f, "s");
      this->add_number("Salida 2 min prendido", 0.0f, 0.0f, 7200.0f, "s");
      this->add_number("Salida 2 max prendido", 0.0f, 0.0f, 86400.0f, "s");
      this->add_number("Salida 2 descanso", 0.0f, 0.0f, 7200.0f, "s");
    }
    std::vector<std::string> outputs;
    for (const auto &e : this->entities_) {
      if (e.domain == "switch" && !e.config)  // un switch de configuración no es una salida del nodo
        outputs.push_back(e.domain + "/" + e.name);
    }
    this->profile_ = std::make_unique<cp::Profile>(outputs);
    this->backup_ = std::make_unique<cp::NodeBackup>(this->profile_.get());
  }

  void run() {
    httplib::Server &s = this->server_;
    // GET REST devuelve el mismo JSON que state SSE, sin ejecutar una orden.
    s.Get(R"(/(switch|light|fan|climate)/(.+))", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      Entity *e = this->find(req.matches[1], url_decode(req.matches[2]));
      if (e == nullptr) { res.status = 404; return; }
      const std::string event = this->event_for(*e);
      const size_t start = event.find("data: ") + 6;
      res.set_content(event.substr(start, event.size() - start - 4), "application/json");
    });
    s.Post(R"(/(switch|light|fan)/(.+)/(turn_on|turn_off|toggle))", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      Entity *e = this->find(req.matches[1], url_decode(req.matches[2]));
      if (e == nullptr) {
        res.status = 404;
        return;
      }
      const std::string action = req.matches[3];
      this->set_output(*e, action == "turn_on" || (action == "toggle" && e->value <= 0.5f), sim_millis());
      if (req.has_param("brightness"))
        e->brightness = std::stoi(req.get_param_value("brightness"));
      this->commands_++;
      this->publish(*e);
    });
    // Como NumberCall de ESPHome: el valor se recorta a min/max, sin error.
    s.Post(R"(/number/(.+)/set)", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      Entity *e = this->find("number", url_decode(req.matches[1]));
      if (e == nullptr || !req.has_param("value")) {
        res.status = e == nullptr ? 404 : 400;
        return;
      }
      const float value = std::clamp(std::stof(req.get_param_value("value")), e->min_value, e->max_value);
      if (e->name == "Zona max abierta" && !this->save_zone_max(value)) { res.status = 500; return; }
      e->value = value;
      this->setting_commands_++;
      this->publish(*e);
      // Como cp-salida.yaml: escribir el piso reemplaza los cuatro tiempos de esa salida.
      const size_t suffix = e->name.rfind(" piso apagado");
      if (suffix == std::string::npos) return;
      const std::string output = e->name.substr(0, suffix);
      const bool on = value >= 180.0f;
      const std::pair<const char *, float> times[] = {{" min prendido", on ? 300.0f : 0.0f}, {" min apagado", on ? 300.0f : 0.0f},
                                                      {" max prendido", 0.0f}, {" descanso", on ? 900.0f : 0.0f}};
      for (const auto &[name, seconds] : times) {
        Entity *t = this->find("number", output + name);
        if (t == nullptr) continue;
        t->value = seconds;
        this->publish(*t);
      }
    });
    s.Post(R"(/select/(.+)/set)", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      Entity *e = this->find("select", url_decode(req.matches[1]));
      if (!e || !req.has_param("option")) { res.status = e ? 400 : 404; return; }
      const std::string option = req.get_param_value("option");
      if (std::find(e->options.begin(), e->options.end(), option) == e->options.end()) { res.status = 400; return; }
      e->text = option;
      this->publish(*e);
    });
    s.Post(R"(/button/(.+)/press)", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      const std::string name = url_decode(req.matches[1]);
      if (!this->find("button", name)) { res.status = 404; return; }
      Entity *search = this->find("text_sensor", "Candidatos");
      if (!search) return;
      if (name == "Buscar") search->text = R"({"estado":"running","candidatos":[],"protocolo":"BGH","paso":1,"total":3})";
      else if (name == "¡Ese!" && search->text.find("\"running\"") != std::string::npos) {
        search->text = R"({"estado":"found","candidatos":["BGH"],"protocolo":"BGH","paso":1,"total":3})";
        Entity *protocol = this->find("select", "Protocolo");
        protocol->text = "BGH";
        this->publish(*protocol);
      }
      else if (name == "Cancelar") search->text = R"({"estado":"cancelled","candidatos":[],"protocolo":"","paso":0,"total":3})";
      else return;
      this->publish(*search);
    });
    s.Post(R"(/climate/(.+)/set)", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      Entity *e = this->find("climate", url_decode(req.matches[1]));
      if (e == nullptr) {
        res.status = 404;
        return;
      }
      if (req.has_param("mode"))
        e->mode = req.get_param_value("mode");
      if (req.has_param("target_temperature"))
        e->target = std::stof(req.get_param_value("target_temperature"));
      this->commands_++;
      this->climate_commands_++;
      this->publish(*e);
    });
    // Como web_server + http_request update: install sólo hace algo con una versión disponible, y contesta 200 igual.
    s.Post("/update/Firmware/install", [this](const httplib::Request &, httplib::Response &) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      if (this->fw_state_ != "UPDATE AVAILABLE" || this->fw_phase_ != FwPhase::IDLE) return;
      this->fw_installs_++;
      this->fw_state_ = "INSTALLING";
      this->fw_phase_ = FwPhase::INSTALLING;
      this->fw_phase_at_ = sim_millis() + kFwFlashMs;
      this->publish_firmware();
    });
    s.Post("/sim/update", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      if (!req.has_param("version") || this->fw_phase_ != FwPhase::IDLE) { res.status = 400; return; }
      this->fw_latest_ = req.get_param_value("version");
      this->fw_fail_ = req.get_param_value("fail") == "1";
      this->fw_state_ = this->fw_latest_ == this->fw_current_ ? "NO UPDATE" : "UPDATE AVAILABLE";
      this->publish_firmware();
    });
    // Reiniciándose no contesta nada (salvo el control del simulador).
    s.set_pre_routing_handler([this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      if (this->fw_phase_ != FwPhase::DOWN || req.path.rfind("/sim/", 0) == 0)
        return httplib::Server::HandlerResponse::Unhandled;
      res.status = 503;
      return httplib::Server::HandlerResponse::Handled;
    });
    s.Post("/cp/hb", [this](const httplib::Request &, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      // Con el millis del último tick, como el loop de ESPHome: un latido "adelantado" haría dar la vuelta a
      // ms_since en el tick siguiente y el nodo entraría en respaldo con el master vivo.
      // Con --latido-adelanto-ms, el latido queda N ms por delante del PRÓXIMO tick (tick_ms_ + 1000): es lo que
      // hace un latido tomado después de now en cp_node; el nodo tiene que quedarse en normal igual.
      const uint32_t stamp = g_latido_adelanto_ms > 0 ? this->tick_ms_ + 1000 + g_latido_adelanto_ms : this->tick_ms_;
      this->backup_->heartbeat(stamp);
      // Como cp_node: el latido contesta con el firmware (Equipos lo muestra); la versión es la de la entidad update.
      res.set_content(R"({"ok":true,"fw":{"project":"canopilot.sim","version":")" + this->fw_current_ +
                          R"(","esphome":"sim","built":1790000000}})",
                      "application/json");
    });
    s.Get("/cp/node", [this](const httplib::Request &, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      // Como cp_node: «project» dice el tipo del nodo (el alta por IP lo nombra con eso). El latido sigue con canopilot.sim.
      res.set_content(std::string("{\"mode\":\"") + cp::to_string(this->backup_->mode()) + "\",\"outputs\":" +
                          std::to_string(this->profile_->outputs().size()) + ",\"project\":\"" + this->project_ + "\"}",
                      "application/json");
    });
    s.Post("/sim/set", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      const std::string entity = req.get_param_value("entity");
      const size_t slash = entity.find('/');
      Entity *e = slash == std::string::npos ? nullptr : this->find(entity.substr(0, slash), entity.substr(slash + 1));
      if (e == nullptr) {
        res.status = 404;
        return;
      }
      e->value = std::stof(req.get_param_value("value"));
      this->publish(*e);
    });
    s.Get("/sim/state", [this](const httplib::Request &, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      JsonDocument doc;
      doc["id"] = this->id_;
      doc["mode"] = cp::to_string(this->backup_->mode());
      doc["commands"] = this->commands_;
      doc["climate_commands"] = this->climate_commands_;
      doc["setting_commands"] = this->setting_commands_;
      doc["firmware"] = this->fw_current_;
      doc["installs"] = this->fw_installs_;
      JsonObject ents = doc["entities"].to<JsonObject>();
      for (const auto &e : this->entities_) {
        if (e.domain == "climate")
          ents[e.domain + "/" + e.name] = e.mode;
        else
          ents[e.domain + "/" + e.name] = e.value;
      }
      std::string body;
      serializeJson(doc, body);
      res.set_content(body, "application/json");
    });
    s.Get("/events", [this](const httplib::Request &, httplib::Response &res) {
      auto sub = std::make_shared<Subscriber>();
      {
        std::lock_guard<std::mutex> lock(this->mutex_);
        sub->queue.push_back("retry: 30000\r\nid: 1\r\nevent: ping\r\ndata: {\"title\":\"" + this->id_ + "\"}\r\n\r\n");
        for (const auto &e : this->entities_)
          sub->queue.push_back(this->event_for(e, true));
        sub->queue.push_back(this->firmware_event(true));
        this->subs_.insert(sub);
      }
      res.set_chunked_content_provider("text/event-stream", [this, sub](size_t, httplib::DataSink &sink) {
        std::unique_lock<std::mutex> lock(this->mutex_);
        this->cv_.wait_for(lock, std::chrono::milliseconds(500), [&]() { return !sub->queue.empty() || sub->closed; });
        if (sub->closed) return false;  // el nodo se reinició: el stream se corta
        while (!sub->queue.empty()) {
          const std::string chunk = sub->queue.front();
          sub->queue.pop_front();
          lock.unlock();
          if (!sink.write(chunk.data(), chunk.size())) {
            std::lock_guard<std::mutex> relock(this->mutex_);
            this->subs_.erase(sub);
            return false;
          }
          lock.lock();
        }
        return true;
      });
    });

    std::thread([this]() { this->loop(); }).detach();
    std::printf("esphome falso %s en %s:%d\n", this->id_.c_str(), g_bind.c_str(), this->port_);
    std::fflush(stdout);
    s.listen(g_bind, this->port_);
  }

 private:
  std::filesystem::path zone_max_path_;
  float read_zone_max() const {
    if (this->zone_max_path_.empty()) return 0.0f;
    std::ifstream input(this->zone_max_path_);
    float maximum = 0.0f;
    if (!(input >> maximum) || !std::isfinite(maximum) || maximum < 0.0f || maximum > 604800.0f) return 0.0f;
    return maximum;
  }
  bool save_zone_max(float maximum) const {
    if (this->zone_max_path_.empty()) return true;
    auto temporary = this->zone_max_path_;
    temporary += ".tmp";
    std::ofstream output(temporary, std::ios::trunc);
    output << maximum << '\n';
    output.close();
    if (!output) return false;
#ifdef _WIN32
    return MoveFileExW(temporary.c_str(), this->zone_max_path_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    std::error_code error;
    std::filesystem::rename(temporary, this->zone_max_path_, error);
    return !error;
#endif
  }

  struct Subscriber {
    std::deque<std::string> queue;
    bool closed{false};
  };

  // Entidad update «Firmware» (update_json_ @2026.8.2): value es la versión del sitio; el volcado suma current_version.
  // Recién arrancado, hasta consultar el sitio, update_info está vacía: value y current_version van vacíos.
  std::string firmware_event(bool detail_all) const {
    JsonDocument doc;
    doc["id"] = "update/Firmware";
    doc["state"] = this->fw_state_;
    doc["value"] = this->fw_checked_ ? this->fw_latest_ : std::string();
    if (detail_all) {
      doc["current_version"] = this->fw_checked_ ? this->fw_current_ : std::string();
      doc["title"] = this->fw_checked_ ? std::string("Canopilot") : std::string();
      doc["summary"] = "";
      doc["release_url"] = "";
    }
    std::string data;
    serializeJson(doc, data);
    return "event: state\r\ndata: " + data + "\r\n\r\n";
  }

  void publish_firmware() {
    const std::string ev = this->firmware_event(false);
    for (const auto &sub : this->subs_)
      sub->queue.push_back(ev);
    this->cv_.notify_all();
  }

  // Instalar: kFwFlashMs grabando (INSTALLING), se reinicia y queda kFwDownMs sin contestar; vuelve con la versión nueva
  // y kFwCheckMs después consulta el sitio. Cada paso en tiempo simulado. Si tenía que fallar, tras grabar vuelve a
  // UPDATE AVAILABLE en el mismo stream.
  void step_firmware(uint32_t now) {
    if (this->fw_phase_ == FwPhase::IDLE || static_cast<int32_t>(now - this->fw_phase_at_) < 0) return;
    if (this->fw_phase_ == FwPhase::INSTALLING && this->fw_fail_) {
      this->fw_fail_ = false;
      this->fw_state_ = "UPDATE AVAILABLE";
      this->fw_phase_ = FwPhase::IDLE;
      this->publish_firmware();
    } else if (this->fw_phase_ == FwPhase::INSTALLING) {
      for (const auto &sub : this->subs_) sub->closed = true;
      this->subs_.clear();
      this->cv_.notify_all();
      this->fw_current_ = this->fw_latest_;
      this->fw_checked_ = false;
      this->fw_state_ = "UNKNOWN";
      this->fw_phase_ = FwPhase::DOWN;
      this->fw_phase_at_ = now + kFwDownMs;
    } else if (this->fw_phase_ == FwPhase::DOWN) {
      this->fw_phase_ = FwPhase::BOOTED;
      this->fw_phase_at_ = now + kFwCheckMs;
    } else {
      this->fw_checked_ = true;
      this->fw_state_ = this->fw_latest_ == this->fw_current_ ? "NO UPDATE" : "UPDATE AVAILABLE";
      this->fw_phase_ = FwPhase::IDLE;
      this->publish_firmware();
    }
  }

  void add(const std::string &domain, const std::string &name, float value = 0.0f, const std::string &unit = "") {
    Entity e;
    e.domain = domain;
    e.name = name;
    e.value = value;
    e.unit = unit;
    this->entities_.push_back(e);
  }

  void add_number(const std::string &name, float value, float min_value, float max_value, const std::string &unit,
                  float step = 1.0f) {
    this->add("number", name, value);
    Entity &e = this->entities_.back();
    e.min_value = min_value;
    e.max_value = max_value;
    e.step = step;
    e.unit = unit;
    e.config = true;
  }

  Entity *find(const std::string &domain, const std::string &name) {
    for (auto &e : this->entities_) {
      if (e.domain == domain && e.name == name)
        return &e;
    }
    return nullptr;
  }

  // Formato de 2026.8: id "domain/Nombre" (web-api/index.mdx).
  // detail_all: el volcado inicial al abrir /events (list_entities.cpp:81 @2026.8.2). Los estados que siguen
  // van sin detalle: en un climate, sin min_temp/max_temp/step.
  std::string event_for(const Entity &e, bool detail_all = false) const {
    JsonDocument doc;
    doc["id"] = e.domain + "/" + e.name;
    if (e.domain == "sensor") {
      doc["value"] = e.value;
      doc["state"] = std::to_string(e.value);
      if (detail_all && !e.unit.empty())  // sensor_json_ @2026.8.2: uom sólo en el volcado inicial
        doc["uom"] = e.unit;
    } else if (e.domain == "number") {
      doc["value"] = e.value;
      doc["state"] = std::to_string(e.value);
      if (detail_all) {  // como web_server: límites como texto, paso como número, categoría config = 1
        char limit[32];
        snprintf(limit, sizeof(limit), "%g", static_cast<double>(e.min_value));
        doc["min_value"] = std::string(limit);
        snprintf(limit, sizeof(limit), "%g", static_cast<double>(e.max_value));
        doc["max_value"] = std::string(limit);
        doc["step"] = e.step;
        doc["uom"] = e.unit;
        doc["entity_category"] = 1;
      }
    } else if (e.domain == "select" || e.domain == "text_sensor" || e.domain == "button") {
      doc["state"] = e.text;
      if (detail_all) {
        doc["entity_category"] = e.domain == "text_sensor" ? 2 : 1;
        if (e.domain == "select") {
          auto options = doc["option"].to<JsonArray>();
          for (const auto &option : e.options) options.add(option);
        }
      }
    } else if (e.domain == "climate") {
      doc["mode"] = e.mode;
      doc["target_temperature"] = e.target;
      doc["state"] = e.mode;
      if (detail_all) {
        doc["min_temp"] = "16";  // como heatpumpir: límites como texto y paso como número
        doc["max_temp"] = "30";
        doc["step"] = 1;
      }
    } else {
      doc["value"] = e.value > 0.5f;
      doc["state"] = e.value > 0.5f ? "ON" : "OFF";
      if (e.domain == "light")
        doc["brightness"] = e.brightness;
      if (detail_all && e.domain == "switch" && e.config)
        doc["entity_category"] = 1;
    }
    std::string data;
    serializeJson(doc, data);
    return "event: state\r\ndata: " + data + "\r\n\r\n";
  }

  void publish(const Entity &e) {
    const std::string ev = this->event_for(e);
    for (const auto &sub : this->subs_)
      sub->queue.push_back(ev);
    this->cv_.notify_all();
  }

  void set_output(Entity &e, bool on, uint32_t now) {
    if (e.irrigation_zone) {
      if (!on) e.zone_cut = false;
      else if (e.value <= 0.5f) {
        if (e.zone_cut || this->find("number", "Zona max abierta")->value < 1.0f) return;
        e.zone_opened_ms = now;
      }
    }
    e.value = on ? 1.0f : 0.0f;
  }

  void cut_irrigation_at_limit(uint32_t now) {
    const Entity *maximum = this->find("number", "Zona max abierta");
    if (maximum == nullptr) return;
    const float minimum = this->find("number", "Zona min abierta")->value;
    const uint32_t limit = static_cast<uint32_t>(std::max({30.0f, minimum, maximum->value})) * 1000U;
    for (auto &zone : this->entities_) {
      if (!zone.irrigation_zone || zone.value <= 0.5f || now - zone.zone_opened_ms < limit) continue;
      Entity &pump = *this->find("switch", "Bomba");
      if (pump.value > 0.5f) {
        pump.value = 0.0f;
        this->publish(pump);
      }
      zone.value = 0.0f;
      zone.zone_cut = true;
      this->publish(zone);
    }
  }

  // Un tick por segundo simulado: ping cada 10 s y el respaldo de 48 h sobre los switches.
  void loop() {
    uint32_t last_tick = 0;
    uint32_t last_ping = 0;
    uint32_t last_publish = 0;
    for (;;) {
      std::this_thread::sleep_for(std::chrono::milliseconds(20));
      const uint32_t now = sim_millis();
      std::lock_guard<std::mutex> lock(this->mutex_);
      // Como un sensor de ESPHome con update_interval de 30 s: republica aunque no cambie.
      if (now - last_publish >= 30000) {
        last_publish = now;
        for (const auto &e : this->entities_) {
          if (e.domain == "sensor" || e.domain == "binary_sensor")
            this->publish(e);
        }
      }
      if (now - last_ping >= 10000) {
        last_ping = now;
        for (const auto &sub : this->subs_)
          sub->queue.push_back("event: ping\r\ndata: {}\r\n\r\n");
        this->cv_.notify_all();
      }
      while (now - last_tick >= 1000) {
        last_tick += 1000;
        std::vector<bool> states;
        std::vector<Entity *> switches;
        for (auto &e : this->entities_) {
          if (e.domain == "switch" && !e.config) {  // el respaldo del nodo sólo toca sus salidas, no el tilde de configuración
            states.push_back(e.value > 0.5f);
            switches.push_back(&e);
          }
        }
        const cp::WallTime wall = sim_wall();
        for (const auto &cmd : this->backup_->tick(wall, last_tick, states)) {
          this->set_output(*switches[cmd.output], cmd.on, now);
          this->publish(*switches[cmd.output]);
        }
        this->cut_irrigation_at_limit(now);
        this->step_firmware(now);
        this->mover_co2();
        if (g_deriva)
          this->derivar(wall.sec_of_day);
        this->tick_ms_ = last_tick;
      }
    }
  }

  // Un paso por segundo simulado de Ornstein-Uhlenbeck: vuelve a una media con ruido, sin escaparse. La temperatura
  // sigue un día suave (21 °C a las 3, 26 °C a las 15) con ±0,4 °C de ruido; la humedad va al revés que la
  // temperatura (2 % por grado) con ±2 %. Recortadas a valores de sala. Lo que deje /sim/set es el nuevo punto de
  // partida: la deriva vuelve a la media desde ahí en unos 20-30 min.
  // El CO2 del Clima ronda los 900 ppm con unos ppm de ruido, como un sensor real, haya --deriva o no: un número que
  // no se mueve es, para el guardián del master, un sensor trabado.
  void mover_co2() {
    if (Entity *co2 = this->find("sensor", "CO2 clima_scd4x_62")) {
      std::normal_distribution<float> ruido(0.0f, 1.0f);
      co2->value = std::clamp(co2->value + (900.0f - co2->value) / 600.0f + 0.5f * ruido(this->rng_), 600.0f, 1500.0f);
    }
  }

  void derivar(int sec_of_day) {
    Entity *t = this->find("sensor", "Temperatura clima_sht4x_44"), *rh = this->find("sensor", "Humedad clima_sht4x_44");
    if (t == nullptr || rh == nullptr)
      return;
    std::normal_distribution<float> ruido(0.0f, 1.0f);
    const float dia = std::sin(6.2831853f * static_cast<float>(sec_of_day - 9 * 3600) / 86400.0f);
    const float media_t = 23.5f + 2.5f * dia;
    t->value = std::clamp(t->value + (media_t - t->value) / 1800.0f + 0.0133f * ruido(this->rng_), 16.0f, 34.0f);
    const float media_rh = 60.0f - 2.0f * (t->value - 23.5f);
    rh->value = std::clamp(rh->value + (media_rh - rh->value) / 1200.0f + 0.082f * ruido(this->rng_), 30.0f, 90.0f);
  }

  std::string id_;
  int port_;
  std::string project_;  // lo que dice GET /cp/node, por perfil
  std::mt19937 rng_;
  httplib::Server server_;
  std::mutex mutex_;
  uint32_t tick_ms_{0};  // millis del último tick (con mutex_)
  int climate_commands_{0};
  int setting_commands_{0};
  std::condition_variable cv_;
  std::vector<Entity> entities_;
  std::set<std::shared_ptr<Subscriber>> subs_;
  std::unique_ptr<cp::Profile> profile_;
  std::unique_ptr<cp::NodeBackup> backup_;
  int commands_{0};
  enum class FwPhase { IDLE, INSTALLING, DOWN, BOOTED };
  static constexpr uint32_t kFwFlashMs = 3000, kFwDownMs = 90000, kFwCheckMs = 10000;
  std::string fw_current_{"0.10.0"}, fw_latest_{"0.10.0"}, fw_state_{"NO UPDATE"};
  bool fw_checked_{true}, fw_fail_{false};
  FwPhase fw_phase_{FwPhase::IDLE};
  uint32_t fw_phase_at_{0};
  int fw_installs_{0};
};

// ---- Shelly y Tasmota falsos -------------------------------------------------------------------

class FakeShelly {
 public:
  FakeShelly(std::string id, int port) : id_(std::move(id)), port_(port) {}
  void run() {
    this->server_.Get("/rpc/Switch.GetStatus", [this](const httplib::Request &, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      res.set_content(this->switch_json_(), "application/json");
    });
    // Shelly.GetStatus: todos los componentes; acá sólo el switch:0 (más sys, como el equipo real).
    this->server_.Get("/rpc/Shelly.GetStatus", [this](const httplib::Request &, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      res.set_content("{\"sys\":{\"uptime\":1000},\"switch:0\":" + this->switch_json_() + "}", "application/json");
    });
    this->server_.Get("/rpc/Switch.Set", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      const bool was = this->on_;
      this->on_ = req.get_param_value("on") == "true";
      this->commands_++;
      res.set_content(std::string("{\"was_on\":") + (was ? "true" : "false") + "}", "application/json");
    });
    this->server_.Get("/sim/state", [this](const httplib::Request &, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      res.set_content(std::string("{\"on\":") + (this->on_ ? "true" : "false") + ",\"commands\":" +
                          std::to_string(this->commands_) + "}",
                      "application/json");
    });
    std::printf("shelly falso %s en %s:%d\n", this->id_.c_str(), g_bind.c_str(), this->port_);
    std::fflush(stdout);
    this->server_.listen(g_bind, this->port_);
  }

 private:
  // Mismos campos que el ejemplo oficial de Switch.GetStatus (docs Gen2).
  std::string switch_json_() const {
    return std::string("{\"id\":0,\"source\":\"WS_in\",\"output\":") + (this->on_ ? "true" : "false") +
           ",\"apower\":" + (this->on_ ? "35.2" : "0") + ",\"voltage\":225.9,\"current\":0,\"aenergy\":{\"total\":" +
           std::to_string(this->energy_) + ",\"by_minute\":[0,0,0],\"minute_ts\":1654511972}}";
  }

  std::string id_;
  int port_;
  httplib::Server server_;
  std::mutex mutex_;
  bool on_{false};
  double energy_{11.679};
  int commands_{0};
};

// Perfil "ir": firmware tasmota-ir (Status 2 dice «(ir)») que acepta IRHVAC y guarda el último estado pedido. No hay
// lectura del control remoto, como en el equipo real.
class FakeTasmota {
 public:
  FakeTasmota(std::string id, int port, const std::string &profile = "")
      : id_(std::move(id)), port_(port), ir_(profile == "ir") {}
  void run() {
    this->server_.Get("/cm", [this](const httplib::Request &req, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      const std::string cmnd = req.get_param_value("cmnd");
      if (cmnd == "Status 10") {
        res.set_content("{\"StatusSNS\":{\"Time\":\"2026-09-13T10:00:00\",\"SHT3X\":{\"Temperature\":" +
                            std::to_string(this->temp_) + ",\"Humidity\":" + std::to_string(this->rh_) + "},\"TempUnit\":\"C\"}}",
                        "application/json");
      } else if (cmnd == "Status 2") {
        res.set_content(std::string("{\"StatusFWR\":{\"Version\":\"14.3.0(") + (this->ir_ ? "ir" : "tasmota") +
                            ")\",\"BuildDateTime\":\"2024-10-08T10:00:00\",\"Hardware\":\"ESP32\"}}",
                        "application/json");
      } else if (this->ir_ && cmnd.rfind("IRHVAC ", 0) == 0 && cmnd.size() > 8 && cmnd[7] == '{' && cmnd.back() == '}') {
        this->irhvac_ = cmnd.substr(7);
        this->commands_++;
        res.set_content("{\"IRHVAC\":" + this->irhvac_ + "}", "application/json");
      } else if (cmnd == "Status 11") {
        res.set_content(std::string("{\"StatusSTS\":{\"POWER1\":\"") + (this->relays_[0] ? "ON" : "OFF") +
                            "\",\"POWER2\":\"" + (this->relays_[1] ? "ON" : "OFF") + "\"}}",
                        "application/json");
      } else if (cmnd.rfind("PulseTime", 0) == 0 && cmnd.size() >= 10 && (cmnd[9] == '1' || cmnd[9] == '2')) {
        const int relay = cmnd[9] - '1';
        if (cmnd.size() > 11 && cmnd[10] == ' ')
          this->pulse_[relay] = std::stoi(cmnd.substr(11));
        res.set_content("{\"" + cmnd.substr(0, 10) + "\":{\"Set\":" + std::to_string(this->pulse_[relay]) +
                            ",\"Remaining\":0}}", "application/json");
      } else if (cmnd.rfind("Power", 0) == 0 && cmnd.size() >= 9) {
        const int relay = cmnd[5] - '1';
        const bool on = cmnd.find(" On") != std::string::npos;
        if (relay >= 0 && relay < 2) {
          this->relays_[relay] = on;
          this->commands_++;
        }
        res.set_content("{\"POWER" + std::to_string(relay + 1) + "\":\"" + (on ? "ON" : "OFF") + "\"}", "application/json");
      } else {
        res.status = 400;
      }
    });
    this->server_.Get("/sim/state", [this](const httplib::Request &, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      res.set_content(std::string("{\"POWER1\":") + (this->relays_[0] ? "true" : "false") + ",\"POWER2\":" +
                          (this->relays_[1] ? "true" : "false") + ",\"commands\":" + std::to_string(this->commands_) +
                          ",\"irhvac\":" + (this->irhvac_.empty() ? std::string("null") : this->irhvac_) + "}",
                      "application/json");
    });
    std::printf("tasmota falso %s en %s:%d\n", this->id_.c_str(), g_bind.c_str(), this->port_);
    std::fflush(stdout);
    this->server_.listen(g_bind, this->port_);
  }

 private:
  std::string id_;
  int port_;
  httplib::Server server_;
  std::mutex mutex_;
  bool ir_;
  std::string irhvac_;  // último IRHVAC recibido (JSON); vacío si ninguno
  bool relays_[2]{false, false};
  int pulse_[2]{0, 0};
  float temp_{25.0f};
  float rh_{60.0f};
  int commands_{0};
};

// Cámara falsa: GET / devuelve un JPEG por pedido. Los tres cuadros (JPEG 48x36) rotan para que el visor vea cambios.
constexpr uint8_t kCamaraCuadro0[748] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x10, 0x0B, 0x0C, 0x0E, 0x0C, 0x0A, 0x10,
    0x0E, 0x0D, 0x0E, 0x12, 0x11, 0x10, 0x13, 0x18, 0x28, 0x1A, 0x18, 0x16, 0x16, 0x18, 0x31, 0x23,
    0x25, 0x1D, 0x28, 0x3A, 0x33, 0x3D, 0x3C, 0x39, 0x33, 0x38, 0x37, 0x40, 0x48, 0x5C, 0x4E, 0x40,
    0x44, 0x57, 0x45, 0x37, 0x38, 0x50, 0x6D, 0x51, 0x57, 0x5F, 0x62, 0x67, 0x68, 0x67, 0x3E, 0x4D,
    0x71, 0x79, 0x70, 0x64, 0x78, 0x5C, 0x65, 0x67, 0x63, 0xFF, 0xDB, 0x00, 0x43, 0x01, 0x11, 0x12,
    0x12, 0x18, 0x15, 0x18, 0x2F, 0x1A, 0x1A, 0x2F, 0x63, 0x42, 0x38, 0x42, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0xFF, 0xC0,
    0x00, 0x11, 0x08, 0x00, 0x24, 0x00, 0x30, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xFF, 0xC4, 0x00, 0x1F, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05,
    0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21,
    0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23,
    0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17,
    0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A,
    0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99,
    0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7,
    0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5,
    0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1,
    0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFF, 0xC4, 0x00, 0x1F, 0x01, 0x00, 0x03,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x11, 0x00,
    0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00,
    0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13,
    0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15,
    0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26, 0x27,
    0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88,
    0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6,
    0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4,
    0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9,
    0xFA, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0xA5,
    0x45, 0x7A, 0x6D, 0x61, 0x78, 0xBF, 0xFE, 0x41, 0x71, 0x7F, 0xD7, 0x61, 0xFF, 0x00, 0xA0, 0xB5,
    0x60, 0xE9, 0xD9, 0x5E, 0xE7, 0xA9, 0x4F, 0x17, 0xCF, 0x25, 0x1E, 0x5D, 0xCE, 0x3E, 0x8A, 0x28,
    0xAC, 0xCE, 0xD0, 0xA2, 0x8A, 0x28, 0x03, 0xD3, 0x6B, 0x0B, 0xC5, 0xFF, 0x00, 0xF2, 0x0B, 0x8B,
    0xFE, 0xBB, 0x0F, 0xFD, 0x05, 0xA8, 0xFF, 0x00, 0x84, 0xAE, 0xC7, 0xFE, 0x79, 0x5C, 0xFF, 0x00,
    0xDF, 0x2B, 0xFE, 0x35, 0x9B, 0xAE, 0xEB, 0x76, 0xDA, 0x95, 0x92, 0x43, 0x0A, 0x4A, 0xAC, 0xB2,
    0x06, 0x25, 0xC0, 0x03, 0x18, 0x23, 0xB1, 0xF7, 0xAD, 0xE5, 0x24, 0xD1, 0xE4, 0xD1, 0xA3, 0x52,
    0x35, 0x13, 0x68, 0xC1, 0xA2, 0x8A, 0x2B, 0x03, 0xD6, 0x0A, 0x28, 0xA2, 0x80, 0x0A, 0x28, 0xA2,
    0x80, 0x0A, 0x28, 0xA2, 0x80, 0x0A, 0x28, 0xA2, 0x80, 0x3F, 0xFF, 0xD9,
};

constexpr uint8_t kCamaraCuadro1[755] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x10, 0x0B, 0x0C, 0x0E, 0x0C, 0x0A, 0x10,
    0x0E, 0x0D, 0x0E, 0x12, 0x11, 0x10, 0x13, 0x18, 0x28, 0x1A, 0x18, 0x16, 0x16, 0x18, 0x31, 0x23,
    0x25, 0x1D, 0x28, 0x3A, 0x33, 0x3D, 0x3C, 0x39, 0x33, 0x38, 0x37, 0x40, 0x48, 0x5C, 0x4E, 0x40,
    0x44, 0x57, 0x45, 0x37, 0x38, 0x50, 0x6D, 0x51, 0x57, 0x5F, 0x62, 0x67, 0x68, 0x67, 0x3E, 0x4D,
    0x71, 0x79, 0x70, 0x64, 0x78, 0x5C, 0x65, 0x67, 0x63, 0xFF, 0xDB, 0x00, 0x43, 0x01, 0x11, 0x12,
    0x12, 0x18, 0x15, 0x18, 0x2F, 0x1A, 0x1A, 0x2F, 0x63, 0x42, 0x38, 0x42, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0xFF, 0xC0,
    0x00, 0x11, 0x08, 0x00, 0x24, 0x00, 0x30, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xFF, 0xC4, 0x00, 0x1F, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05,
    0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21,
    0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23,
    0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17,
    0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A,
    0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99,
    0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7,
    0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5,
    0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1,
    0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFF, 0xC4, 0x00, 0x1F, 0x01, 0x00, 0x03,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x11, 0x00,
    0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00,
    0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13,
    0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15,
    0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26, 0x27,
    0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88,
    0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6,
    0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4,
    0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9,
    0xFA, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0xB3,
    0x45, 0x15, 0xDB, 0xD7, 0x24, 0x21, 0xCC, 0x79, 0x34, 0x68, 0xFB, 0x5B, 0xEB, 0x6B, 0x1C, 0x45,
    0x15, 0xD1, 0x78, 0x87, 0xFE, 0x3C, 0x53, 0xFE, 0xBA, 0x8F, 0xE4, 0x6B, 0x9D, 0xA5, 0x38, 0xF2,
    0xBB, 0x13, 0x56, 0x9F, 0xB3, 0x97, 0x2D, 0xC2, 0x8A, 0x28, 0xA8, 0x32, 0x0A, 0xED, 0xEB, 0x88,
    0xAE, 0x8B, 0xFB, 0x7A, 0xD7, 0xFE, 0x79, 0xCD, 0xF9, 0x0F, 0xF1, 0xAD, 0xA9, 0x49, 0x2B, 0xDC,
    0xEC, 0xC2, 0xCE, 0x30, 0xBF, 0x33, 0x0F, 0x10, 0xFF, 0x00, 0xC7, 0x8A, 0x7F, 0xD7, 0x51, 0xFC,
    0x8D, 0x73, 0xB5, 0xAB, 0xAA, 0xEA, 0x70, 0xDE, 0xDB, 0x2C, 0x71, 0x2C, 0x80, 0x87, 0x0D, 0xF3,
    0x01, 0xE8, 0x7D, 0xFD, 0xEB, 0x2A, 0xA6, 0xA3, 0x4E, 0x5A, 0x19, 0xE2, 0x24, 0xA5, 0x3B, 0xA0,
    0xA2, 0x8A, 0x2B, 0x33, 0x9C, 0x28, 0xA2, 0x8A, 0x00, 0x28, 0xA2, 0x8A, 0x00, 0x28, 0xA2, 0x8A,
    0x00, 0xFF, 0xD9,
};

constexpr uint8_t kCamaraCuadro2[748] = {
    0xFF, 0xD8, 0xFF, 0xE0, 0x00, 0x10, 0x4A, 0x46, 0x49, 0x46, 0x00, 0x01, 0x01, 0x00, 0x00, 0x01,
    0x00, 0x01, 0x00, 0x00, 0xFF, 0xDB, 0x00, 0x43, 0x00, 0x10, 0x0B, 0x0C, 0x0E, 0x0C, 0x0A, 0x10,
    0x0E, 0x0D, 0x0E, 0x12, 0x11, 0x10, 0x13, 0x18, 0x28, 0x1A, 0x18, 0x16, 0x16, 0x18, 0x31, 0x23,
    0x25, 0x1D, 0x28, 0x3A, 0x33, 0x3D, 0x3C, 0x39, 0x33, 0x38, 0x37, 0x40, 0x48, 0x5C, 0x4E, 0x40,
    0x44, 0x57, 0x45, 0x37, 0x38, 0x50, 0x6D, 0x51, 0x57, 0x5F, 0x62, 0x67, 0x68, 0x67, 0x3E, 0x4D,
    0x71, 0x79, 0x70, 0x64, 0x78, 0x5C, 0x65, 0x67, 0x63, 0xFF, 0xDB, 0x00, 0x43, 0x01, 0x11, 0x12,
    0x12, 0x18, 0x15, 0x18, 0x2F, 0x1A, 0x1A, 0x2F, 0x63, 0x42, 0x38, 0x42, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63,
    0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0x63, 0xFF, 0xC0,
    0x00, 0x11, 0x08, 0x00, 0x24, 0x00, 0x30, 0x03, 0x01, 0x22, 0x00, 0x02, 0x11, 0x01, 0x03, 0x11,
    0x01, 0xFF, 0xC4, 0x00, 0x1F, 0x00, 0x00, 0x01, 0x05, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09,
    0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x10, 0x00, 0x02, 0x01, 0x03, 0x03, 0x02, 0x04, 0x03, 0x05,
    0x05, 0x04, 0x04, 0x00, 0x00, 0x01, 0x7D, 0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21,
    0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xA1, 0x08, 0x23,
    0x42, 0xB1, 0xC1, 0x15, 0x52, 0xD1, 0xF0, 0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0A, 0x16, 0x17,
    0x18, 0x19, 0x1A, 0x25, 0x26, 0x27, 0x28, 0x29, 0x2A, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A,
    0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A,
    0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A,
    0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99,
    0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6, 0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7,
    0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4, 0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5,
    0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE1, 0xE2, 0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF1,
    0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9, 0xFA, 0xFF, 0xC4, 0x00, 0x1F, 0x01, 0x00, 0x03,
    0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x01,
    0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0xFF, 0xC4, 0x00, 0xB5, 0x11, 0x00,
    0x02, 0x01, 0x02, 0x04, 0x04, 0x03, 0x04, 0x07, 0x05, 0x04, 0x04, 0x00, 0x01, 0x02, 0x77, 0x00,
    0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71, 0x13,
    0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xA1, 0xB1, 0xC1, 0x09, 0x23, 0x33, 0x52, 0xF0, 0x15,
    0x62, 0x72, 0xD1, 0x0A, 0x16, 0x24, 0x34, 0xE1, 0x25, 0xF1, 0x17, 0x18, 0x19, 0x1A, 0x26, 0x27,
    0x28, 0x29, 0x2A, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3A, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4A, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5A, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6A, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7A, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88,
    0x89, 0x8A, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9A, 0xA2, 0xA3, 0xA4, 0xA5, 0xA6,
    0xA7, 0xA8, 0xA9, 0xAA, 0xB2, 0xB3, 0xB4, 0xB5, 0xB6, 0xB7, 0xB8, 0xB9, 0xBA, 0xC2, 0xC3, 0xC4,
    0xC5, 0xC6, 0xC7, 0xC8, 0xC9, 0xCA, 0xD2, 0xD3, 0xD4, 0xD5, 0xD6, 0xD7, 0xD8, 0xD9, 0xDA, 0xE2,
    0xE3, 0xE4, 0xE5, 0xE6, 0xE7, 0xE8, 0xE9, 0xEA, 0xF2, 0xF3, 0xF4, 0xF5, 0xF6, 0xF7, 0xF8, 0xF9,
    0xFA, 0xFF, 0xDA, 0x00, 0x0C, 0x03, 0x01, 0x00, 0x02, 0x11, 0x03, 0x11, 0x00, 0x3F, 0x00, 0xAD,
    0x45, 0x14, 0x57, 0xBA, 0x70, 0x85, 0x15, 0xE9, 0x35, 0x89, 0xE2, 0xCF, 0xF9, 0x06, 0x47, 0xFF,
    0x00, 0x5D, 0x87, 0xFE, 0x82, 0xD5, 0xC7, 0x0C, 0x57, 0x3C, 0x94, 0x6C, 0x6D, 0x2A, 0x56, 0x57,
    0xB9, 0xC8, 0xD1, 0x45, 0x15, 0xD8, 0x62, 0x14, 0x51, 0x45, 0x00, 0x7A, 0x4D, 0x62, 0x78, 0xB3,
    0xFE, 0x41, 0x91, 0xFF, 0x00, 0xD7, 0x61, 0xFF, 0x00, 0xA0, 0xB5, 0x1F, 0xF0, 0x94, 0x59, 0x7F,
    0xCF, 0x2B, 0x8F, 0xFB, 0xE5, 0x7F, 0xC6, 0xB3, 0xB5, 0xBD, 0x66, 0xDF, 0x51, 0xB3, 0x48, 0x61,
    0x49, 0x55, 0x96, 0x40, 0xD9, 0x70, 0x00, 0xC6, 0x08, 0xEC, 0x7D, 0xEB, 0xCC, 0xA3, 0x46, 0x6A,
    0x69, 0xB4, 0x74, 0xCE, 0x71, 0x71, 0x7A, 0x98, 0x54, 0x51, 0x45, 0x7A, 0x67, 0x30, 0x51, 0x45,
    0x14, 0x00, 0x51, 0x45, 0x14, 0x00, 0x51, 0x45, 0x14, 0x01, 0xFF, 0xD9,
};

struct CuadroCam {
  const uint8_t *datos;
  size_t n;
};
const CuadroCam kCuadrosCamara[] = {
    {kCamaraCuadro0, sizeof(kCamaraCuadro0)},
    {kCamaraCuadro1, sizeof(kCamaraCuadro1)},
    {kCamaraCuadro2, sizeof(kCamaraCuadro2)},
};

class FakeCamera {
 public:
  FakeCamera(std::string id, int port) : id_(std::move(id)), port_(port) {}
  void run() {
    this->server_.Get("/", [this](const httplib::Request &, httplib::Response &res) {
      std::lock_guard<std::mutex> lock(this->mutex_);
      const CuadroCam &c = kCuadrosCamara[this->pedidos_++ % 3];
      res.set_content(std::string(reinterpret_cast<const char *>(c.datos), c.n), "image/jpeg");
    });
    std::printf("camara falsa %s en %s:%d\n", this->id_.c_str(), g_bind.c_str(), this->port_);
    std::fflush(stdout);
    this->server_.listen(g_bind, this->port_);
  }

 private:
  std::string id_;
  int port_;
  httplib::Server server_;
  std::mutex mutex_;
  int pedidos_{0};
};

}  // namespace

int main(int argc, char **argv) {
  // --bind primero: cada equipo arranca apenas se lee su flag, y tiene que escuchar ya en esa dirección.
  for (int i = 1; i + 1 < argc; i += 2) {
    if (std::string(argv[i]) == "--bind")
      g_bind = argv[i + 1];
    if (std::string(argv[i]) == "--state")
      g_state = std::filesystem::u8path(argv[i + 1]);
    if (std::string(argv[i]) == "--latido-adelanto-ms")
      g_latido_adelanto_ms = static_cast<uint32_t>(std::stoul(argv[i + 1]));
    if (std::string(argv[i]) == "--deriva") {
      g_deriva = true;
      g_semilla = static_cast<uint32_t>(std::stoul(argv[i + 1]));
    }
  }
  std::vector<std::thread> threads;
  for (int i = 1; i + 1 < argc; i += 2) {
    const std::string flag = argv[i];
    std::string spec = argv[i + 1];
    if (flag == "--speed") {
      g_speed = std::stod(spec);
      continue;
    }
    if (flag == "--bind" || flag == "--state" || flag == "--latido-adelanto-ms" || flag == "--deriva")
      continue;
    const size_t a = spec.find(':');
    const size_t b = spec.find(':', a + 1);
    const std::string id = spec.substr(0, a);
    const int port = std::stoi(spec.substr(a + 1, b == std::string::npos ? std::string::npos : b - a - 1));
    const std::string profile = b == std::string::npos ? "" : spec.substr(b + 1);
    if (flag == "--esphome") {
      threads.emplace_back([id, port, profile]() { FakeEsphome(id, port, profile).run(); });
    } else if (flag == "--shelly") {
      threads.emplace_back([id, port]() { FakeShelly(id, port).run(); });
    } else if (flag == "--tasmota") {
      threads.emplace_back([id, port, profile]() { FakeTasmota(id, port, profile).run(); });
    } else if (flag == "--camera") {
      threads.emplace_back([id, port]() { FakeCamera(id, port).run(); });
    } else if (flag == "--zigbee") {
      const int admin = profile.empty() ? port + 1 : std::stoi(profile);
      threads.emplace_back([port, admin]() { FakeZigbee(port, admin, g_bind).run(); });
    }
  }
  for (auto &t : threads)
    t.join();
  return 0;
}
