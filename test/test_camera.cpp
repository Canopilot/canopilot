// Tests de components/cp_core/camera.h: ids, fechas, nombres de foto, tomas programadas, config y cuadro compartido.
#include <atomic>
#include <chrono>
#include <string>
#include <thread>

#include "camera.h"
#include "harness.h"

using namespace cp::camera;

namespace {

struct FakeCam {
  int calls = 0;
  bool ok = true;
  std::string data = "A";
  bool shoot(std::string &jpeg) {
    ++calls;
    if (!ok) return false;
    jpeg = data;
    return true;
  }
};

}  // namespace

TEST_CASE("camara: id valido es [a-z0-9-]{1,32}") {
  CHECK(valid_id("a-1"));
  CHECK(valid_id(std::string(32, 'x')));
  CHECK(!valid_id(""));
  CHECK(!valid_id(std::string(33, 'x')));
  CHECK(!valid_id("A"));
  CHECK(!valid_id("a_b"));
  CHECK(!valid_id("a/../x"));
}

TEST_CASE("camara: fecha valida AAAA-MM-DD, sin path traversal") {
  CHECK(valid_date("2026-10-16"));
  CHECK(!valid_date("2026-1-16"));
  CHECK(!valid_date("2026-13-01"));
  CHECK(!valid_date("2026-10-00"));
  CHECK(!valid_date("../etc/pa"));
  CHECK(!valid_date("2026-10-1x"));
}

TEST_CASE("camara: nombre de foto HHMMSS-mmm.jpg, validado y generado") {
  CHECK(photo_name(45296, 7) == "123456-007.jpg");
  CHECK(valid_photo_name("123456-007.jpg"));
  CHECK(valid_photo_name(photo_name(86399, 999)));
  CHECK(!valid_photo_name("../x.jpg"));
  CHECK(!valid_photo_name("123456-007.png"));
  CHECK(!valid_photo_name("246000-000.jpg"));
  CHECK(!valid_photo_name("12345-007.jpg"));
}

TEST_CASE("camara: photo_times reparte n tomas centradas en tramos iguales") {
  // luz 06:00 a 18:00, 2 tomas: 09:00 y 15:00
  const auto t = photo_times(21600, 43200, 2);
  CHECK(t.size() == 2);
  CHECK(t.size() == 2 && t[0] == 32400);
  CHECK(t.size() == 2 && t[1] == 54000);
  CHECK(photo_times(21600, 43200, 0).empty());
  CHECK(photo_times(21600, 0, 3).empty());
}

TEST_CASE("camara: photo_times con luz que cruza medianoche da la hora del dia") {
  // luz 18:00 a 06:00 (12 h), 1 toma centrada: 00:00
  const auto one = photo_times(64800, 43200, 1);
  CHECK(one.size() == 1 && one[0] == 0);
  // luz 20:00 a 04:00 (8 h), 3 tomas: 21:20, 00:00, 02:40
  const auto three = photo_times(72000, 28800, 3);
  CHECK(three.size() == 3);
  CHECK(three.size() == 3 && three[0] == 76800);
  CHECK(three.size() == 3 && three[1] == 0);
  CHECK(three.size() == 3 && three[2] == 9600);
}

TEST_CASE("camara: photo_times con n mayor que los segundos de luz sigue dando n tomas dentro de la luz") {
  const auto t = photo_times(1000, 3, 10);
  CHECK(t.size() == 10);
  bool inside = t.size() == 10;
  for (uint32_t s : t) inside = inside && s >= 1000 && s < 1003;
  CHECK(inside);
}

TEST_CASE("camara: due_photo dispara en [t, t+grace) y respeta done_mask") {
  const std::vector<uint32_t> times{32400};
  CHECK(due_photo(times, 32400, 0) == 0);
  CHECK(due_photo(times, 32519, 0) == 0);
  CHECK(due_photo(times, 32520, 0) == -1);
  CHECK(due_photo(times, 32399, 0) == -1);
  CHECK(due_photo(times, 32400, 1) == -1);
}

TEST_CASE("camara: due_photo cruza medianoche y de a una toma por llamada") {
  const std::vector<uint32_t> wrap{86390};
  CHECK(due_photo(wrap, 5, 0) == 0);
  CHECK(due_photo(wrap, 86399, 0) == 0);
  CHECK(due_photo(wrap, 200, 0) == -1);
  const std::vector<uint32_t> two{100, 200};
  CHECK(due_photo(two, 210, 0) == 0);
  CHECK(due_photo(two, 210, 1) == 1);
  CHECK(due_photo(two, 210, 3) == -1);
}

TEST_CASE("camara: read_config descarta id invalido o repetido y acota rangos") {
  const std::string json =
      R"([{"id":"cam-1","name":"Patio","host":"10.0.0.5","port":8080,"photos_per_day":99,"live_interval_s":0},)"
      R"({"id":"Bad Id"},{"id":"cam-1","host":"x"},{"id":"cam-2","port":70000}])";
  const auto cams = read_config(json);
  CHECK(cams.size() == 2);
  CHECK(cams.size() == 2 && cams[0].id == "cam-1");
  CHECK(cams.size() == 2 && cams[0].photos_per_day == 48);
  CHECK(cams.size() == 2 && cams[0].live_interval_s == 1);
  CHECK(cams.size() == 2 && cams[1].id == "cam-2");
  CHECK(cams.size() == 2 && cams[1].port == 65535);
  CHECK(cams.size() == 2 && cams[1].photos_per_day == 4);
  CHECK(read_config("no es json").empty());
  CHECK(read_config("{}").empty());
}

TEST_CASE("camara: write_config y read_config vuelven a la misma lista") {
  Config c;
  c.id = "patio-2";
  c.name = "Patio 2";
  c.host = "cam2.local";
  c.port = 81;
  c.photos_per_day = 6;
  c.live_interval_s = 5;
  const auto back = read_config(write_config({c}));
  CHECK(back.size() == 1);
  CHECK(back.size() == 1 && back[0].id == "patio-2");
  CHECK(back.size() == 1 && back[0].name == "Patio 2");
  CHECK(back.size() == 1 && back[0].host == "cam2.local");
  CHECK(back.size() == 1 && back[0].port == 81);
  CHECK(back.size() == 1 && back[0].photos_per_day == 6);
  CHECK(back.size() == 1 && back[0].live_interval_s == 5);
}

TEST_CASE("camara frame: reusa el cuadro dentro de interval_ms sin capturar") {
  Shared s;
  FakeCam cam;
  std::string out;
  auto cap = [&cam](std::string &j) { return cam.shoot(j); };
  CHECK(s.frame(0, 1000, cap, out));  // nunca capturada: dispara dos veces
  CHECK(cam.calls == 2);
  CHECK(out == "A");
  cam.data = "B";
  CHECK(s.frame(500, 1000, cap, out));
  CHECK(cam.calls == 2);
  CHECK(out == "A");
}

TEST_CASE("camara frame: vencido pero no ocioso captura una vez; ocioso, dos") {
  Shared s;
  FakeCam cam;
  std::string out;
  auto cap = [&cam](std::string &j) { return cam.shoot(j); };
  s.frame(0, 1000, cap, out);  // calls = 2
  cam.data = "B";
  CHECK(s.frame(2000, 1000, cap, out));  // 2000 ms > interval, <= idle_ms: una captura
  CHECK(cam.calls == 3);
  CHECK(out == "B");
  CHECK(s.frame(20000, 1000, cap, out));  // mas de idle_ms desde la ultima: dos
  CHECK(cam.calls == 5);
}

TEST_CASE("camara frame: captura que falla devuelve false, no toca out y el siguiente reintenta") {
  Shared s;
  FakeCam cam;
  std::string out = "previo";
  auto cap = [&cam](std::string &j) { return cam.shoot(j); };
  cam.ok = false;
  CHECK(!s.frame(0, 1000, cap, out));
  CHECK(out == "previo");
  CHECK(cam.calls == 1);  // la primera de la doble ya falló: no se reintenta dentro de la misma llamada
  cam.ok = true;
  CHECK(s.frame(1, 1000, cap, out));
  CHECK(out == "A");
  CHECK(cam.calls == 3);
}

TEST_CASE("camara frame: dos hilos a la vez hacen una sola captura") {
  Shared s;
  std::atomic<int> calls{0};
  auto cap = [&calls](std::string &j) {
    ++calls;
    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    j = "F";
    return true;
  };
  std::string warm;
  s.frame(0, 1000, cap, warm);  // nunca capturada: dos disparos
  calls = 0;
  std::string a;
  std::string b;
  bool ra = false;
  bool rb = false;
  std::thread t1([&] { ra = s.frame(5000, 1000, cap, a); });
  std::thread t2([&] { rb = s.frame(5000, 1000, cap, b); });
  t1.join();
  t2.join();
  CHECK(ra && rb);
  CHECK(calls == 1);
  CHECK(a == "F" && b == "F");
}
