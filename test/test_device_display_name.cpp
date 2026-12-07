#include "harness.h"
#include "devices.h"

using namespace cp;

namespace {
Device with_id(const std::string &id, const std::string &label = "") {
  Device d;
  d.id = id;
  d.label = label;
  return d;
}
}  // namespace

TEST_CASE("display_name: label no vacío gana sobre el ID") {
  CHECK_EQ(display_name(with_id("clima1", "Sala norte")), std::string("Sala norte"));
}

TEST_CASE("display_name: clima1 y cp-clima1 dan Clima 1") {
  CHECK_EQ(display_name(with_id("clima1")), std::string("Clima 1"));
  CHECK_EQ(display_name(with_id("cp-clima1")), std::string("Clima 1"));
}

TEST_CASE("display_name: co2 y cp-co2 dan CO₂") {
  CHECK_EQ(display_name(with_id("co2")), std::string("CO₂"));
  CHECK_EQ(display_name(with_id("cp-co2")), std::string("CO₂"));
}

TEST_CASE("display_name: cp-potencia da Potencia") {
  CHECK_EQ(display_name(with_id("cp-potencia")), std::string("Potencia"));
}

TEST_CASE("display_name: riego2 da Riego 2") {
  CHECK_EQ(display_name(with_id("riego2")), std::string("Riego 2"));
}

TEST_CASE("display_name: cp_mi-equipo da Mi equipo") {
  CHECK_EQ(display_name(with_id("cp_mi-equipo")), std::string("Mi equipo"));
}

TEST_CASE("display_name: clima-co2 y cp-clima-co2 dan Clima CO₂") {
  CHECK_EQ(display_name(with_id("clima-co2")), std::string("Clima CO₂"));
  CHECK_EQ(display_name(with_id("cp-clima-co2")), std::string("Clima CO₂"));
}
