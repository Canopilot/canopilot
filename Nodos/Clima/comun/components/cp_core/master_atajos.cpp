#include "master.h"
#include "master_internal.h"

namespace cp {

using namespace detail;
using namespace master_detail;

namespace {

// Tope de un atajo: la web acepta hasta 1440 min.
constexpr int64_t kShortcutMaxS = 1440 * 60;

}  // namespace

void Master::load_shortcut_() {
  std::string data;
  if (this->store_ == nullptr) return;
  const auto corrupt = [this]() {
    this->report_config_("shortcut", "registro de atajo ilegible; CO2 pausado hasta Stop");
    this->shortcut_until_ = std::numeric_limits<int64_t>::max();
    this->shortcut_ = SavedShortcut{"registro-ilegible", "Registro ilegible", 1, {{"co2", "off", 0}}};
  };
  const StoreRead status = this->store_->read_status("shortcut", data);
  if (status == StoreRead::READ_FAILED) { corrupt(); return; }
  JsonDocument doc;
  if (status == StoreRead::ABSENT) {
    // Solo migración de disco: las órdenes y el estado públicos usan un único mecanismo.
    const StoreRead legacy = this->store_->read_status("presence", data);
    if (legacy == StoreRead::ABSENT) return;
    if (legacy == StoreRead::READ_FAILED || deserializeJson(doc, data) ||
        !doc["until_epoch"].is<int64_t>() || doc["until_epoch"].is<bool>() || doc["until_epoch"].as<int64_t>() < 0 ||
        !doc["pause_extractors"].is<bool>() || !doc["pause_irrigation"].is<bool>()) { corrupt(); return; }
    this->shortcut_ = default_shortcuts().front();
    if (doc["pause_extractors"].as<bool>()) this->shortcut_.actions.push_back({"extractor", "off", 0});
    if (doc["pause_irrigation"].as<bool>()) this->shortcut_.actions.push_back({"riego", "off", 0});
    this->shortcut_until_ = doc["until_epoch"].as<int64_t>();
    if (!this->save_shortcut_()) this->report_config_("shortcut", "no se pudo guardar la migración de presencia");
    return;
  }
  if (deserializeJson(doc, data) || !doc["until_epoch"].is<int64_t>() || doc["until_epoch"].is<bool>() ||
      doc["until_epoch"].as<int64_t>() < 0) { corrupt(); return; }
  const int64_t until = doc["until_epoch"].as<int64_t>();
  if (until > 0) {
    JsonDocument list; list["shortcuts"].to<JsonArray>().add(doc.as<JsonObjectConst>());
    std::vector<SavedShortcut> parsed;
    std::string error;
    if (!read_shortcuts(list.as<JsonObjectConst>(), parsed, error)) { corrupt(); return; }
    this->shortcut_ = parsed.front();
    if (!doc["normal_levels"].isUnbound()) {
      if (!doc["normal_levels"].is<JsonObjectConst>()) { corrupt(); return; }
      for (JsonPairConst pair : doc["normal_levels"].as<JsonObjectConst>()) {
        const auto value = pair.value();
        if (!value.is<float>() || value.is<bool>() || !std::isfinite(value.as<float>()) ||
            value.as<float>() < 0 || value.as<float>() > 100) { corrupt(); return; }
        this->shortcut_normal_levels_[pair.key().c_str()] = value.as<float>();
      }
      this->shortcut_levels_loaded_ = true;
    }
  }
  this->shortcut_until_ = until;
  // El uptime anterior no sobrevive al reboot: esperar hora real para vencer el snapshot.
  this->shortcut_end_set_ = false;
  this->shortcut_end_ms_ = 0;
}

bool Master::save_shortcut_() {
  JsonDocument saved;
  write_shortcut_definition(saved.to<JsonObject>(), this->shortcut_);
  saved["until_epoch"] = this->shortcut_until_;
  auto levels = saved["normal_levels"].to<JsonObject>();
  for (const auto &entry : this->room_.normal_levels()) levels[entry.first] = entry.second;
  const bool persisted = this->store_ != nullptr && this->store_->save("shortcut", to_json(saved));
  if (persisted) this->shortcut_normal_levels_ = this->room_.normal_levels();
  return persisted;
}

bool Master::shortcut_active_(const WallTime &wall, uint32_t now_ms) const {
  if (this->shortcut_until_ <= 0) return false;
  if (this->shortcut_until_ == std::numeric_limits<int64_t>::max()) return true;
  if (wall.valid && !wall.est) return wall.epoch_s < this->shortcut_until_;
  return !this->shortcut_end_set_ || static_cast<int32_t>(this->shortcut_end_ms_ - now_ms) > 0;
}

void Master::update_shortcut_(const WallTime &wall, uint32_t now_ms) {
  const bool finite = this->shortcut_until_ > 0 && this->shortcut_until_ != std::numeric_limits<int64_t>::max();
  const bool expired_by_clock = wall.valid && !wall.est && wall.epoch_s >= this->shortcut_until_;
  const bool expired_by_uptime = this->shortcut_end_set_ && static_cast<int32_t>(this->shortcut_end_ms_ - now_ms) <= 0;
  if (finite && (expired_by_clock || expired_by_uptime)) {
    this->shortcut_until_ = 0; this->shortcut_end_set_ = false;
    if (!this->save_shortcut_()) this->report_config_("shortcut", "vencido en RAM; no se pudo guardar el fin del atajo");
  }
  if (finite && !expired_by_clock && !expired_by_uptime && !this->shortcut_end_set_ &&
      wall.valid && !wall.est && wall.epoch_s >= 0) {
    const int64_t left = std::min<int64_t>(this->shortcut_until_ - wall.epoch_s, kShortcutMaxS);
    this->shortcut_end_ms_ = now_ms + static_cast<uint32_t>(left * 1000);
    this->shortcut_end_set_ = true;
  }
  const bool active = this->shortcut_active_(wall, now_ms);
  this->room_.set_shortcut(active ? this->shortcut_.id : "", this->shortcut_.name,
                           active ? this->shortcut_.actions : std::vector<ShortcutAction>{}, now_ms,
                           this->shortcut_end_set_ ? std::optional<uint32_t>(this->shortcut_end_ms_) : std::nullopt);
  // La vigencia sale del sello de cada orden (activación y plazo), no del texto de su causa.
  this->outbox_.erase(std::remove_if(this->outbox_.begin(), this->outbox_.end(), [&](const HttpRequest &r) {
    return r.purpose == HttpRequest::Purpose::COMMAND &&
        (this->drop_blocked_command_(r) || !r.shortcut_current(now_ms));  // el OFF de CO2 ya decidido sale igual
  }), this->outbox_.end());
  this->zigbee_.discard_if([&](const Command &command) { return !this->room_.command_allowed(command) || !command.current(now_ms); });
  // Solo escribe si cambió el brillo normal; un eco del porcentaje impuesto no es un cambio normal.
  if (active && this->room_.normal_levels() != this->shortcut_normal_levels_) this->save_shortcut_();
}

void Master::write_shortcut_(JsonObject root, const WallTime &wall, uint32_t now_ms) const {
  const bool active = this->shortcut_active_(wall, now_ms);
  root["active"] = active;
  root["id"] = active ? this->shortcut_.id : "";
  root["name"] = active ? this->shortcut_.name : "";
  if (active && !this->shortcut_.icon.empty()) root["icon"] = this->shortcut_.icon;
  auto actions = root["actions"].to<JsonArray>();
  if (active) for (const auto &action : this->shortcut_.actions) {
    auto item = actions.add<JsonObject>(); item["target"] = action.target; item["do"] = action.action;
    if (shortcut_sets_level(action)) item["percent"] = action.percent;
  }
  if (active && this->shortcut_until_ != std::numeric_limits<int64_t>::max()) root["until_epoch"] = this->shortcut_until_;
  else root["until_epoch"] = nullptr;
  if (!active) root["remaining_s"] = 0;
  else if (!wall.valid || wall.est || this->shortcut_until_ == std::numeric_limits<int64_t>::max()) root["remaining_s"] = nullptr;
  else root["remaining_s"] = active ? this->shortcut_until_ - wall.epoch_s : 0;
}

}  // namespace cp
