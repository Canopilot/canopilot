#include "harness.h"
#include "tod.h"

using namespace cp;

TEST_CASE("tod: 60 min antes de las 00:30 son las 23:30") {
  CHECK_EQ(tod_wrap(30 - 60), 23 * 60 + 30);
}

TEST_CASE("tod: pasar de medianoche vuelve al día") {
  CHECK_EQ(tod_wrap(1440), 0);
  CHECK_EQ(tod_wrap(1441), 1);
  CHECK_EQ(tod_wrap(-1440 * 3 - 1), 1439);
}

TEST_CASE("tod: minutos hasta un horario cruzando medianoche") {
  CHECK_EQ(tod_until(22 * 60, 4 * 60), 6 * 60);
  CHECK_EQ(tod_until(4 * 60, 4 * 60), 0);
}
