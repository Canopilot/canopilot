#include <cmath>
#include <string>

#include <ArduinoJson.h>

#include "fakes.h"
#include "harness.h"
#include "master.h"

using namespace cp;
using namespace cptest;

namespace {
constexpr uint32_t DAY = 24U * 60U * 60U * 1000U;
constexpr uint32_t MINUTE = 60000;
// Tolerancia de los tests de borde: una cubeta de 10 min sobre 24 h (~0.69 puntos). El ON de un
// tramo recortado se prorratea dentro de la cubeta parcial, asi que el error es como mucho esa
// cubeta (ver output_duty.h).
constexpr float kBucketTolPct = 100.0f * static_cast<float>(kDutyBucketMs) / static_cast<float>(kDutyWindowMs);

float duty(const Room &room, const std::string &output, uint32_t now) {
  float value = NAN;
  room.signals().get(output + "_duty", now, value);
  return value;
}

void feed(Room &room, uint32_t start, uint32_t duration, bool on, const std::string &key = "p/deshumidificador") {
  for (uint32_t elapsed = 0; elapsed <= duration; elapsed += MINUTE) {
    room.on_device_state(key, on, no_time(), start + elapsed);
    room.tick(no_time(), start + elapsed);
  }
}

SseEvent event(const std::string &data) { return SseEvent{"state", data, ""}; }

void confirm(Master &master) {
  master.on_discovered(DriverKind::ESPHOME, "10.0.0.1", "p", false, 0);
  CHECK_EQ(master.api("POST", "/cp/api/devices/confirm", "",
                     R"({"id":"p","links":[{"entity":"switch/Deshumidificador","key":"alias/deshumidificador"}]})",
                     no_time(), 0).status, 200);
}

void ping(Master &master, uint32_t now) {
  master.on_esphome_event("p", SseEvent{"ping", "", ""}, no_time(), now);
}
}  // namespace

TEST_CASE("duty: clave maxima de salida sirve en disparador y condicion SENSOR") {
  Rule rule;
  rule.id = "max-key";
  rule.trigger.kind = TriggerKind::SENSOR;
  rule.trigger.key = std::string(64, 'x') + "_duty";
  rule.trigger.value = 99.9f;
  rule.trigger.sustain_ms = 3 * DAY;
  Condition condition;
  condition.kind = ConditionKind::SENSOR;
  condition.key = rule.trigger.key;
  condition.value = 90.0f;
  rule.conditions.push_back(condition);
  Action action;
  action.kind = ActionKind::NOTIFY;
  action.text = "duty alto";
  rule.actions.push_back(action);
  JsonDocument doc;
  write_rules(doc.to<JsonObject>(), {rule});
  std::vector<Rule> loaded;
  std::string error;
  CHECK(read_rules(doc.as<JsonObjectConst>(), loaded, error));
  if (!loaded.empty()) {
    CHECK_EQ(loaded.front().trigger.key, rule.trigger.key);
    CHECK_EQ(loaded.front().trigger.sustain_ms, 3 * DAY);
  }
}

TEST_CASE("duty: requiere 24 h completas y usa observado, no ordenado") {
  FakeIo io;
  Room room(&io, nullptr, nullptr);
  room.manual("p/deshumidificador", true, 0);
  room.tick(no_time(), 0);
  CHECK(std::isnan(duty(room, "p/deshumidificador", 0)));
  feed(room, 0, DAY - MINUTE, false);
  CHECK(std::isnan(duty(room, "p/deshumidificador", DAY - MINUTE)));
  room.on_device_state("p/deshumidificador", false, no_time(), DAY - 1);
  room.tick(no_time(), DAY - 1);
  CHECK(std::isnan(duty(room, "p/deshumidificador", DAY - 1)));
  room.tick(no_time(), DAY);
  CHECK_NEAR(duty(room, "p/deshumidificador", DAY), 0.0f, 0.0001f);
}

TEST_CASE("duty: ventana movil exacta, transiciones entre ticks y salidas independientes") {
  Room room(nullptr, nullptr, nullptr);
  // 12 h ON, 12 h OFF. El cambio tiene un desplazamiento de 123 ms.
  for (uint32_t t = 0; t <= DAY; t += MINUTE) {
    if (t == DAY / 2 + MINUTE)
      room.on_device_state("p/deshumidificador", false, no_time(), DAY / 2 + 123);
    room.on_device_state("p/deshumidificador", t <= DAY / 2, no_time(), t);
    room.on_device_state("p/bomba", true, no_time(), t);
    room.tick(no_time(), t);
  }
  CHECK_NEAR(duty(room, "p/deshumidificador", DAY), 100.0 * (DAY / 2 + 123) / DAY, 0.000005);
  CHECK_NEAR(duty(room, "p/bomba", DAY), 100.0f, 0.0001f);
  feed(room, DAY, DAY / 4, false);
  CHECK_NEAR(duty(room, "p/deshumidificador", DAY + DAY / 4), 100.0 * (DAY / 4 + 123) / DAY, 0.000005);
  feed(room, DAY + DAY / 4, DAY, false);
  CHECK_NEAR(duty(room, "p/deshumidificador", 2 * DAY + DAY / 4), 0.0f, 0.0001f);
}

TEST_CASE("duty: millis wrap y reloj de pared invalido no afectan 24 h") {
  Room room(nullptr, nullptr, nullptr);
  const uint32_t start = UINT32_MAX - DAY / 2;
  feed(room, start, DAY, true);
  CHECK_NEAR(duty(room, "p/deshumidificador", start + DAY), 100.0f, 0.0001f);
  feed(room, start + DAY, DAY / 2, false);
  CHECK_NEAR(duty(room, "p/deshumidificador", start + DAY + DAY / 2), 50.0f, 0.0001f);
}

TEST_CASE("duty: silencio invalida y recuperacion exige nueva cobertura completa") {
  Room room(nullptr, nullptr, nullptr);
  feed(room, 0, DAY, true);
  CHECK_NEAR(duty(room, "p/deshumidificador", DAY), 100.0f, 0.0001f);
  const uint32_t back = DAY + kDefaultDeviceSilentMs;
  // El informe llega antes del tick: no debe esconder el hueco.
  room.on_device_state("p/deshumidificador", true, no_time(), back);
  room.tick(no_time(), back);
  CHECK(std::isnan(duty(room, "p/deshumidificador", back)));
  feed(room, back, DAY - MINUTE, true);
  CHECK(std::isnan(duty(room, "p/deshumidificador", back + DAY - MINUTE)));
  feed(room, back + DAY - MINUTE, MINUTE, true);
  CHECK_NEAR(duty(room, "p/deshumidificador", back + DAY), 100.0f, 0.0001f);
}

TEST_CASE("duty: SENSOR sustain de tres dias no rearma con NaN; exige salir de la banda") {
  FakeNotifier notifier;
  Room room(nullptr, &notifier, nullptr);
  RoomConfig config;
  Rule rule;
  rule.id = "deshumidificador-saturado";
  rule.trigger.kind = TriggerKind::SENSOR;
  rule.trigger.key = "p/deshumidificador_duty";
  rule.trigger.compare = Compare::ABOVE;
  rule.trigger.value = 99.9f;
  rule.trigger.sustain_ms = 3 * DAY;
  Action action;
  action.kind = ActionKind::NOTIFY;
  action.text = "deshumidificador al 100 % hace tres dias";
  rule.actions.push_back(action);
  config.rules.push_back(rule);
  room.configure(config);
  feed(room, 0, 4 * DAY - MINUTE, true);
  CHECK(notifier.texts.empty());
  feed(room, 4 * DAY - MINUTE, 2 * MINUTE, true);
  CHECK_EQ(notifier.texts.size(), 1U);
  const uint32_t back = 4 * DAY + MINUTE + kDefaultDeviceSilentMs;
  room.tick(no_time(), back);
  CHECK(std::isnan(duty(room, "p/deshumidificador", back)));
  feed(room, back, 4 * DAY, true);
  // También puede haber un aviso de dispositivo silencioso.
  size_t alerts = 0;
  for (const auto &text : notifier.texts)
    alerts += text == action.text;
  CHECK_EQ(alerts, 1U);
  feed(room, back + 4 * DAY, DAY, false);
  feed(room, back + 5 * DAY, 4 * DAY, true);
  alerts = 0;
  for (const auto &text : notifier.texts)
    alerts += text == action.text;
  CHECK_EQ(alerts, 2U);
}

TEST_CASE("duty: ESPHome sin nuevos flancos, alias, API, datalog y grafico") {
  FakeLog log;
  Master master(nullptr, &log, nullptr);
  master.begin();
  confirm(master);
  bool listed = false;
  master.room().signals().for_each(0, [&](const std::string &key, float value, uint32_t, bool fresh) {
    if (key == "alias/deshumidificador_duty") {
      listed = true;
      CHECK(std::isnan(value));
      CHECK(!fresh);
    }
  });
  CHECK(listed);
  master.on_esphome_event("p", event(R"({"id":"switch/Deshumidificador","state":"ON"})"), no_time(), 0);
  for (uint32_t t = 0; t <= DAY; t += MINUTE) {
    ping(master, t);
    master.tick(at_second(t / 1000), t);
    master.take_outbox();
  }
  CHECK_NEAR(duty(master.room(), "alias/deshumidificador", DAY), 100.0f, 0.0001f);
  const auto *series = master.chart().series("alias/deshumidificador_duty");
  CHECK(series != nullptr);
  if (series != nullptr) {
    CHECK_EQ(series->size(), 1U);
    CHECK_NEAR(series->back().value, 100.0f, 0.0001f);
  }
  size_t samples = 0;
  for (const auto &record : log.records) {
    if (record.kind == LogKind::SENSOR && record.id == "alias/deshumidificador_duty") {
      samples++;
      CHECK_NEAR(std::stof(record.value), 100.0f, 0.0001f);
    }
  }
  CHECK_EQ(samples, 1U);
  JsonDocument state;
  deserializeJson(state, master.api("GET", "/cp/api/state", "", "", at_second(DAY / 1000), DAY).body);
  bool split_listed = false;
  for (JsonObjectConst output : state["outputs"].as<JsonArrayConst>()) {
    if (output["key"] != "alias/deshumidificador") continue;
    split_listed = true;
    CHECK(output["duty_24h"]["day"]["on_s"].is<uint32_t>());
    CHECK(output["duty_24h"]["day"]["covered_s"].is<uint32_t>());
    CHECK(output["duty_24h"]["day"]["pct"].isNull() || output["duty_24h"]["day"]["pct"].is<double>());
    CHECK(output["duty_24h"]["night"]["covered_s"].is<uint32_t>());
    CHECK(output["duty_24h"]["unknown"]["covered_s"].is<uint32_t>());
  }
  CHECK(split_listed);
  bool api_listed = false;
  for (JsonObjectConst sensor : state["sensors"].as<JsonArrayConst>()) {
    if (sensor["key"] == "alias/deshumidificador_duty") {
      api_listed = true;
      CHECK_NEAR(sensor["value"].as<float>(), 100.0f, 0.0001f);
    }
  }
  CHECK(api_listed);
  JsonDocument data;
  deserializeJson(data, master.api("GET", "/cp/api/data", "key=alias/deshumidificador_duty", "", no_time(), DAY).body);
  CHECK_EQ(data["samples"].size(), 1U);
}

TEST_CASE("duty: todos los drivers y dominios de salida, solo confirmados") {
  DeviceRegistry registry;
  DeviceGateway gateway(&registry);
  Room room(nullptr, nullptr, nullptr);
  registry.add_manual(DriverKind::ESPHOME, "10.0.0.1", "e");
  registry.add_manual(DriverKind::SHELLY, "10.0.0.2", "s");
  registry.add_manual(DriverKind::TASMOTA, "10.0.0.3", "t");
  registry.confirm("e", "", "cuarto", "", {{"light/Luz", "e/luz", ""}, {"climate/Aire", "e/aire", ""}});
  registry.confirm("s", "", "cuarto", "", {{"switch:0", "s/relay", ""}});
  registry.confirm("t", "", "cuarto", "", {{"POWER1", "t/relay", ""}});
  for (uint32_t t = 0; t <= DAY; t += MINUTE) {
    gateway.on_esphome_event("e", event(R"({"id":"light/Luz","state":"ON"})"), room, no_time(), t);
    gateway.on_esphome_event("e", event(R"({"id":"climate/Aire","mode":"COOL"})"), room, no_time(), t);
    gateway.on_shelly_status("s", R"({"id":0,"output":true})", room, no_time(), t);
    gateway.on_tasmota_status("t", R"({"POWER":"ON"})", room, no_time(), t);
    room.tick(no_time(), t);
  }
  for (const auto &key : {"e/luz", "e/aire", "s/relay", "t/relay"})
    CHECK_NEAR(duty(room, key, DAY), 100.0f, 0.0001f);
  Room unconfirmed(nullptr, nullptr, nullptr);
  registry.find("s")->status = DeviceStatus::NEW;
  gateway.on_shelly_status("s", R"({"id":0,"output":true})", unconfirmed, no_time(), 0);
  size_t count = 0;
  unconfirmed.signals().for_each(0, [&](const std::string &, float, uint32_t, bool) { count++; });
  CHECK_EQ(count, 0U);
}

TEST_CASE("duty: quitar o reasignar salida descarta historia, editar reglas la conserva") {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  confirm(master);
  master.on_esphome_event("p", event(R"({"id":"switch/Deshumidificador","state":"ON"})"), no_time(), 0);
  for (uint32_t t = 0; t <= DAY; t += MINUTE) {
    ping(master, t);
    master.tick(no_time(), t);
    master.take_outbox();
  }
  CHECK_NEAR(duty(master.room(), "alias/deshumidificador", DAY), 100.0f, 0.0001f);
  CHECK_EQ(master.api("POST", "/cp/api/rules", "", R"({"rules":[]})", no_time(), DAY).status, 200);
  CHECK_NEAR(duty(master.room(), "alias/deshumidificador", DAY), 100.0f, 0.0001f);
  CHECK_EQ(master.api("POST", "/cp/api/devices/confirm", "",
                     R"({"id":"p","links":[{"entity":"switch/Otro","key":"alias/deshumidificador"}]})", no_time(), DAY).status, 200);
  CHECK(std::isnan(duty(master.room(), "alias/deshumidificador", DAY)));
  CHECK_EQ(master.api("POST", "/cp/api/devices/remove", "", R"({"id":"p"})", no_time(), DAY).status, 200);
  bool found = false;
  master.room().signals().for_each(DAY, [&](const std::string &key, float, uint32_t, bool) {
    found = found || key == "alias/deshumidificador_duty";
  });
  CHECK(!found);
}

TEST_CASE("duty: ping tras silencio no resucita estado y reinicio no inventa historia") {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  confirm(master);
  master.on_esphome_event("p", event(R"({"id":"switch/Deshumidificador","state":"ON"})"), no_time(), 0);
  for (uint32_t t = 0; t <= DAY; t += MINUTE) {
    ping(master, t);
    master.room().tick(no_time(), t);
  }
  CHECK_NEAR(duty(master.room(), "alias/deshumidificador", DAY), 100.0f, 0.0001f);
  const uint32_t back = DAY + kDefaultDeviceSilentMs;
  for (uint32_t t = back; t <= back + DAY; t += MINUTE) {
    ping(master, t);
    master.room().tick(no_time(), t);
  }
  CHECK(std::isnan(duty(master.room(), "alias/deshumidificador", back + DAY)));
  Master restarted(nullptr, nullptr, nullptr);
  restarted.begin();
  confirm(restarted);
  CHECK(std::isnan(duty(restarted.room(), "alias/deshumidificador", 0)));
}

TEST_CASE("duty: demasiados tramos no vacian la ventana de 24 h") {
  Room room(nullptr, nullptr, nullptr);
  feed(room, 0, DAY, true);
  CHECK_NEAR(duty(room, "p/deshumidificador", DAY), 100.0f, 0.0001f);
  for (uint32_t i = 1; i <= 1100; i++) {
    room.on_device_state("p/deshumidificador", i % 2 == 0, no_time(), DAY + i);
    room.tick(no_time(), DAY + i);
  }
  CHECK(std::isfinite(duty(room, "p/deshumidificador", DAY + 1100)));
  CHECK_NEAR(duty(room, "p/deshumidificador", DAY + 1100), 100.0f, kBucketTolPct);
  feed(room, DAY + 1100, DAY, false);
  CHECK_NEAR(duty(room, "p/deshumidificador", 2 * DAY + 1100), 0.0f, kBucketTolPct);
}

TEST_CASE("duty: pulsos de 5 s cada 125 s 48 h no vacian la ventana de 24 h y quedan en memoria fija") {
  // Dos transiciones cada 125 s: mas de 1024 tramos por dia. Real en ventana: 5 / 125 = 4 %.
  CHECK(sizeof(OutputDuty) <= 4096U);
  OutputDuty duty;
  for (uint32_t second = 0; second <= 48U * 3600U; second++) {
    duty.observe(second % 125 < 5, second * 1000U);
    if (second >= 24U * 3600U && second % 3600U == 0) {
      CHECK(std::isfinite(duty.percent()));
      CHECK_NEAR(duty.percent(), 4.0f, 1.0f);
    }
  }
}

TEST_CASE("duty cycle: unknown separado, OFF vale cero y un hueco invalida cobertura; millis wrap") {
  Room room(nullptr, nullptr, nullptr);
  room.on_device_state("p/relay", true, no_time(), 0);
  room.tick(no_time(), MINUTE);
  const auto *room_duty = room.output_duty("p/relay");
  CHECK(room_duty != nullptr);
  if (room_duty != nullptr) CHECK_EQ(room_duty->cycle_summary().unknown.covered_ms, MINUTE);

  OutputDuty duty;
  const uint32_t start = UINT32_MAX - 500U;
  duty.observe(true, start, DutyCycle::UNKNOWN);
  duty.advance(start + 1000U, true, DutyCycle::DAY);
  duty.advance(start + 3000U, true, DutyCycle::NIGHT);
  duty.observe(false, start + 3000U, DutyCycle::NIGHT);
  duty.advance(start + 5000U, true, DutyCycle::UNKNOWN);
  const auto split = duty.cycle_summary();
  CHECK_EQ(split.unknown.covered_ms, 1000U);
  CHECK_EQ(split.unknown.on_ms, 1000U);
  CHECK_EQ(split.day.covered_ms, 2000U);
  CHECK_EQ(split.day.on_ms, 2000U);
  CHECK_EQ(split.night.covered_ms, 2000U);
  CHECK_EQ(split.night.on_ms, 0U);  // OFF observado con cobertura; no es un hueco.
  CHECK(std::isnan(duty.percent()));
  duty.advance(start + 6000U, false, DutyCycle::DAY);
  const auto gap = duty.cycle_summary();
  CHECK_EQ(gap.day.covered_ms, 0U);
  CHECK_EQ(gap.night.covered_ms, 0U);
  CHECK_EQ(gap.unknown.covered_ms, 0U);  // live=false no se transforma en OFF.
  CHECK(std::isnan(duty.percent()));
}

TEST_CASE("duty cycle: usa fotoperíodo al arrancar y parte intervalos largos con offset histórico") {
  Room room(nullptr, nullptr, nullptr);
  RoomConfig config;
  config.output_sources["p/relay"] = RoomConfig::OutputSource{"p", "relay"};
  room.configure(config);
  const WallTime noon{true, 12 * 3600, 12 * 3600, 0};
  room.on_device_state("p/relay", true, noon, 0);
  room.tick(noon, 0);  // primera actualización de Light fija estado sin emitir LightEvent
  WallTime after_minute = noon;
  after_minute.epoch_s += 60;
  after_minute.sec_of_day += 60;
  room.tick(after_minute, MINUTE);
  const auto *room_duty = room.output_duty("p/relay");
  CHECK(room_duty != nullptr);
  if (room_duty != nullptr) {
    CHECK_EQ(room_duty->cycle_summary().day.covered_ms, MINUTE);
    CHECK_EQ(room_duty->cycle_summary().unknown.covered_ms, 0U);
  }

  OutputDuty duty;
  const DutyTimeContext before{true, 17 * 3600, 0, 6 * 60, 12 * 60};
  duty.observe(true, 0, before);
  const DutyTimeContext offset_changed{true, 19 * 3600, 3600, 6 * 60, 12 * 60};
  duty.advance(2U * 60U * 60U * 1000U, true, offset_changed);
  auto split = duty.cycle_summary();
  CHECK_EQ(split.day.covered_ms, 60U * 60U * 1000U);
  CHECK_EQ(split.night.covered_ms, 60U * 60U * 1000U);
  CHECK_EQ(split.day.on_ms, split.day.covered_ms);
  CHECK_EQ(split.night.on_ms, split.night.covered_ms);

  OutputDuty edited;
  const DutyTimeContext old_phase{true, 17 * 3600, 0, 6 * 60, 12 * 60};
  edited.observe(true, 0, old_phase);
  DutyTimeContext night_only = old_phase;
  night_only.epoch_s = 18 * 3600;
  night_only.light_minutes = 0;
  edited.advance(60U * 60U * 1000U, true, night_only);
  night_only.epoch_s += 3600;
  edited.advance(2U * 60U * 60U * 1000U, true, night_only);
  const auto after_edit = edited.cycle_summary();
  CHECK_EQ(after_edit.day.covered_ms, 60U * 60U * 1000U);  // La edición rige desde las 18:00.
  CHECK_EQ(after_edit.night.covered_ms, 60U * 60U * 1000U);

  duty.observe(false, 2U * 60U * 60U * 1000U, offset_changed);
  DutyTimeContext later = offset_changed;
  later.epoch_s += 3600;
  duty.advance(3U * 60U * 60U * 1000U, true, later);
  split = duty.cycle_summary();
  CHECK_EQ(split.night.covered_ms, 2U * 60U * 60U * 1000U);
  CHECK_EQ(split.night.on_ms, 60U * 60U * 1000U);  // OFF observado cubre el intervalo.
  CHECK(std::isnan(duty.percent()));
  duty.advance(4U * 60U * 60U * 1000U, false, later);
  split = duty.cycle_summary();
  CHECK_EQ(split.day.covered_ms, 0U);
  CHECK_EQ(split.night.covered_ms, 0U);
  CHECK_EQ(split.unknown.covered_ms, 0U);  // un hueco no se convierte en OFF.
}

TEST_CASE("duty: sensor con clave derivada no suplanta el porcentaje observado") {
  Room room(nullptr, nullptr, nullptr);
  room.on_device_state("p/deshumidificador", true, no_time(), 0);
  room.on_sensor("p/deshumidificador_duty", 100.0f, 0);
  CHECK(std::isnan(duty(room, "p/deshumidificador", 0)));
  feed(room, 0, DAY, false);
  room.on_sensor("p/deshumidificador_duty", 100.0f, DAY);
  CHECK_NEAR(duty(room, "p/deshumidificador", DAY), 0.0f, 0.0001f);
}

TEST_CASE("duty: reporte desconocido no cuenta como salida apagada") {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  confirm(master);
  master.on_esphome_event("p", event(R"({"id":"switch/Deshumidificador","state":"ON"})"), no_time(), 0);
  for (uint32_t t = 0; t <= DAY; t += MINUTE) {
    ping(master, t);
    master.room().tick(no_time(), t);
  }
  CHECK_NEAR(duty(master.room(), "alias/deshumidificador", DAY), 100.0f, 0.0001f);
  master.on_esphome_event("p", event(R"({"id":"switch/Deshumidificador","state":"UNKNOWN"})"), no_time(), DAY);
  CHECK(std::isnan(duty(master.room(), "alias/deshumidificador", DAY)));
  for (uint32_t t = DAY; t <= 2 * DAY; t += MINUTE) {
    ping(master, t);
    master.room().tick(no_time(), t);
  }
  CHECK(std::isnan(duty(master.room(), "alias/deshumidificador", 2 * DAY)));
}

TEST_CASE("arranques: 3 OFF->ON en el dia dan 3") {
  OutputDuty duty;
  DutyTimeContext ctx{true, 10 * 86400 + 8 * 3600, 0, 6 * 60, 12 * 60};
  const bool states[] = {false, true, true, false, true, false, true};
  uint32_t now = 0;
  for (bool on : states) {
    duty.observe(on, now, ctx);
    now += MINUTE;
    ctx.epoch_s += 60;
  }
  CHECK_EQ(duty.starts_today(), 3U);
}

TEST_CASE("arranques: cambio de dia deja 0") {
  OutputDuty duty;
  const int64_t start = 10 * 86400 + 23 * 3600 + 49 * 60;  // 23:49 hora local del dia 10
  uint32_t now = 0;
  const auto step = [&](bool on, int64_t minutes_after_start) {
    duty.observe(on, now, DutyTimeContext{true, start + minutes_after_start * 60, 0, 6 * 60, 12 * 60});
    now += MINUTE;
  };
  step(false, 0);  // 23:49 OFF
  step(true, 1);   // 23:50 ON: arranque del dia 10
  CHECK_EQ(duty.starts_today(), 1U);
  for (int64_t m = 2; m <= 16; ++m) step(true, m);  // ON pasando la medianoche, sin OFF
  CHECK_EQ(duty.starts_today(), 0U);  // 00:05 del dia 11
  step(false, 17);  // 00:06 OFF
  step(true, 18);   // 00:07 ON: arranque del dia 11
  CHECK_EQ(duty.starts_today(), 1U);
}

TEST_CASE("arranques: ON tras silencio o sin hora no cuenta") {
  OutputDuty duty;
  const int64_t base = 10 * 86400 + 8 * 3600;
  duty.observe(false, 0, DutyTimeContext{true, base, 0, 6 * 60, 12 * 60});
  duty.advance(MINUTE, false, DutyTimeContext{true, base + 60, 0, 6 * 60, 12 * 60});  // silencio
  duty.observe(true, 2U * MINUTE, DutyTimeContext{true, base + 120, 0, 6 * 60, 12 * 60});
  CHECK_EQ(duty.starts_today(), 0U);
  duty.observe(false, 3U * MINUTE, DutyTimeContext{true, base + 180, 0, 6 * 60, 12 * 60});
  duty.observe(true, 4U * MINUTE, DutyTimeContext{});  // ON sin hora valida
  CHECK_EQ(duty.starts_today(), 0U);
}

TEST_CASE("arranques: API expone starts_today de la salida con 3 arranques") {
  Master master(nullptr, nullptr, nullptr);
  master.begin();
  confirm(master);
  WallTime wall{true, 12 * 3600, 12 * 3600, 0};
  uint32_t now = 0;
  const bool states[] = {false, true, false, true, false, true};
  for (bool on : states) {
    master.on_esphome_event("p", event(on ? R"({"id":"switch/Deshumidificador","state":"ON"})"
                                          : R"({"id":"switch/Deshumidificador","state":"OFF"})"), wall, now);
    master.room().tick(wall, now);
    now += MINUTE;
    wall.epoch_s += 60;
    wall.sec_of_day += 60;
  }
  JsonDocument state;
  deserializeJson(state, master.api("GET", "/cp/api/state", "", "", no_time(), now).body);
  bool listed = false;
  for (JsonObjectConst output : state["outputs"].as<JsonArrayConst>()) {
    if (output["key"] != "alias/deshumidificador") continue;
    listed = true;
    CHECK_EQ(output["starts_today"].as<uint32_t>(), 3U);
  }
  CHECK(listed);
}
