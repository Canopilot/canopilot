// Ajustes de un equipo que pide una regla (acción "setting"): valida contra kRuleSettings y lo que el nodo publica,
// manda por el mismo camino que la web y repite hasta que el nodo confirma el valor. No prende ni apaga nada.

#include <algorithm>

#include "master.h"
#include "master_internal.h"

namespace cp {

namespace {
constexpr uint32_t kRetryMs = 60000;  // como la consigna del aire y el puerto de CO2
constexpr size_t kMaxPerHour = 6;     // envíos por ajuste, reintentos incluidos: cada uno puede ser una orden IR
constexpr uint32_t kHourMs = 3600000;  // ventana del tope y vencimiento del pedido

bool offers(const DeviceGateway::Setting &setting, const std::string &value) {
  return std::find(setting.options.begin(), setting.options.end(), value) != setting.options.end();
}

std::string setting_name(const DeviceGateway::Setting &setting) {
  return setting.name.empty() ? setting.entity : setting.name;
}
}  // namespace

void Master::IoAdapter::set_setting(const std::string &output, const std::string &entity, const std::string &value,
                                    const std::string &cause) {
  // Uno por ajuste: gana la última regla que disparó.
  RuleSettingOrder &order = this->master_->rule_settings_[{output, entity}];
  if (order.value != value) order.sent_ms.reset();
  order.value = value;
  order.cause = cause;
  order.fired_ms = this->master_->last_now_ms_;
}

void Master::forget_rule_setting_(const std::string &device, const std::string &entity) {
  for (auto it = this->rule_settings_.begin(); it != this->rule_settings_.end();) {
    const Device *owner = nullptr;
    const EntityLink *link = nullptr;
    const bool same = it->first.second == entity && this->registry_.link_for_key(it->first.first, owner, link) &&
                      owner->id == device;
    it = same ? this->rule_settings_.erase(it) : std::next(it);
  }
}

// Puede disparar: activa en la configuración o prendida por otra regla (eso vive sólo en el motor).
bool Master::rule_armed_(const Rule &rule) {
  const Rule *running = this->room_.rules().find(rule.id);
  return !rule.review && (rule.enabled || (running != nullptr && running->enabled));
}

// Una opción que el nodo dejó de publicar no se adivina: la regla queda en revisión y avisa. Antes del tick de la sala,
// para que no alcance a disparar.
void Master::review_rule_settings_(const WallTime &wall, uint32_t now_ms) {
  bool changed = false;
  for (auto &rule : this->rules_) {
    if (!this->rule_armed_(rule)) continue;
    for (const auto &a : rule.actions) {
      const Device *device = nullptr;
      const EntityLink *link = nullptr;
      if (a.kind != ActionKind::SET_SETTING || !this->registry_.link_for_key(a.output, device, link)) continue;
      const auto *setting = this->gateway_.setting_of(device->id, a.entity);
      if (setting == nullptr || setting->options.empty() || offers(*setting, a.value)) continue;
      rule.review = true;
      rule.enabled = false;
      changed = true;
      const std::string cause = "regla:" + rule.id;
      const std::string text = "Regla «" + (rule.name.empty() ? rule.id : rule.name) + "» en revisión: " +
                               setting_name(*setting) + " ya no tiene la opción «" + a.value + "»";
      this->room_.alerts().notice(cause + ":opcion", text, now_ms, "control\nreglas\n" + rule.id);
      this->room_.alerts().clear(cause + ":opcion", now_ms);
      this->event_(cause, text, cause, wall, now_ms);
      break;
    }
  }
  if (!changed) return;
  this->save_("rules");
  this->apply_room_config_();
}

void Master::step_rule_settings_(const WallTime &wall, uint32_t now_ms) {
  for (auto it = this->rule_settings_sent_.begin(); it != this->rule_settings_sent_.end();) {
    auto &sent = it->second;
    while (!sent.empty() && ms_since(sent.front(), now_ms) >= kHourMs) sent.pop_front();
    it = sent.empty() ? this->rule_settings_sent_.erase(it) : std::next(it);
  }
  for (auto it = this->rule_settings_.begin(); it != this->rule_settings_.end();)
    it = this->rule_setting_done_(it->first, it->second, wall, now_ms) ? this->rule_settings_.erase(it) : std::next(it);
}

// true = se termina el pedido: el nodo ya está en ese valor, o no corresponde mandarlo.
bool Master::rule_setting_done_(const RuleSettingKey &key, RuleSettingOrder &order, const WallTime &wall,
                                uint32_t now_ms) {
  const std::string &output = key.first, &entity = key.second;
  const auto drop = [&](const std::string &why) {
    this->event_(output, "ajuste no aplicado: " + why, order.cause, wall, now_ms);
    return true;
  };
  // Primero la lista permitida: nada la saltea.
  const Device *device = nullptr;
  const EntityLink *link = nullptr;
  if (!this->registry_.link_for_key(output, device, link)) return drop("la salida ya no está");
  if (!rule_setting_allowed(entity, link->entity)) return drop("una regla no puede cambiar " + entity);
  // La regla se editó, se apagó o se borró con el pedido en espera.
  if (std::none_of(this->rules_.begin(), this->rules_.end(), [&](const Rule &rule) {
        return "regla:" + rule.id == order.cause && this->rule_armed_(rule) &&
               asks_setting(rule, output, entity, order.value);
      }))
    return true;
  const bool managed = device->id == this->aire_device_;
  const auto views = this->room_.output_views(now_ms);
  if ((managed && this->settings_.aire.forced_off) ||
      std::any_of(views.begin(), views.end(), [&](const OutputView &v) { return v.key == output && v.manual; }))
    return drop(output + " en manual");
  if (ms_since(order.fired_ms, now_ms) >= kHourMs) return drop("el equipo no lo confirmó en 1 h");
  if (this->room_.alerts().device_silent(device->id, now_ms)) return false;
  const auto *setting = this->gateway_.setting_of(device->id, entity);
  if (setting == nullptr || setting->options.empty()) return false;  // reconectó y todavía no lo publicó
  if (!offers(*setting, order.value)) return true;                   // review_rule_settings_ avisa
  if (setting->selected == order.value) return true;
  // El asistente elige el protocolo probando órdenes: nada en el medio. SETUP sólo cuenta en el aire que maneja el master.
  const AireIdle assistant = this->aire_assistant_(*device);
  if (assistant == AireIdle::SEARCHING || (managed && assistant == AireIdle::SETUP)) return false;
  if (order.sent_ms && ms_since(*order.sent_ms, now_ms) < kRetryMs) return false;
  auto &sent = this->rule_settings_sent_[key];
  if (sent.size() >= kMaxPerHour) return false;
  HttpRequest request;
  std::string error;
  if (this->gateway_.build_setting(device->id, entity, order.value, request, error) != 0) return drop(error);
  this->outbox_.push_back(std::move(request));
  sent.push_back(now_ms);
  if (!order.sent_ms)
    this->event_(output, setting_name(*setting) + " " + order.value, order.cause, wall, now_ms, LogKind::ACTION);
  order.sent_ms = now_ms;
  return false;
}

}  // namespace cp
