#include "master.h"

namespace cp {

void Master::bind_alert_history_() {
  this->room_.alerts().on_history_changed([this]() { this->save_alert_history_(); });
}

void Master::load_alert_history_() {
  if (this->store_ != nullptr) {
    std::string raw;
    JsonDocument saved;
    if (this->store_->read_status("avisos", raw) == StoreRead::FOUND && !deserializeJson(saved, raw) &&
        saved["v"].as<int>() == 1 && saved["history"].is<JsonArrayConst>()) {
      std::vector<Alerts::Event> history;
      bool valid = true;
      for (JsonObjectConst item : saved["history"].as<JsonArrayConst>()) {
        if (!item["key"].is<const char *>() || !item["text"].is<const char *>() ||
            !item["at_ms"].is<uint32_t>() || !item["epoch"].is<int64_t>() || !item["active"].is<bool>() ||
            !item["ref"].is<const char *>() || !item["device"].is<const char *>() || !item["back"].is<const char *>()) {
          valid = false;
          break;
        }
        history.push_back({item["key"].as<std::string>(), item["text"].as<std::string>(),
                           item["at_ms"].as<uint32_t>(), item["epoch"].as<int64_t>(), item["active"].as<bool>(),
                           item["ref"].as<std::string>(), item["device"].as<std::string>(), item["back"].as<std::string>()});
      }
      if (valid) {
        this->room_.alerts().restore_history(history);
        this->alert_snapshot_loaded_ = true;
      }
    }
  }
  // El historial vuelve incluso sin hora ni SD. Restaurarlo no vuelve a abrir avisos ni manda Telegram.
  this->bind_alert_history_();
}

void Master::save_alert_history_() {
  if (this->store_ == nullptr) return;
  JsonDocument saved;
  saved["v"] = 1;
  auto history = saved["history"].to<JsonArray>();
  for (const auto &event : this->room_.alerts().history()) {
    auto item = history.add<JsonObject>();
    item["key"] = event.key;
    item["text"] = event.text;
    item["at_ms"] = event.at_ms;
    item["epoch"] = event.epoch_s;
    item["active"] = event.active;
    item["ref"] = event.ref;
    item["device"] = event.device;
    item["back"] = event.back;
  }
  std::string raw;
  serializeJson(saved, raw);
  this->store_->save("avisos", raw);
}

}  // namespace cp
