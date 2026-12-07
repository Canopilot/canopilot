#include "master.h"
#include "master_internal.h"

namespace cp {

using namespace detail;

void Master::load_views_() {
  std::string data;
  if (this->store_ == nullptr || !this->store_->load("views", data) || data.empty()) return;
  JsonDocument doc;
  std::string error;
  if (deserializeJson(doc, data) || !read_saved_views(doc["views"], this->views_, error)) {
    this->report_config_("views", "las vistas guardadas no se pueden leer; arrancan vacías");
    return;
  }
  if (!read_saved_screen(doc["pantalla"], this->pantalla_, error))
    this->report_config_("views", "la pantalla guardada no se puede leer; arranca de fábrica");
  if (doc["revision"].is<JsonObjectConst>()) serializeJson(doc["revision"], this->revision_);
}

bool Master::store_views_(const std::vector<std::string> &views, const std::string &pantalla, const std::string &revision) {
  JsonDocument doc;
  write_saved_views(doc["views"].to<JsonArray>(), views);
  if (!pantalla.empty()) doc["pantalla"] = serialized(pantalla);
  if (!revision.empty()) doc["revision"] = serialized(revision);
  return this->store_ == nullptr || this->store_->save("views", to_json(doc));
}

void Master::set_review_(const char *kind, const std::string &device, const WallTime &wall) {
  JsonDocument doc;
  doc["kind"] = kind;
  if (!device.empty()) doc["device"] = device;
  if (wall.valid) doc["epoch"] = wall.epoch_s;
  std::string revision = to_json(doc);
  // Sin poder guardarla, igual se ve hasta reiniciar: el cambio ya está hecho.
  this->store_views_(this->views_, this->pantalla_, revision);
  this->revision_ = std::move(revision);
}

void Master::load_notes_() {
  std::string data;
  if (this->store_ == nullptr || !this->store_->load("notas", data) || data.empty()) return;
  JsonDocument doc;
  if (deserializeJson(doc, data) || !doc["notes"].is<JsonArrayConst>()) {
    this->report_config_("notas", "las notas guardadas no se pueden leer; la lista arranca vacía (el CSV las conserva)");
    return;
  }
  for (JsonObjectConst o : doc["notes"].as<JsonArrayConst>()) {
    if (!o["text"].is<const char *>()) continue;
    SavedNote n;
    if (o["epoch"].is<int64_t>()) n.epoch = o["epoch"].as<int64_t>();
    n.text = o["text"].as<std::string>();
    n.actor = o["actor"] | "web";
    n.phase = o["phase"] | "";
    if (o["phase_day"].is<int32_t>()) n.phase_day = o["phase_day"].as<int32_t>();
    if (o["cycle_day"].is<int32_t>()) n.cycle_day = o["cycle_day"].as<int32_t>();
    this->notes_.push_back(std::move(n));
  }
  while (this->notes_.size() > kNotesKept) this->notes_.pop_front();
}

std::string Master::notes_json_(bool newest_first) const {
  JsonDocument doc;
  JsonArray list = doc["notes"].to<JsonArray>();
  const auto add = [&list](const SavedNote &n) {
    JsonObject o = list.add<JsonObject>();
    if (n.epoch) o["epoch"] = *n.epoch; else o["epoch"] = nullptr;
    o["text"] = n.text; o["actor"] = n.actor; o["phase"] = n.phase;
    if (n.phase_day) o["phase_day"] = *n.phase_day; else o["phase_day"] = nullptr;
    if (n.cycle_day) o["cycle_day"] = *n.cycle_day; else o["cycle_day"] = nullptr;
  };
  if (newest_first) for (auto it = this->notes_.rbegin(); it != this->notes_.rend(); ++it) add(*it);
  else for (const auto &n : this->notes_) add(n);
  if (newest_first) doc["capacity"] = kNotesKept;
  return to_json(doc);
}

}  // namespace cp
