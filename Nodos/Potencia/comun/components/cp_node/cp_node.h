#pragma once

#include <atomic>
#include <cstdint>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <utility>
#include <vector>

#include "esphome/components/cp_core/hora_nodo.h"
#include "esphome/components/cp_core/node_journal.h"
#include "esphome/components/cp_core/profile.h"
#include "esphome/components/switch/switch.h"
#include "esphome/components/time/real_time_clock.h"
#include "esphome/components/web_server_base/web_server_base.h"
#include "esphome/core/component.h"

namespace esphome::cp_node {

class CpNode : public Component, public AsyncWebHandler {
 public:
  explicit CpNode(web_server_base::WebServerBase *base) : base_(base) {}

  void set_time(time::RealTimeClock *clock) { this->time_ = clock; }
  void set_backup_after(uint32_t ms) { this->backup_after_ms_ = ms; }
  cp::NodeLightAction light_action();
  bool light_can_start() { return this->light_action() == cp::NodeLightAction::MASTER; }
  bool light_keep_on(bool currently_on);
  // Lámparas (ver NodeLight): la decisión con la mano puesta, y las órdenes que llegan a su switch.
  cp::NodeLightAction lamp_action();
  bool lamp_keep_on(bool currently_on);
  void lamp_hand_off();
  bool lamp_hand_on();
  // Si la receta puede tener relés sin confirmar (expansor I2C): falso = algún estado es una duda y no se graba.
  void set_confirmed(std::function<bool()> confirmed) { this->confirmed_ = std::move(confirmed); }
  void add_output(switch_::Switch *output, const std::string &key, const std::string &tipo) {
    this->outputs_.push_back(output);
    this->keys_.push_back(key);
    this->tipos_.push_back(cp::tipo_desde_texto(tipo));
  }

  void setup() override;
  void loop() override;
  void on_shutdown() override;
  void dump_config() override;
  float get_setup_priority() const override { return setup_priority::WIFI - 1.0f; }

  // Corren en la tarea httpd: sólo tocan atómicos y el búfer del latido.
  bool canHandle(AsyncWebServerRequest *request) const override;
  void handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) override;
  void handleRequest(AsyncWebServerRequest *request) override;

 protected:
  cp::WallTime wall_now_(uint32_t now_ms, cp::HoraNodo::Source *source = nullptr) const;
  void load_profile_();
  void save_profile_();
  void load_hora_();
  void save_hora_(int64_t epoch_s);
  void load_calefactores_();
  void save_calefactores_();
  void setup_journal_();
  void drain_journal_(bool coverage = false);
  void save_journal_();
  void publish_journal_();

  std::unique_ptr<cp::NodeJournal> journal_;
  std::vector<std::string> journal_entities_;
  struct JournalEvent { uint32_t ms, mask; };
  // Callbacks de switch y handlers pueden venir de otra tarea: sólo encolan/copían bajo este mutex.
  std::mutex journal_mutex_;
  std::vector<JournalEvent> journal_events_;
  uint32_t journal_mask_{0}, journal_stored_revision_{0};
  bool journal_gap_{false}, journal_store_ok_{true};
  std::string journal_for_web_;
  std::string heartbeat_reply_{"{\"ok\":true}"};  // con el firmware desde setup()

  web_server_base::WebServerBase *base_;
  time::RealTimeClock *time_{nullptr};
  uint32_t backup_after_ms_{cp::kDefaultBackupAfterMs};
  std::vector<switch_::Switch *> outputs_;
  std::vector<std::string> keys_;
  std::vector<cp::Tipo> tipos_;
  std::function<bool()> confirmed_;

  std::unique_ptr<cp::Profile> profile_;
  std::unique_ptr<cp::NodeBackup> backup_;
  cp::HoraNodo hora_;
  uint32_t last_tick_ms_{0};
  cp::SaveTrigger save_trigger_;
  cp::NodeMode last_mode_{cp::NodeMode::NORMAL};

  // Del handler al loop. La hora del latido (epoch) se deja antes que el contador, como el uptime.
  std::atomic<uint32_t> heartbeat_count_{0};
  std::atomic<uint32_t> heartbeat_ms_{0};
  std::atomic<uint32_t> heartbeat_epoch_{0};  // 0 = el latido no trajo hora
  std::atomic<bool> heartbeat_est_{true};
  std::atomic<int32_t> heartbeat_light_off_in_s_{-1};
  std::atomic<int32_t> heartbeat_light_on_in_s_{-1};
  std::atomic<int32_t> heartbeat_light_on_s_{-1};
  uint32_t heartbeat_seen_count_{0};
  // Los calefactores que nombró el último latido que dijo cuáles son.
  std::mutex calefactores_mutex_;
  bool llegaron_calefactores_{false};
  cp::Calefactores latido_calefactores_;
  std::atomic<uint8_t> mode_for_web_{0};
  // Body del latido, sólo en la tarea httpd.
  char body_[192]{};
  size_t body_len_{0};
  bool body_overflow_{false};
};

}  // namespace esphome::cp_node
