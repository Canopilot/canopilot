// Aviso absoluto de humedad alta (Ajustes, Avisos). Con 88 % HR no avisaba nada, porque «Desvío de humedad»
// sólo cuenta contra el objetivo de un ambiente. Mira la lectura principal de HR (la fuente del primer ambiente de HR),
// avisa tras relative_sustain_min sobre el límite (85 % de fábrica; 0 = apagado) y vuelve 2 puntos adentro del límite.
#include <string>

#include <ArduinoJson.h>

#include "config_json.h"
#include "fakes.h"
#include "harness.h"
#include "master.h"
#include "room.h"

using namespace cp;
using cptest::at;

namespace {
constexpr uint32_t kMinute = 60000U;
constexpr uint32_t kDay = 24U * 60U * 60U * 1000U;
constexpr uint32_t kT0 = 1000000U;

RoomConfig config_with(Variable variable) {
  RoomConfig c;
  ControllerConfig cc;
  cc.id = to_string(variable);
  cc.variable = variable;
  cc.source = Source{SourceOp::SINGLE, {"clima"}};
  cc.band = band_floor(variable);
  cc.targets = {{"vege", {variable == Variable::RH ? 60.0f : 25.0f, variable == Variable::RH ? 60.0f : 25.0f}}};
  c.controllers.push_back(cc);
  return c;
}

// Un minuto de reloj por paso. Los desvíos relativos quedan apagados para que sólo hable el aviso absoluto, y el
// reloj de equipos y de sensores sin lectura no mete un aviso ajeno.
struct Setup {
  cptest::FakeIo io;
  cptest::FakeNotifier notify;
  Room room{&io, &notify, nullptr};
  explicit Setup(float limit = 85.0f, Variable variable = Variable::RH) {
    room.configure(config_with(variable));
    room.set_alert_timing(kDefaultAlertRepeatMs, kDay, kDay, kDefaultSignalMaxAgeMs);
    room.set_relative_alerts(0.0f, 0.0f, 0, 15U * kMinute);
    room.set_rh_alert(limit);
  }
  void minute(int n, float rh, bool sample = true) {
    const uint32_t now = kT0 + static_cast<uint32_t>(n) * kMinute;
    if (sample) room.on_sensor("clima/rh", rh, now, at(10, n % 60));
    room.tick(at(10, n % 60), now);
  }
  size_t active() { return room.alerts().active().count("rh-alta"); }
};
}  // namespace

TEST_CASE("humedad-alta: 88 % sostenido avisa a los 15 min con el texto pedido, no antes") {
  Setup t;
  for (int n = 0; n < 15; ++n) t.minute(n, 88.0f);
  CHECK_EQ(t.active(), 0U);
  CHECK(t.notify.texts.empty());
  t.minute(15, 88.0f);
  CHECK_EQ(t.active(), 1U);
  CHECK_EQ(t.notify.texts.size(), 1U);
  CHECK(t.notify.texts.size() == 1U && t.notify.texts[0] == "⚠️ Humedad alta: 88 % (límite 85 %)");
  CHECK_EQ(t.room.alerts().active().at("rh-alta").text, std::string("Humedad alta: 88 % (límite 85 %)"));
}

TEST_CASE("humedad-alta: vuelve con margen de 2 puntos, y justo en el límite no avisa") {
  Setup t;
  for (int n = 0; n <= 15; ++n) t.minute(n, 88.0f);
  CHECK_EQ(t.notify.texts.size(), 1U);
  t.minute(16, 84.0f);  // bajo el límite pero adentro del margen: sigue activo
  t.minute(17, 83.5f);
  CHECK_EQ(t.active(), 1U);
  CHECK_EQ(t.notify.texts.size(), 1U);
  t.minute(18, 82.5f);
  CHECK_EQ(t.active(), 0U);
  CHECK_EQ(t.notify.texts.size(), 2U);
  CHECK(t.notify.texts.size() == 2U && t.notify.texts[1] == "✅ Humedad normal de nuevo");
  // Ya cerrado, 85 % justo no es «sobre» el límite: no vuelve a abrir por más que dure.
  for (int n = 19; n <= 45; ++n) t.minute(n, 85.0f);
  CHECK_EQ(t.active(), 0U);
  CHECK_EQ(t.notify.texts.size(), 2U);
}

TEST_CASE("humedad-alta: bajar del límite antes de los 15 min reinicia la cuenta") {
  Setup t;
  for (int n = 0; n < 10; ++n) t.minute(n, 88.0f);
  t.minute(10, 80.0f);
  for (int n = 11; n <= 25; ++n) t.minute(n, 88.0f);  // sólo 14 min seguidos desde el minuto 11
  CHECK_EQ(t.active(), 0U);
  CHECK(t.notify.texts.empty());
  t.minute(26, 88.0f);
  CHECK_EQ(t.active(), 1U);
  CHECK_EQ(t.notify.texts.size(), 1U);
}

TEST_CASE("humedad-alta: 0 = apagado, sin ambiente de HR usa la HR más alta, y sin dato se cierra sin mensaje") {
  Setup off(0.0f);
  for (int n = 0; n <= 30; ++n) off.minute(n, 95.0f);
  CHECK_EQ(off.active(), 0U);
  CHECK(off.notify.texts.empty());

  // Sin ambiente de HR el aviso es absoluto igual: toma la HR más alta de la sala.
  Setup sin_hr(85.0f, Variable::TEMP);  // el único ambiente es de temperatura
  for (int n = 0; n <= 14; ++n) sin_hr.minute(n, 95.0f);
  CHECK_EQ(sin_hr.active(), 0U);
  for (int n = 15; n <= 30; ++n) sin_hr.minute(n, 95.0f);
  CHECK_EQ(sin_hr.active(), 1U);
  bool dijo = false;
  for (const auto &text : sin_hr.notify.texts) dijo = dijo || text.find("Humedad alta: 95") != std::string::npos;
  CHECK(dijo);

  Setup t;
  for (int n = 0; n <= 15; ++n) t.minute(n, 90.0f);
  CHECK_EQ(t.active(), 1U);
  t.minute(20, 0.0f, false);  // 5 min sin lectura nueva: el dato venció
  CHECK_EQ(t.active(), 0U);
  CHECK_EQ(t.notify.texts.size(), 1U);  // se cierra sin «✅»: no se sabe que bajó

  Setup apagado_en_caliente;
  for (int n = 0; n <= 15; ++n) apagado_en_caliente.minute(n, 90.0f);
  CHECK_EQ(apagado_en_caliente.active(), 1U);
  apagado_en_caliente.room.set_rh_alert(0.0f);
  apagado_en_caliente.minute(16, 90.0f);
  CHECK_EQ(apagado_en_caliente.active(), 0U);
  CHECK_EQ(apagado_en_caliente.notify.texts.size(), 1U);
}

TEST_CASE("humedad-alta: ajustes tienen default 85, persisten y sólo aceptan 0 o 50-100") {
  MasterSettings s;
  JsonDocument d;
  std::string error;
  write_master_settings(d.to<JsonObject>(), s, false);
  CHECK_NEAR(d["rh_high_pct"].as<float>(), 85, 0.01);
  for (const char *good : {R"({"rh_high_pct":0})", R"({"rh_high_pct":50})", R"({"rh_high_pct":100})", R"({"rh_high_pct":72.5})"}) {
    deserializeJson(d, good);
    CHECK(read_master_settings(d.as<JsonObjectConst>(), s, error, true));
  }
  JsonDocument out;
  write_master_settings(out.to<JsonObject>(), s, false);
  CHECK_NEAR(out["rh_high_pct"].as<float>(), 72.5, 0.01);
  for (const char *bad : {R"({"rh_high_pct":49})", R"({"rh_high_pct":0.5})", R"({"rh_high_pct":101})", R"({"rh_high_pct":-1})"}) {
    deserializeJson(d, bad);
    CHECK(!read_master_settings(d.as<JsonObjectConst>(), s, error, true));
    CHECK(error.find("rh_high_pct") != std::string::npos);
  }
  // Un POST sin el campo conserva el que había.
  deserializeJson(d, R"({"relative_temp_c":3})");
  CHECK(read_master_settings(d.as<JsonObjectConst>(), s, error, true));
  CHECK_NEAR(s.rh_high_pct, 72.5, 0.01);
}

TEST_CASE("humedad-alta: el master pasa el límite al cuarto (85 de fábrica, y el que se guarda en Ajustes)") {
  const auto run = [](Master &m) {
    m.room().configure(config_with(Variable::RH));
    m.room().set_alert_timing(kDefaultAlertRepeatMs, kDay, kDay, kDefaultSignalMaxAgeMs);
    for (int n = 0; n <= 16; ++n) {
      const uint32_t now = kT0 + static_cast<uint32_t>(n) * kMinute;
      m.room().on_sensor("clima/rh", 88.0f, now, at(10, n));
      m.room().tick(at(10, n), now);
    }
    return m.room().alerts().active().count("rh-alta");
  };
  Master de_fabrica(nullptr, nullptr, nullptr);
  de_fabrica.begin();
  CHECK_EQ(de_fabrica.settings().rh_high_pct, 85.0f);
  CHECK_EQ(run(de_fabrica), 1U);

  Master mas_alto(nullptr, nullptr, nullptr);
  mas_alto.begin();
  CHECK_EQ(mas_alto.api("POST", "/cp/api/settings", "", R"({"rh_high_pct":90})", at(10, 0), 0).status, 200);
  CHECK_EQ(run(mas_alto), 0U);
}
