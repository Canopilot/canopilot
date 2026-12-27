#include "cp_node.h"

#include <cinttypes>
#include <cstdio>
#include <cstring>
#include <time.h>

#include <nvs.h>
#include <ArduinoJson.h>

#include "esphome/core/application.h"
#include "esphome/core/defines.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "esphome/core/version.h"

namespace esphome::cp_node {

static const char *const TAG = "cp_node";
static const char *const NVS_NAMESPACE = "cp_node";
static const char *const NVS_KEY = "profile_v1";  // versión en la clave: un formato nuevo no lee el viejo
// Clave aparte del perfil: guardar la hora no cambia el formato del blob ni pierde los 48 h aprendidos.
static const char *const NVS_HORA_KEY = "hora_v1";
static const char *const NVS_JOURNAL_KEY = "journal_v1";
static const char *const NVS_CALEFACTORES_KEY = "calef_v1";  // el texto de «calef» del latido; sin clave, ninguno

void CpNode::setup() {
  this->profile_ = std::make_unique<cp::Profile>(this->keys_);
  this->backup_ = std::make_unique<cp::NodeBackup>(this->profile_.get(), this->backup_after_ms_);
  this->backup_->set_tipos(this->tipos_);
  std::vector<uint32_t> claves;
  for (auto *output : this->outputs_) claves.push_back(cp::clave_salida(std::string(output->get_name())));
  this->backup_->set_claves(std::move(claves));
  this->load_calefactores_();
  this->load_profile_();
  this->load_hora_();
  this->setup_journal_();

  // La respuesta al latido dice con qué firmware corre el nodo: el master lo muestra en Equipos y, como el latido
  // va cada 30 s, se entera solo después de una OTA. Se arma una vez y antes de abrir el servidor: el handler
  // corre en otra tarea y sólo la lee.
  JsonDocument fw;
  fw["ok"] = true;
#ifdef ESPHOME_PROJECT_NAME
  fw["fw"]["project"] = ESPHOME_PROJECT_NAME;
  fw["fw"]["version"] = ESPHOME_PROJECT_VERSION;
#endif
  fw["fw"]["esphome"] = ESPHOME_VERSION;
  fw["fw"]["built"] = static_cast<int64_t>(App.get_build_time());
  this->heartbeat_reply_.clear();
  serializeJson(fw, this->heartbeat_reply_);

  this->base_->init();
  this->base_->add_handler(this);
}

void CpNode::on_shutdown() {
  this->drain_journal_();
  this->save_journal_();
  this->save_profile_();
}

cp::WallTime CpNode::wall_now_(uint32_t now_ms, cp::HoraNodo::Source *source) {
  // La hora la elige HoraNodo (latido del master > SNTP propio > guardada + uptime). Los campos locales
  // salen de la zona horaria del YAML, con o sin hora válida.
  bool rtc_valid = false;
  int64_t rtc_epoch = 0;
  if (this->time_ != nullptr) {
    const ESPTime rtc = this->time_->now();
    rtc_valid = rtc.is_valid();
    rtc_epoch = static_cast<int64_t>(rtc.timestamp);
  }
  const cp::HoraNodo::Hora hora = this->hora_.ahora(now_ms, rtc_valid, rtc_epoch);
  if (source != nullptr) *source = hora.source;
  cp::WallTime wall;
  if (!hora.hay)
    return wall;
  // valid vale con cualquier hora; est marca la estimada, igual que el master.
  wall.valid = true;
  wall.est = !hora.valid;
  wall.epoch_s = hora.epoch_s;
  const time_t t = static_cast<time_t>(hora.epoch_s);
  struct tm local;
  localtime_r(&t, &local);
  wall.sec_of_day = local.tm_hour * 3600 + local.tm_min * 60 + local.tm_sec;
  wall.day = cp::days_from_civil(local.tm_year + 1900, static_cast<uint32_t>(local.tm_mon + 1),
                                 static_cast<uint32_t>(local.tm_mday));
  return wall;
}

cp::NodeLightAction CpNode::light_action() {
  return this->backup_ ? this->backup_->light_action(millis()) : cp::NodeLightAction::OFF;
}

bool CpNode::light_keep_on(bool currently_on) {
  return this->backup_ && this->backup_->light_keep_on(currently_on, millis());
}

cp::NodeLightAction CpNode::lamp_action() {
  return this->backup_ ? this->backup_->light().lamp_action(millis()) : cp::NodeLightAction::OFF;
}

bool CpNode::lamp_keep_on(bool currently_on) {
  return this->backup_ && this->backup_->light().lamp_keep_on(currently_on, millis());
}

void CpNode::lamp_hand_off() {
  if (this->backup_) this->backup_->light().lamp_hand_off(millis());
}

bool CpNode::lamp_hand_on() { return this->backup_ && this->backup_->light().lamp_hand_on(millis()); }

void CpNode::loop() {
  // Orden: contador y latido ANTES que millis(). El handler (otro hilo) guarda heartbeat_ms_ = millis() y
  // despues incrementa el contador (seq_cst). Si el loop ve el incremento, el latido ya fue tomado; y como
  // millis() no retrocede, cualquier latido leido aca es <= now. Leer millis() primero dejaba un latido
  // de hasta 1 ms por delante de now (test tiempo05): ms_since daba ~49,7 dias de silencio.
  const uint32_t count = this->heartbeat_count_.load();
  if (count != this->heartbeat_seen_count_) {
    this->heartbeat_seen_count_ = count;
    const uint32_t latido_ms = this->heartbeat_ms_.load();
    const uint32_t epoch = this->heartbeat_epoch_.load();
    cp::Latido latido;
    latido.hay_epoch = epoch != 0;
    latido.epoch_s = epoch;
    latido.est = this->heartbeat_est_.load();
    latido.light_off_in_s = this->heartbeat_light_off_in_s_.load();
    latido.light_on_in_s = this->heartbeat_light_on_in_s_.load();
    latido.light_on_s = this->heartbeat_light_on_s_.load();
    {
      std::lock_guard<std::mutex> lock(this->calefactores_mutex_);
      latido.hay_calefactores = this->llegaron_calefactores_;
      latido.calefactores = this->latido_calefactores_;
      this->llegaron_calefactores_ = false;
    }
    this->backup_->heartbeat(latido_ms, latido);
    if (this->backup_->calefactores_sin_guardar()) this->save_calefactores_();
    if (epoch != 0)
      this->hora_.latido(static_cast<int64_t>(epoch), latido.est, latido_ms);
  }
  const uint32_t now = millis();
  this->drain_journal_();

  if (now - this->last_tick_ms_ < 1000)
    return;
  this->last_tick_ms_ = now;

  std::vector<bool> states;
  states.reserve(this->outputs_.size());
  for (auto *output : this->outputs_)
    states.push_back(output->state);

  const cp::WallTime wall = this->wall_now_(now);
  const bool confirmed = !this->confirmed_ || this->confirmed_();
  for (const auto &cmd : this->backup_->tick(wall, now, states, confirmed)) {
    auto *output = this->outputs_[cmd.output];
    if (cmd.on) {
      output->turn_on();
    } else {
      output->turn_off();
    }
  }
  this->drain_journal_(true);

  const cp::NodeMode mode = this->backup_->mode();
  if (mode != this->last_mode_) {
    ESP_LOGW(TAG, "Modo: %s -> %s", cp::to_string(this->last_mode_), cp::to_string(mode));
    this->last_mode_ = mode;
    this->mode_for_web_.store(static_cast<uint8_t>(mode));
  }

  // Al entrar en cada franja de 15 min con hora real se guarda el perfil y la hora (la estimada no).
  if (this->save_trigger_.due(wall)) {
    this->save_profile_();
    this->save_hora_(wall.epoch_s);
    this->save_journal_();
  }
}

void CpNode::setup_journal_() {
  std::vector<std::string> keys;
  std::vector<size_t> indices;
  for (size_t i = 0; i < this->outputs_.size(); ++i) {
    if (this->tipos_[i] != cp::Tipo::RIEGO) continue;
    keys.push_back(this->keys_[i]);
    indices.push_back(i);
    this->journal_entities_.push_back("switch/" + std::string(this->outputs_[i]->get_name()));
  }
  this->journal_ = std::make_unique<cp::NodeJournal>(std::move(keys));
  if (!this->journal_->enabled()) return;
  nvs_handle_t handle;
  esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
  if (err == ESP_OK) {
    size_t len = 0;
    err = nvs_get_blob(handle, NVS_JOURNAL_KEY, nullptr, &len);
    if (err == ESP_OK) {
      if (len == 0 || len > 32768) err = ESP_FAIL;
      else {
        std::string json(len, '\0');
        err = nvs_get_blob(handle, NVS_JOURNAL_KEY, &json[0], &len);
        if (err == ESP_OK && !this->journal_->deserialize(json)) err = ESP_FAIL;
      }
    }
    nvs_close(handle);
  }
  if (err != ESP_OK && err != ESP_ERR_NVS_NOT_FOUND) {
    this->journal_store_ok_ = false;
    ESP_LOGW(TAG, "Diario no recuperado; la historia anterior no tiene cobertura verificable");
  }
  this->journal_stored_revision_ = this->journal_->revision();
  this->journal_events_.reserve(64);
  for (size_t bit = 0; bit < indices.size(); ++bit) {
    auto *output = this->outputs_[indices[bit]];
    if (output->state) this->journal_mask_ |= uint32_t{1} << bit;
    output->add_on_state_callback([this, bit](bool state) {
      std::lock_guard<std::mutex> lock(this->journal_mutex_);
      const uint32_t flag = uint32_t{1} << bit;
      if (state) this->journal_mask_ |= flag; else this->journal_mask_ &= ~flag;
      if (this->journal_events_.size() == 64) {
        this->journal_events_.clear();
        this->journal_gap_ = true;
      }
      this->journal_events_.push_back({millis(), this->journal_mask_});
    });
  }
  const uint32_t now = millis();
  cp::HoraNodo::Source source;
  const cp::WallTime wall = this->wall_now_(now, &source);
  this->journal_->observe(wall, now, this->journal_mask_, this->backup_->mode(), source);
  this->save_journal_();
}

void CpNode::drain_journal_(bool coverage) {
  if (!this->journal_ || !this->journal_->enabled()) return;
  std::vector<JournalEvent> events;
  bool gap;
  uint32_t now_ms, mask;
  {
    std::lock_guard<std::mutex> lock(this->journal_mutex_);
    events.swap(this->journal_events_);
    gap = this->journal_gap_;
    this->journal_gap_ = false;
    mask = this->journal_mask_;
    // El cutoff va después de extraer eventos y estado, bajo el mismo candado. Un callback puede
    // haber ocurrido después del millis() del loop: restarlo de ese uptime produciría ~49 días.
    now_ms = millis();
  }
  if (gap) this->journal_->gap();
  bool changed = false;
  for (const auto &event : events) {
    cp::HoraNodo::Source source;
    cp::WallTime wall = this->wall_now_(now_ms, &source);
    if (wall.valid) wall.epoch_s -= cp::ms_since(event.ms, now_ms) / 1000;
    changed = this->journal_->observe(wall, event.ms, event.mask, this->backup_->mode(), source) || changed;
  }
  if (coverage) {
    cp::HoraNodo::Source source;
    const cp::WallTime wall = this->wall_now_(now_ms, &source);
    changed = this->journal_->observe(wall, now_ms, mask, this->backup_->mode(), source) || changed;
  }
  if (changed) this->save_journal_();
  else if (coverage) this->publish_journal_();
}

void CpNode::save_journal_() {
  if (!this->journal_ || !this->journal_->enabled()) return;
  const std::string json = this->journal_->serialize();
  nvs_handle_t handle;
  esp_err_t err = json.empty() ? ESP_FAIL : nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
  if (err == ESP_OK) {
    err = nvs_set_blob(handle, NVS_JOURNAL_KEY, json.data(), json.size());
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
  }
  this->journal_store_ok_ = err == ESP_OK;
  if (err == ESP_OK) this->journal_stored_revision_ = this->journal_->revision();
  else ESP_LOGW(TAG, "No se pudo guardar el diario: %s", esp_err_to_name(err));
  this->publish_journal_();
}

void CpNode::publish_journal_() {
  if (!this->journal_ || !this->journal_->enabled()) return;
  JsonDocument doc, journal;
  const std::string json = this->journal_->serialize();
  doc["mode"] = cp::to_string(this->backup_->mode());
  doc["outputs"] = this->outputs_.size();
#ifdef ESPHOME_PROJECT_NAME
  doc["project"] = ESPHOME_PROJECT_NAME;  // el alta por IP nombra al equipo por su tipo antes de registrarlo
#endif
  if (json.empty() || deserializeJson(journal, json)) return;
  doc["journal"].set(journal);
  doc["journal"]["store_ok"] = this->journal_store_ok_;
  doc["journal"]["stored_revision"] = this->journal_stored_revision_;
  JsonArray entities = doc["journal"]["entities"].to<JsonArray>();
  for (const auto &entity : this->journal_entities_) entities.add(entity);
  if (doc.overflowed()) return;
  std::string snapshot;
  serializeJson(doc, snapshot);
  std::lock_guard<std::mutex> lock(this->journal_mutex_);
  this->journal_for_web_ = std::move(snapshot);
}

void CpNode::load_profile_() {
  nvs_handle_t handle;
  if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
    return;  // recién flasheado: no hay perfil todavía
  size_t len = 0;
  if (nvs_get_blob(handle, NVS_KEY, nullptr, &len) == ESP_OK && len > 0) {
    std::vector<uint8_t> blob(len);
    if (nvs_get_blob(handle, NVS_KEY, blob.data(), &len) == ESP_OK && this->profile_->deserialize(blob.data(), len)) {
      ESP_LOGI(TAG, "Perfil de 48 h cargado (%u B)", static_cast<unsigned>(len));
    } else {
      ESP_LOGW(TAG, "El perfil guardado no es de este formato: arranca vacío");
    }
  }
  nvs_close(handle);
}

void CpNode::load_hora_() {
  nvs_handle_t handle;
  if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
    return;  // recién flasheado: no hay hora guardada
  int64_t epoch_s = 0;
  if (nvs_get_i64(handle, NVS_HORA_KEY, &epoch_s) == ESP_OK)
    this->hora_.cargar_guardada(epoch_s, millis());
  nvs_close(handle);
}

void CpNode::load_calefactores_() {
  nvs_handle_t handle;
  if (nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle) != ESP_OK)
    return;
  char texto[cp::Calefactores::kMax * 6];
  size_t len = sizeof(texto);
  const esp_err_t err = nvs_get_blob(handle, NVS_CALEFACTORES_KEY, texto, &len);
  nvs_close(handle);
  cp::Calefactores lista;
  if (err == ESP_OK && cp::parse_calefactores(texto, len, lista)) {
    this->backup_->cargar_calefactores(lista);
  } else if (err != ESP_ERR_NVS_NOT_FOUND) {
    ESP_LOGW(TAG, "La lista de calefactores guardada no se puede leer: vuelve con el próximo latido");
  }
}

void CpNode::save_calefactores_() {
  const std::string texto = cp::texto_calefactores(this->backup_->calefactores());
  nvs_handle_t handle;
  esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
  if (err == ESP_OK) {
    err = texto.empty() ? nvs_erase_key(handle, NVS_CALEFACTORES_KEY)
                        : nvs_set_blob(handle, NVS_CALEFACTORES_KEY, texto.data(), texto.size());
    if (err == ESP_ERR_NVS_NOT_FOUND) err = ESP_OK;  // no había nada que borrar
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
  }
  if (err == ESP_OK) {
    this->backup_->calefactores_guardados();
  } else {  // el próximo latido lo reintenta
    ESP_LOGW(TAG, "No se pudo guardar la lista de calefactores: %s", esp_err_to_name(err));
  }
}

void CpNode::save_profile_() {
  if (!this->profile_)
    return;
  const std::vector<uint8_t> blob = this->profile_->serialize();
  nvs_handle_t handle;
  esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
  if (err == ESP_OK) {
    err = nvs_set_blob(handle, NVS_KEY, blob.data(), blob.size());
    if (err == ESP_OK)
      err = nvs_commit(handle);
    nvs_close(handle);
  }
  if (err != ESP_OK)
    ESP_LOGW(TAG, "No se pudo guardar el perfil: %s", esp_err_to_name(err));
}

void CpNode::save_hora_(int64_t epoch_s) {
  nvs_handle_t handle;
  esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
  if (err == ESP_OK) {
    err = nvs_set_i64(handle, NVS_HORA_KEY, epoch_s);
    if (err == ESP_OK)
      err = nvs_commit(handle);
    nvs_close(handle);
  }
  if (err != ESP_OK)
    ESP_LOGW(TAG, "No se pudo guardar la hora: %s", esp_err_to_name(err));
}

bool CpNode::canHandle(AsyncWebServerRequest *request) const {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = request->url_to(buf);
  return (request->method() == HTTP_POST && url == "/cp/hb") || (request->method() == HTTP_GET && url == "/cp/node");
}

void CpNode::handleBody(AsyncWebServerRequest *, uint8_t *data, size_t len, size_t index, size_t) {
  if (index == 0) {
    this->body_len_ = 0;
    this->body_overflow_ = false;
  }
  // El latido más largo pesa 191 bytes, con el horario y los calefactores. Si no entra en el búfer no se lee nada, pero
  // el latido igual cuenta.
  if (index + len > sizeof(this->body_)) {
    this->body_overflow_ = true;
    return;
  }
  std::memcpy(this->body_ + index, data, len);
  this->body_len_ = index + len;
}

void CpNode::handleRequest(AsyncWebServerRequest *request) {
  if (request->method() == HTTP_POST) {
    // Primero la hora del latido, despues el contador: el loop sólo usa la hora si ya vio el incremento.
    // Sin body, o sin "epoch", el latido sólo cuenta como vida del master.
    cp::Latido latido;
    const bool leido = request->contentLength() != 0 && !this->body_overflow_ &&
                       cp::parse_latido(this->body_, this->body_len_, latido);
    const bool con_hora = leido && latido.hay_epoch && latido.epoch_s >= 0 && latido.epoch_s <= UINT32_MAX;
    this->heartbeat_epoch_.store(con_hora ? static_cast<uint32_t>(latido.epoch_s) : 0);
    this->heartbeat_est_.store(latido.est);
    this->heartbeat_light_off_in_s_.store(leido ? latido.light_off_in_s : -1);
    this->heartbeat_light_on_in_s_.store(leido ? latido.light_on_in_s : -1);
    this->heartbeat_light_on_s_.store(leido ? latido.light_on_s : -1);
    if (leido && latido.hay_calefactores) {
      std::lock_guard<std::mutex> lock(this->calefactores_mutex_);
      this->latido_calefactores_ = latido.calefactores;
      this->llegaron_calefactores_ = true;
    }
    this->body_len_ = 0;
    this->body_overflow_ = false;
    this->heartbeat_ms_.store(millis());
    this->heartbeat_count_.fetch_add(1);
    request->send(200, "application/json", this->heartbeat_reply_.c_str());
    return;
  }
  char json[128];
  std::string journal;
  { std::lock_guard<std::mutex> lock(this->journal_mutex_); journal = this->journal_for_web_; }
  if (!journal.empty()) {
    request->send(200, "application/json", journal.c_str());
    return;
  }
#ifdef ESPHOME_PROJECT_NAME
  const char *project = ESPHOME_PROJECT_NAME;
#else
  const char *project = "";
#endif
  // «project» es aditivo: el alta por IP nombra al equipo por su tipo. Un master viejo lo ignora.
  snprintf(json, sizeof(json), "{\"mode\":\"%s\",\"outputs\":%u,\"project\":\"%.40s\"}",
           cp::to_string(static_cast<cp::NodeMode>(this->mode_for_web_.load())),
           static_cast<unsigned>(this->outputs_.size()), project);
  request->send(200, "application/json", json);
}

void CpNode::dump_config() {
  ESP_LOGCONFIG(TAG,
                "Canopilot nodo:\n"
                "  Latido: POST /cp/hb, estado: GET /cp/node\n"
                "  Respaldo tras %" PRIu32 " ms sin latido\n"
                "  Salidas respaldadas: %u",
                this->backup_after_ms_, static_cast<unsigned>(this->outputs_.size()));
  for (size_t i = 0; i < this->outputs_.size(); i++)
    ESP_LOGCONFIG(TAG, "    %s", this->keys_[i].c_str());
}

}  // namespace esphome::cp_node
