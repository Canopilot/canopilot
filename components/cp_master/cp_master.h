#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/semphr.h>
#include <mdns.h>

#include "esphome/components/cp_core/master.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"
#include "api_job_lifecycle.h"

namespace esphome::cp_master {

// Config en NVS: namespace propio "canopilot", un blob por sección con byte de versión (T5).
class NvsStore : public cp::Store {
 public:
  bool load(const std::string &section, std::string &data) override;
  cp::StoreRead read_status(const std::string &section, std::string &data) override;
  bool save(const std::string &section, const std::string &data) override;
};

// Datos en la SD: un CSV por día (ARQUITECTURA §4.7). Sin SD montada no escribe nada.
class SdLog : public cp::DataLog {
 public:
  void set_room(const std::string &room) override { this->room_ = room; }
  bool mount(int cs, int mosi, int miso, int clk);
  bool mounted() const { return this->mounted_; }
  void append(const cp::LogRecord &record) override;
  bool read_day(int32_t day, const ReadCallback &callback) override;
  bool ready() const override { return this->mounted_ && this->csv_.pending() == 0; }
  bool saved() override { return this->mounted_ && this->csv_.kept(); }
  Unsaved unsaved() const override { return {this->csv_.pending(), this->csv_.lost()}; }

 private:
  bool mounted_{false};
  std::string room_{cp::kFactoryRoomId};
  // Escribe el loop: con una tarjeta que falla prueba cada 30 s, y lo atrasado entra de a pocas filas.
  cp::CsvWriter csv_{{32 * 1024, 30000, 8}};
};

// Hora del celular cuando no hay SNTP (§4.8).
class EspClockSetter : public cp::ClockSetter {
 public:
  void set_epoch(int64_t epoch_s) override;
};

// Red WiFi nueva desde ajustes: save_wifi_sta la guarda y el loop reinicia 2 s después (después de que
// la respuesta salió), porque save_wifi_sta no reconecta si ya hay conexión (wifi_component.cpp @2026.11.3).
class EspWifiSaver : public cp::WifiSaver {
 public:
  void save_wifi(const std::string &ssid, const std::string &password) override;
  bool reboot_due(uint32_t now_ms) const { return this->reboot_pending_ && now_ms - this->saved_ms_ >= 2000; }

 private:
  bool reboot_pending_{false};
  uint32_t saved_ms_{0};
};

// Pedido de la web: la tarea httpd lo deja en cola y espera; el loop lo resuelve (T2).
struct ApiJob {
  std::string method;
  std::string path;
  std::string query;
  std::string body;
  std::string authorization;  // header Authorization tal cual llegó
  bool page{false};           // pedido de la página: el loop sólo decide si hay que pedir contraseña
  cp::ApiResponse response;
  uint8_t *file{nullptr};  // export CSV: buffer leído de la SD en el loop
  size_t file_len{0};
  SemaphoreHandle_t done{nullptr};
  std::atomic<unsigned> references{2};  // httpd + loop; ambos sueltan su referencia
  std::atomic<int> state{API_JOB_PENDING};  // pendiente, resuelto, abandonado o ejecución iniciada
};

struct NetJob {
  cp::HttpRequest request;
};

struct NetDone {
  cp::HttpRequest request;
  int status;
  std::string body;
};

struct SseItem {
  std::string device;
  cp::SseEvent event;
  uint32_t connection{0};  // sube una vez por HTTP 200; 0 = no es un stream seguido
  uint32_t endpoint_revision;  // la del equipo al abrir el stream: Master descarta lo de un endpoint anterior
};

class CpMaster;

// Una conexión /events a un nodo ESPHome, en su propia tarea, con reconexión (T9).
struct SseStream {
  CpMaster *owner;
  std::string device;
  std::string host;
  uint16_t port;
  std::string user;
  std::string password;
  uint32_t endpoint_revision;
  bool confirmed{false};
  uint32_t generation{0};  // Master::streams_generation al abrirlo: restaurar un respaldo lo reabre
  std::atomic<bool> stop{false};
  std::atomic<bool> running{false};
  // "retry:" del último servidor que lo mandó (0 = ninguno) y conexiones seguidas sin datos.
  unsigned long server_retry_ms{0};
  uint32_t failures{0};
  uint32_t connection{0};  // conexiones HTTP 200 de este stream; lo captura el parser
};

class CpMaster : public Component, public AsyncWebHandler {
 public:
  explicit CpMaster(web_server_base::WebServerBase *base) : base_(base) {}

  void set_time(time::RealTimeClock *clock) { this->time_ = clock; }
  void set_sd_pins(int cs, int mosi, int miso, int clk) {
    this->sd_cs_ = cs;
    this->sd_mosi_ = mosi;
    this->sd_miso_ = miso;
    this->sd_clk_ = clk;
  }

  void setup() override;
  void loop() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::WIFI - 1.0f; }

  // Tarea httpd.
  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleRequest(AsyncWebServerRequest *request) override;
  void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) override;
  bool isRequestHandlerTrivial() const override { return false; }

  // Tareas de red.
  void post_sse(SseItem *item);
  void post_net_done(NetDone *done);

 protected:
  cp::WallTime wall_now_() const;
  void poll_mdns_();
  void sync_streams_();
  void run_api_job_(ApiJob *job, const cp::WallTime &wall, uint32_t now_ms);
  static void finish_api_job_(ApiJob *job, bool completed);
  static void release_api_job_(ApiJob *job);
  bool timeout_api_job_(AsyncWebServerRequest *request, ApiJob *job);
  static void net_task_(void *arg);
  static void sse_task_(void *arg);
  static void sntp_task_(void *arg);

  web_server_base::WebServerBase *base_;
  time::RealTimeClock *time_{nullptr};
  int sd_cs_{-1};
  int sd_mosi_{-1};
  int sd_miso_{-1};
  int sd_clk_{-1};

  NvsStore store_;
  SdLog sd_log_;
  EspClockSetter clock_setter_;
  EspWifiSaver wifi_saver_;
  std::unique_ptr<cp::Master> master_;

  QueueHandle_t api_queue_{nullptr};
  QueueHandle_t net_queue_{nullptr};   // órdenes, latidos, sondas y Telegram: salen primero
  QueueHandle_t poll_queue_{nullptr};  // sondeos de Shelly y Tasmota: sólo si no hay nada más
  QueueHandle_t net_done_queue_{nullptr};
  QueueHandle_t sse_queue_{nullptr};
  std::vector<SseStream *> streams_;

  uint32_t last_tick_ms_{0};
  uint32_t last_streams_ms_{0};
  mdns_search_once_t *mdns_search_{nullptr};
  uint8_t mdns_service_{0};
  uint32_t mdns_last_ms_{0};
  bool mdns_started_{false};

  std::string body_;  // handleBody junta el cuerpo; httpd atiende un pedido por vez
  std::atomic<uint32_t> dropped_{0};
};

}  // namespace esphome::cp_master
