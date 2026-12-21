// Estado de la API: state_ arma /cp/api/state, lo que la web muestra en Estado.

#include "master.h"
#include "master_internal.h"

#include <algorithm>
#include <cmath>

namespace cp {

using namespace detail;

namespace {
constexpr size_t kTodayRuns = 48;  // irrigation.today: 8 zonas x 6 turnos
}  // namespace

ApiResponse Master::state_(const WallTime &wall, uint32_t now_ms) {
  JsonDocument doc;
  this->write_mqtt_status_(doc["mqtt"].to<JsonObject>());
  this->write_shortcut_(doc["shortcut"].to<JsonObject>(), wall, now_ms);
  // Guardián del CO2: los bloqueos vigentes con su texto (se sueltan solos) y el aviso de que no sube.
  JsonObject guard = doc["co2_guard"].to<JsonObject>();
  JsonArray blocks = guard["blocks"].to<JsonArray>();
  for (Co2Block block : kCo2Blocks) {
    if (!this->room_.co2_guard().has(block)) continue;
    JsonObject b = blocks.add<JsonObject>();
    b["kind"] = to_string(block);
    b["text"] = this->room_.co2_guard().text(block);
  }
  guard["weak"] = this->room_.co2_guard().weak();
  guard["max_ppm"] = this->settings_.co2_max_ppm;
  guard["rise_ppm_min"] = this->settings_.co2_rise_ppm_min;
  // La lectura con la que se decide el gas, siempre (aunque el ambiente esté apagado): sin ella, o en el tope, el gas
  // no abre ni en manual y la web deshabilita el ON con este motivo ("" = la lectura deja abrir).
  float co2_ppm = NAN;
  if (this->room_.co2_reading(now_ms, co2_ppm)) guard["ppm"] = co2_ppm;
  else guard["ppm"] = nullptr;
  guard["reading_block"] = this->room_.co2_reading_block(now_ms);
  this->write_aire_(doc["aire"].to<JsonObject>(), now_ms);
  JsonObject time = doc["time"].to<JsonObject>();
  time["valid"] = wall.valid;
  time["est"] = wall.valid && wall.est;
  if (wall.valid) {
    time["epoch"] = wall.epoch_s;
    const CivilDate d = civil_from_days(wall.day);
    char buf[24];
    snprintf(buf, sizeof(buf), "%04d-%02u-%02u %02d:%02d", static_cast<int>(d.year), static_cast<unsigned>(d.month),
             static_cast<unsigned>(d.day), static_cast<int>(wall.sec_of_day / 3600),
             static_cast<int>((wall.sec_of_day / 60) % 60));
    time["local"] = buf;
  }
  doc["version"] = CP_VERSION;
  doc["room"] = this->room_settings_.id;
  // Booleano: la web avisa mientras siga la de fábrica. El texto de la contraseña no sale.
  doc["factory_password"] = this->settings_.web_password_enabled && this->settings_.web_password == kFactoryWebPassword;
  doc["cameras"] = this->cameras_supported_;
  doc["leaf_wet_min"] = this->room_.leaf_wet_min();
  // °C con los que se decide ahora: el offset de hoja de la sala con las luces prendidas; 0 = VPD del aire.
  doc["leaf_offset_now"] = this->room_.leaf_offset_now();
  JsonObject point_names = doc["point_names"].to<JsonObject>();
  for (const auto &entry : this->room_settings_.point_names)
    point_names[entry.first] = entry.second;
  JsonObject point_labels = doc["point_labels"].to<JsonObject>();
  for (const auto &entry : this->room_.point_labels())
    point_labels[entry.first] = entry.second;
  JsonObject point_slots = doc["point_slots"].to<JsonObject>();
  for (const auto &entry : this->room_settings_.point_slots) {
    JsonObject assignment = point_slots[entry.first].to<JsonObject>();
    assignment["device"] = entry.second.device;
    assignment["slot"] = entry.second.slot;
  }
  doc["phase"] = this->room_.phases().active().name;
  JsonObject progress = doc["phase_progress"].to<JsonObject>();
  const auto &active = this->room_.phases().active();
  if (active.started_on.empty()) progress["started_on"] = nullptr;
  else progress["started_on"] = active.started_on;
  int32_t start_day = 0;
  if (wall.valid && parse_phase_date(active.started_on, start_day) && wall.day >= start_day) {
    const int day = wall.day - start_day + 1;
    progress["day"] = day; progress["week"] = (day - 1) / 7 + 1;
  } else { progress["day"] = nullptr; progress["week"] = nullptr; }
  // Ciclo: inicio = pasada más vieja del historial; day/week como phase_progress.
  // days por pasada = días hasta la siguiente; la última = hoy - inicio + 1 (null sin fecha u hora).
  const auto &cycle_entries = this->room_.phases().cycle();
  JsonObject cycle_doc = doc["cycle"].to<JsonObject>();
  const std::string cycle_start_str = cycle_entries.empty() ? std::string() : cycle_entries.front().started_on;
  if (cycle_start_str.empty()) cycle_doc["started_on"] = nullptr;
  else cycle_doc["started_on"] = cycle_start_str;
  int32_t cycle_start = 0;
  if (wall.valid && parse_phase_date(cycle_start_str, cycle_start) && wall.day >= cycle_start) {
    const int day = wall.day - cycle_start + 1;
    cycle_doc["day"] = day; cycle_doc["week"] = (day - 1) / 7 + 1;
  } else { cycle_doc["day"] = nullptr; cycle_doc["week"] = nullptr; }
  JsonArray cycle_list = cycle_doc["entries"].to<JsonArray>();
  for (size_t i = 0; i < cycle_entries.size(); i++) {
    const auto &e = cycle_entries[i];
    JsonObject item = cycle_list.add<JsonObject>();
    item["phase"] = e.phase;
    if (e.started_on.empty()) item["started_on"] = nullptr;
    else item["started_on"] = e.started_on;
    int32_t from = 0;
    const bool dated = parse_phase_date(e.started_on, from);
    if (i + 1 < cycle_entries.size()) {
      int32_t next = 0;
      if (dated && parse_phase_date(cycle_entries[i + 1].started_on, next)) item["days"] = next - from;
      else item["days"] = nullptr;
    } else if (dated && wall.valid && wall.day >= from) {
      item["days"] = wall.day - from + 1;
    } else {
      item["days"] = nullptr;
    }
  }
  doc["dropped"] = this->transport_drops_;
  auto config_errors = doc["config_errors"].to<JsonArray>();
  for (const auto &message : this->config_errors_) config_errors.add(message);
  doc["sd"] = this->datalog_ != nullptr && this->datalog_->ready();
  auto storage = doc["storage"].to<JsonObject>();
  storage["kind"] = this->datalog_ == nullptr ? "none" : this->datalog_->storage_kind();
  storage["ok"] = this->datalog_ != nullptr && this->datalog_->ready();
  const std::string storage_error = this->datalog_ == nullptr ? "" : this->datalog_->last_error();
  if (storage_error.empty()) storage["last_error"] = nullptr;
  else storage["last_error"] = storage_error;
  storage["system_card"] = this->datalog_ != nullptr && this->datalog_->on_system_card();

  const Light &light = this->room_.light();
  JsonObject lo = doc["light"].to<JsonObject>();
  lo["mode"] = light.mode() == LightMode::SCHEDULE ? "schedule" : "sensor";
  const LightState light_state = light.state();
  lo["state"] = light_state == LightState::ON ? "on" : (light_state == LightState::OFF ? "off" : "unknown");
  lo["next_on_s"] = light.seconds_until_on(wall, now_ms);
  lo["next_off_s"] = light.seconds_until_off(wall, now_ms);
  if (this->room_.light_level_pct() >= 1) lo["level_pct"] = this->room_.light_level_pct();
  else lo["level_pct"] = nullptr;
  const int phase_pct = this->room_.phases().light_pct(active, this->room_.ramp_day(active, wall));
  if (phase_pct >= 1) lo["phase_level_pct"] = phase_pct;
  else lo["phase_level_pct"] = nullptr;
  if (this->room_.phase_light_override() >= 1) lo["phase_override_pct"] = this->room_.phase_light_override();
  else lo["phase_override_pct"] = nullptr;
  if (this->room_.light_level_source() != nullptr) lo["level_source"] = this->room_.light_level_source();
  else lo["level_source"] = nullptr;
  JsonObject power = lo["power"].to<JsonObject>();
  const std::string &power_key = this->room_.config().light_power_key;
  if (power_key.empty()) power["key"] = nullptr;
  else power["key"] = power_key;
  // La que usaría «Automática», elegida o no: la web la nombra en el selector.
  const std::string auto_key = this->light_power_auto_key_(this->room_settings_.id);
  if (auto_key.empty()) power["auto_key"] = nullptr;
  else power["auto_key"] = auto_key;
  power["maintenance"] = this->room_settings_.light_maintenance;
  if (this->room_settings_.light_maintenance_until > 0) {
    power["resume_at_s"] = this->room_settings_.light_maintenance_until;
    if (wall.valid) power["resume_in_s"] = std::max<int64_t>(0, this->room_settings_.light_maintenance_until - wall.epoch_s);
    else power["resume_in_s"] = nullptr;
  } else {
    power["resume_at_s"] = nullptr;
    power["resume_in_s"] = nullptr;
  }
  power["preparing"] = this->room_.light_preparing();
  const LightAdvance advance = this->light_advance_();
  if (advance.has_seconds) power["advance_s"] = advance.seconds;
  else power["advance_s"] = nullptr;
  power["advance_unknown"] = advance.unknown;

  doc["wifi"] = this->wifi_saver_ != nullptr;  // el ESP32 guarda la red; el master de la PC no
#if defined(ESP_PLATFORM)
  doc["platform"] = "esp32";
#elif defined(_WIN32)
  doc["platform"] = "windows";
#else
  doc["platform"] = "linux";
#endif
  JsonArray sensors = doc["sensors"].to<JsonArray>();
  this->room_.signals().for_each(now_ms, [this, &sensors, now_ms](const std::string &key, float value, uint32_t age_ms, bool fresh) {
    JsonObject s = sensors.add<JsonObject>();
    s["key"] = key;
    if (fresh && std::isfinite(value)) {
      s["value"] = value;
    } else {
      s["value"] = nullptr;
      float last_value;
      uint32_t last_at;
      const bool known = this->room_.last_sensor_reading(key, last_value, last_at);
      if (known && this->room_.binary_current(key, now_ms)) {
        s["value"] = last_value;
      } else if (known) {
        s["last_value"] = last_value;
        s["last_value_age_s"] = ms_since(last_at, now_ms) / 1000U;
      }
    }
    s["age_s"] = age_ms / 1000U;
    s["derived"] = !this->room_.received_sensor(key);
  });

  // Salidas: las que ya tienen dueño u órdenes, y después las atadas que todavía no recibieron ninguna
  // (así se pueden manejar a mano desde el primer momento). climate: es un aire (frío, calor, apagado).
  JsonArray outputs = doc["outputs"].to<JsonArray>();
  const auto climate_output = [this](const std::string &key, bool &known, bool &unavailable) {
    const Device *device = nullptr;
    const EntityLink *link = nullptr;
    bool climate = false;
    known = this->registry_.link_for_key(key, device, link) && this->gateway_.output_link(*device, *link, climate);
    unavailable = known && !link_available(*device, *link);
    return climate;
  };
  const auto write_duty = [this](JsonObject output, const std::string &key) {
    if (const OutputDuty *duty = this->room_.output_duty(key)) {
      const DutyCycleSummary summary = duty->cycle_summary();
      JsonObject split = output["duty_24h"].to<JsonObject>();
      const auto write_cycle = [](JsonObject target, const DutyCycleTotal &total) {
        target["on_s"] = total.on_ms / 1000U;
        target["covered_s"] = total.covered_ms / 1000U;
        if (total.covered_ms > 0)
          target["pct"] = 100.0 * total.on_ms / total.covered_ms;
        else
          target["pct"] = nullptr;
      };
      write_cycle(split["day"].to<JsonObject>(), summary.day);
      write_cycle(split["night"].to<JsonObject>(), summary.night);
      write_cycle(split["unknown"].to<JsonObject>(), summary.unknown);
      output["starts_today"] = duty->starts_today();
    }
  };
  const auto observation = [&](JsonObject jo, const std::string &key) {
    jo["command_pending"] = this->room_.command_in_grace(key, now_ms);
    jo["dimmable"] = this->room_.config().dimmable_outputs.count(key) != 0;
    const OutputReport reported = this->room_.reported_state(key, now_ms);
    auto detail = jo["reported"].to<JsonObject>();
    if (reported.has_on) { detail["on"] = reported.on; detail["on_age_s"] = ms_since(reported.on_ms, now_ms) / 1000U; }
    else { detail["on"] = nullptr; detail["on_age_s"] = nullptr; }
    if (!reported.has_on) {
      const OutputReport last = this->room_.last_reported_state(key);
      if (last.has_on) {
        auto old = jo["last_reported"].to<JsonObject>();
        old["on"] = last.on;
        old["on_age_s"] = ms_since(last.on_ms, now_ms) / 1000U;
      }
    }
    if (reported.has_mode) { detail["mode"] = reported.mode; detail["mode_age_s"] = ms_since(reported.mode_ms, now_ms) / 1000U; }
    else { detail["mode"] = nullptr; detail["mode_age_s"] = nullptr; }
    if (reported.has_temp) { detail["temp"] = reported.temp; detail["temp_age_s"] = ms_since(reported.temp_ms, now_ms) / 1000U; }
    else { detail["temp"] = nullptr; detail["temp_age_s"] = nullptr; }
    if (reported.has_level) { detail["level"] = reported.level; detail["level_age_s"] = ms_since(reported.level_ms, now_ms) / 1000U; }
    else { detail["level"] = nullptr; detail["level_age_s"] = nullptr; }
    Command command;
    if (this->room_.sent_command(key, command) && command.current(now_ms)) {
      auto cmd = jo["command"].to<JsonObject>();
      const OutputReport expected = this->room_.effective_command(key);
      cmd["on"] = command.kind == CommandKind::SWITCH ? command.on :
                  (command.kind == CommandKind::DIM ? command.level_pct > 0 : command.ir_mode != "off");
      cmd["cause"] = command.cause;
      if (command.block != nullptr) cmd["block"] = command.block;
      if (command.shortcut) {
        cmd["origin"] = "shortcut";
        cmd["origin_id"] = command.shortcut->id;
      }
      if (!command.ir_mode.empty()) cmd["mode"] = command.ir_mode;
      if (std::isfinite(command.ir_temp_c)) cmd["temp"] = command.ir_temp_c;
      if (command.kind == CommandKind::DIM) cmd["level"] = command.level_pct;
      auto effective = jo["effective_command"].to<JsonObject>();
      effective["on"] = expected.on;
      if (expected.has_mode) effective["mode"] = expected.mode;
      if (expected.has_temp) effective["temp"] = expected.temp;
      if (expected.has_level) effective["level"] = expected.level;
    } else { jo["command"] = nullptr; jo["effective_command"] = nullptr; }
    // La válvula de CO2 que va por el select de puerto: el CH pedido y si el nodo ya lo confirmó (sin confirmar no abre).
    const Device *device = nullptr;
    const EntityLink *link = nullptr;
    bool confirmed = false;
    if (this->registry_.link_for_key(key, device, link)) {
      const std::string channel = this->gateway_.co2_port_channel(*device, *link, confirmed);
      if (!channel.empty()) {
        auto port = jo["valve_port"].to<JsonObject>();
        port["channel"] = channel;
        port["confirmed"] = confirmed;
      }
    }
  };
  std::set<std::string> listed;
  for (const auto &o : this->room_.output_views(now_ms)) {
    bool known = false, unavailable = false;
    const bool climate = climate_output(o.key, known, unavailable);
    if (unavailable) continue;
    JsonObject jo = outputs.add<JsonObject>();
    jo["key"] = o.key;
    jo["climate"] = climate;
    jo["on"] = o.on;
    jo["owner"] = o.owner;
    jo["cause"] = o.cause;
    jo["since_s"] = o.since_s;
    if (o.starts_in_s > 0) jo["starts_in_s"] = o.starts_in_s;
    else jo["starts_in_s"] = nullptr;
    jo["manual"] = o.manual;
    if (o.manual && !o.manual_cmd.by.empty()) jo["manual_by"] = o.manual_cmd.by;
    else jo["manual_by"] = nullptr;
    if (o.manual && o.manual_remaining_ms >= 0) {
      const int64_t remaining_s = (o.manual_remaining_ms + 999) / 1000;
      jo["manual_remaining_s"] = remaining_s;
      if (wall.valid) jo["manual_until_s"] = wall.epoch_s + remaining_s;
      else jo["manual_until_s"] = nullptr;
    } else {
      jo["manual_remaining_s"] = nullptr;
      jo["manual_until_s"] = nullptr;
    }
    if (o.observed_known) {
      jo["observed"] = o.observed_on;
    } else {
      jo["observed"] = nullptr;
    }
    write_duty(jo, o.key);
    // Conservar los campos planos previos antes del nuevo objeto anidado.
    if (o.manual) {
      auto cmd = jo["manual_cmd"].to<JsonObject>();
      cmd["on"] = o.manual_cmd.on;
      if (o.manual_cmd.has_mode) cmd["mode"] = o.manual_cmd.mode;
      if (std::isfinite(o.manual_cmd.temp)) cmd["temp"] = o.manual_cmd.temp;
      if (std::isfinite(o.manual_cmd.level)) cmd["level"] = o.manual_cmd.level;
    } else jo["manual_cmd"] = nullptr;
    observation(jo, o.key);
    listed.insert(o.key);
  }
  for (const auto &d : this->registry_.devices()) {
    if (d.status != DeviceStatus::CONFIRMED)
      continue;
    for (const auto &l : d.links) {
      bool climate = false;
      if (listed.count(l.key) || !link_available(d, l) || !this->gateway_.output_link(d, l, climate))
        continue;
      JsonObject jo = outputs.add<JsonObject>();
      jo["key"] = l.key;
      jo["climate"] = climate;
      // La alimentación de las lámparas queda prendida de día y de noche: sólo el corte (mantenimiento) la apaga.
      // Reportarla "false" sin orden hacía saltar «estado distinto de la orden» cada noche con las luces bien apagadas por dimmer.
      // Cualquier otra salida sin dueño no tiene orden del master: se publica como lo que reporta el equipo. Con "false"
      // fijo, un aire prendido a mano o por su consigna se leía «el master manda apagarlo» sin que nadie lo mandara.
      const std::string &power_key = this->room_.config().light_power_key;
      const bool power = !power_key.empty() && l.key == power_key;
      bool observed_on = false;
      const bool observed_known = this->room_.observed(l.key, observed_on);
      jo["on"] = power ? !this->room_settings_.light_maintenance : observed_known && observed_on;
      jo["owner"] = "";
      jo["cause"] = "";
      jo["since_s"] = 0;
      jo["manual"] = false;
      jo["manual_until_s"] = nullptr;
      jo["manual_remaining_s"] = nullptr;
      jo["manual_by"] = nullptr;
      if (observed_known) {
        jo["observed"] = observed_on;
      } else {
        jo["observed"] = nullptr;
      }
      jo["manual_cmd"] = nullptr;
      write_duty(jo, l.key);
      observation(jo, l.key);
      listed.insert(l.key);
    }
  }

  JsonArray ctrls = doc["controllers"].to<JsonArray>();
  const auto &steps = this->room_.controller_steps();
  const auto &controllers = this->room_.controllers();
  for (size_t i = 0; i < controllers.size() && i < steps.size(); i++) {
    JsonObject c = ctrls.add<JsonObject>();
    c["id"] = controllers[i].config().id;
    c["variable"] = to_string(controllers[i].config().variable);
    c["active"] = steps[i].active;
    c["why"] = to_string(steps[i].why);
    c["no_data"] = steps[i].no_data;
    const auto &cfg = controllers[i].config();
    // Qué salidas toma de verdad, por rol suyo (con `keys`, sin el aire del módulo): Estado y Control leen esto.
    JsonObject takes = c["takes"].to<JsonObject>();
    for (const auto &[role, keys] : this->room_.outputs_taken(cfg)) {
      JsonArray lista = takes[role].to<JsonArray>();
      for (const auto &key : keys) lista.add(key);
    }
    if (cfg.source.op == SourceOp::AVERAGE || cfg.source.op == SourceOp::MIN || cfg.source.op == SourceOp::MAX ||
        cfg.source.op == SourceOp::FIRST) {
      auto members = c["members"].to<JsonObject>();
      // FIRST: cuenta los vigentes (con uno caído se ve «1 de 2») y avisa si el que manda es el respaldo.
      const Source vigentes{cfg.source.op == SourceOp::FIRST ? SourceOp::AVERAGE : cfg.source.op, cfg.source.points};
      const auto used = source_members(this->room_.signals(), vigentes, cfg.variable, now_ms, this->room_.leaf_offset_now());
      if (cfg.source.op == SourceOp::FIRST) members["backup"] = !used.empty() && used.front() != cfg.source.points.front();
      members["used"] = used.size();
      members["expected"] = cfg.source.points.size();
      auto included = members["included"].to<JsonArray>();
      auto excluded = members["excluded"].to<JsonArray>();
      for (const auto &point : cfg.source.points) {
        if (std::find(used.begin(), used.end(), point) != used.end()) included.add(point);
        else excluded.add(point);
      }
    }
    if (std::isfinite(steps[i].value))
      c["value"] = steps[i].value;
    // Con promedio, value es lo que decide el mando y reading la lectura cruda que se muestra.
    if (std::isfinite(steps[i].reading) && steps[i].reading != steps[i].value)
      c["reading"] = steps[i].reading;
    if (std::isfinite(steps[i].target))
      c["target"] = steps[i].target;
    // Ciclo fijo: % del ciclo que anda y cuánto falta del ciclo. Sin el modo, ninguno de los dos.
    if (std::isfinite(steps[i].duty)) {
      c["duty"] = std::lround(100.0f * steps[i].duty);
      c["cycle_left_s"] = steps[i].cycle_left_ms / 1000U;
    }
  }

  JsonObject irr = doc["irrigation"].to<JsonObject>();
  irr["running"] = this->room_.irrigation().running();
  irr["zone"] = this->room_.irrigation().current_zone();
  const auto &irrigation = this->room_.irrigation();
  irr["queued"] = irrigation.queued();
  irr["stage"] = irrigation.stage();
  irr["stopping"] = irrigation.stopping();
  const auto reports_irrigation = [this, now_ms, &irrigation](const std::string &output, bool on) {
    if (output.empty()) return true;
    const OutputReport report = this->room_.reported_state(output, now_ms);
    return report.has_on && report.on == on &&
        (!irrigation.waiting_for_off_report(output) || ms_since(report.on_ms, now_ms) <= irrigation.stage_age_ms(now_ms));
  };
  bool irrigation_confirmed = false;
  if (irrigation.pumping()) {
    const auto &pump = irrigation.active_pump();
    const OutputReport pump_report = this->room_.reported_state(pump, now_ms);
    irrigation_confirmed = reports_irrigation(irrigation.active_valve(), true) &&
        (pump.empty() || (pump_report.has_on && pump_report.on &&
                         ms_since(pump_report.on_ms, now_ms) <= irrigation.stage_age_ms(now_ms)));
  } else if (!irrigation.running() && irrigation.queued() == 0 && !this->room_.irrigation_test().active) {
    const auto &config = irrigation.config();
    irrigation_confirmed = (config.pressure_switch || reports_irrigation(config.pump, false)) &&
        std::all_of(config.zone_valves.begin(), config.zone_valves.end(),
                    [&](const std::string &key) { return reports_irrigation(key, false); });
  }
  irr["confirmed"] = irrigation_confirmed;
  if (this->irrigation_boot_zone_ == 0) irr["interrupted_boot"] = nullptr;
  else {
    auto interrupted = irr["interrupted_boot"].to<JsonObject>();
    interrupted["zone"] = this->irrigation_boot_zone_;
    interrupted["stage"] = this->irrigation_boot_stage_;
  }
  // Segundos pausada (null si no lo está): la web muestra desde cuándo.
  if (irrigation.paused()) irr["pausa_s"] = irrigation.paused_for_ms(now_ms) / 1000U;
  else irr["pausa_s"] = nullptr;
  irr["pressure_switch"] = this->room_settings_.pressure_switch;
  irr["flow_check_s"] = this->room_settings_.flow_check_s;
  irr["flow_min"] = this->room_settings_.flow_min;
  irr["grace_s"] = this->room_settings_.grace_s;
  // Salidas de riego de la config viva (bomba y válvulas): sin las vacías.
  auto riego_outputs = irr["outputs"].to<JsonArray>();
  if (!irrigation.config().pump.empty()) riego_outputs.add(irrigation.config().pump);
  for (const auto &valve : irrigation.config().zone_valves) {
    if (!valve.empty()) riego_outputs.add(valve);
  }
  // Minutos pedidos (sin cebado) de la corrida en curso: "Deshacer" de Parar riego la relanza tal cual.
  if (irrigation.running()) irr["minutes"] = static_cast<double>(irrigation.current_requested_ms()) / 60000.0;
  else irr["minutes"] = nullptr;
  const int64_t remaining_ms = irrigation.remaining_ms(now_ms);
  if (remaining_ms < 0) irr["remaining_s"] = nullptr;
  else irr["remaining_s"] = (remaining_ms + 999) / 1000;
  irr["total_remaining_s"] = (irrigation.total_remaining_ms(now_ms) + 999) / 1000;
  // Prueba de riego en curso (kind, zona 0 si es bomba, segundos restantes); null si no hay.
  const auto &irr_test = this->room_.irrigation_test();
  if (!irr_test.active) irr["test"] = nullptr;
  else {
    auto test_view = irr["test"].to<JsonObject>();
    test_view["kind"] = irr_test.pump ? "pump" : "zone";
    test_view["zone"] = irr_test.zone;
    const uint32_t elapsed_ms = now_ms - irr_test.start_ms;
    const uint32_t left_ms = elapsed_ms >= irr_test.duration_ms ? 0 : irr_test.duration_ms - elapsed_ms;
    test_view["remaining_s"] = (left_ms + 999) / 1000;
  }
  auto queue = irr["queue"].to<JsonArray>();
  for (const auto &job : irrigation.queue_views()) {
    auto item = queue.add<JsonObject>();
    item["zone"] = job.zone;
    item["minutes"] = static_cast<double>(job.duration_ms) / 60000.0;
  }
  if (this->last_irrigation_zone_ == 0) irr["last"] = nullptr;
  else {
    auto last = irr["last"].to<JsonObject>();
    last["zone"] = this->last_irrigation_zone_; last["seconds"] = this->last_irrigation_seconds_;
  }
  // Corridas de hoy (journal de Irrigation, sólo RAM): programa y manual, en orden de arranque. "next": turnos del
  // programa pendientes o en cola. ml sólo con caudal calibrado.
  const auto set_ml = [this](JsonObject o, int zone, double seconds, const char *key = "ml") {
    const size_t index = static_cast<size_t>(zone - 1);
    const float flow = index < this->room_settings_.programs.size() ? this->room_settings_.programs[index].flow_ml_min : 0.0f;
    if (flow > 0.0f) o[key] = seconds * static_cast<double>(flow) / 60.0;
    else o[key] = nullptr;
  };
  // El tiempo de actuación y el caudal calibrado estiman lo regado. El pedido se conserva por corrida.
  std::map<int, double> zone_seconds;
  // Un riego sin confirmación de fin del nodo no suma como agua dada: la zona aparece igual, con lo confirmado.
  for (const auto &r : this->room_.irrigation().runs())
    zone_seconds[r.zone] += irrigation.run_uncertain(r, now_ms) ? 0.0 : static_cast<double>(irrigation.run_effective_ms(r, now_ms)) / 1000.0;
  auto today_zones = irr["today_zones"].to<JsonArray>();
  for (const auto &entry : zone_seconds) {
    JsonObject o = today_zones.add<JsonObject>();
    o["zone"] = entry.first;
    o["s"] = entry.second;
    o["estimated"] = true;
    set_ml(o, entry.first, entry.second);
  }
  // Las últimas kTodayRuns corridas: un programa denso da cientos por día y el diario sólo se vacía al cambiar de día.
  // today_zones suma todas.
  auto today = irr["today"].to<JsonArray>();
  const auto &runs = this->room_.irrigation().runs();
  for (size_t i = runs.size() > kTodayRuns ? runs.size() - kTodayRuns : 0; i < runs.size(); ++i) {
    const auto &r = runs[i];
    const double seconds = static_cast<double>(r.requested_ms) / 1000.0;
    JsonObject o = today.add<JsonObject>();
    o["zone"] = r.zone;
    o["at"] = r.at;
    o["s"] = seconds;
    set_ml(o, r.zone, seconds);
    // Sin confirmación de fin: efectivo incierto, con la cota (lo transcurrido hasta perder contacto) y sin ml.
    const bool uncertain = irrigation.run_uncertain(r, now_ms);
    if (uncertain) {
      o["effective_s"] = nullptr;
      o["effective_ml"] = nullptr;
      o["effective_max_s"] = static_cast<double>(r.contact_ms) / 1000.0;
      o["uncertain"] = true;
    } else {
      const double effective_seconds = static_cast<double>(irrigation.run_effective_ms(r, now_ms)) / 1000.0;
      o["effective_s"] = effective_seconds;
      set_ml(o, r.zone, effective_seconds, "effective_ml");
    }
    o["estimated"] = true;
    o["interrupted"] = r.interrupted || uncertain;
    // Aditivos: id de la corrida (la web reconoce la nueva aunque el cambio de día vacíe el diario). Sale de la hora
    // de arranque (run_uid): no se repite entre reinicios y una restaurada conserva el suyo; sin hora, el número de
    // corrida de este arranque. stopped: la interrumpió un «Parar» pedido (detención), no una falla. Con fin incierto
    // no se afirma.
    o["id"] = r.uid != 0 ? r.uid : r.id;
    o["stopped"] = r.stopped && !uncertain;
    o["origin"] = r.owner == Owner::MANUAL ? "manual" : "programa";
    o["completed"] = r.completed && r.end_confirmed && !uncertain;
  }
  auto next = irr["next"].to<JsonArray>();
  for (const auto &s : this->room_.program_today()) {
    if (s.state != "pendiente" && s.state != "en cola") continue;
    const double seconds = static_cast<double>(s.ms) / 1000.0;
    char at[8];
    snprintf(at, sizeof(at), "%02u:%02u", static_cast<unsigned>(s.minute / 60), static_cast<unsigned>(s.minute % 60));
    JsonObject o = next.add<JsonObject>();
    o["zone"] = s.zone;
    o["at"] = at;
    o["s"] = seconds;
    set_ml(o, s.zone, seconds);
  }
  // Aditivo: de qué programa salen los turnos de hoy (general, el de la fase activa o el general por falta de uno propio).
  irr["program_source"] = this->room_.program_source();
  const std::string program_note = this->room_.program_note();
  if (program_note.empty()) irr["program_note"] = nullptr;
  else irr["program_note"] = program_note;
  // La preparación por zona (válvula, equipo, máximo, qué falta) va en GET /cp/api/irrigation/zones: Estado no la usa.

  JsonObject devs = doc["devices"].to<JsonObject>();
  int total = 0;
  int fresh_new = 0;
  int responding = 0;
  JsonArray silent = devs["silent"].to<JsonArray>();
  JsonArray pending = devs["pending"].to<JsonArray>();
  for (const auto &d : this->registry_.devices()) {
    if (d.status == DeviceStatus::NEW) {
      fresh_new++;
    } else {
      total++;
      const std::string contact = this->device_contact_(d, now_ms);
      if (contact == "silent") silent.add(d.id);
      else if (contact == "pending") pending.add(d.id);
      else ++responding;
    }
  }
  devs["total"] = total;
  devs["new"] = fresh_new;
  devs["responding"] = responding;
  return ApiResponse{200, to_json(doc)};
}

std::string Master::login_page(bool clave_mala) const {
  const bool fabrica = this->settings_.web_password_enabled && this->settings_.web_password == kFactoryWebPassword;
  std::string html =
      "<!doctype html><html lang=\"es\"><meta charset=\"utf-8\">"
      "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\"><title>Canopilot</title>"
      "<body style=\"font-family:system-ui,sans-serif;max-width:32em;margin:3em auto;padding:0 1em;line-height:1.5\">"
      "<h1>Canopilot</h1>";
  html += clave_mala ? "<p>Usuario o contraseña incorrectos.</p>" : "<p>El navegador te va a pedir usuario y contraseña.</p>";
  if (fabrica)
    html += "<p>La primera vez: <b>admin</b> / <b>canopilot</b>. Cambiala en Ajustes al entrar.</p>";
  else
    html += "<p>Usuario: <b>admin</b></p>";
  html += clave_mala ? "<hr><p lang=\"en\">Wrong user name or password.</p>"
                     : "<hr><p lang=\"en\">Your browser will ask for a user name and password.</p>";
  if (fabrica)
    html += "<p lang=\"en\">First time: <b>admin</b> / <b>canopilot</b>. Change it in Settings once inside.</p>";
  else
    html += "<p lang=\"en\">User: <b>admin</b></p>";
  html += "</body></html>";
  return html;
}

}  // namespace cp
