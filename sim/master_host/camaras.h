// sim/master_host/camaras.h: cámaras del simulador. API /cp/api/cameras, snapshot HTTP por cámara, fotos en
// <--data>/fotos y fotos programadas dentro de la luz de la fase activa.
// Header-only a propósito: sim/build.sh sólo compila main.cpp, así que esto entra por include desde main.cpp.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <sstream>
#include <string>
#include <system_error>
#include <thread>
#include <vector>
#include "archivo_atomico.h"

#include <ArduinoJson.h>

#include "camera.h"
#include "clock.h"
#include "light.h"
#include "phase.h"
#include "httplib.h"

namespace sim_camaras {

namespace fs = std::filesystem;
namespace cam = cp::camera;

// Hora y luz del momento, copiadas bajo el mutex del master por quien las pide.
struct Clock {
  cp::WallTime wall;
  cp::LightSchedule light;
};
using ClockFn = std::function<Clock()>;

namespace detail {

inline uint64_t steady_ms() {
  return static_cast<uint64_t>(
      std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch())
          .count());
}

inline void reply(httplib::Response &res, int status, const JsonDocument &doc) {
  std::string body;
  serializeJson(doc, body);
  res.status = status;
  res.set_header("Cache-Control", "no-store");
  res.set_content(body, "application/json");
}

inline void fail(httplib::Response &res, int status, const char *error) {
  JsonDocument doc;
  doc["ok"] = false;
  doc["error"] = error;
  reply(res, status, doc);
}

// Subcarpetas (want_dirs) o archivos de dir que pasan ok(), del más nuevo al más viejo. Vacío si no existe.
inline std::vector<std::string> entries(const fs::path &dir, bool want_dirs, bool (*ok)(const std::string &)) {
  std::vector<std::string> out;
  std::error_code ec;
  fs::directory_iterator it(dir, ec);
  if (ec)
    return out;
  for (; it != fs::directory_iterator(); it.increment(ec)) {
    if (ec)
      break;
    const std::string name = it->path().filename().string();
    const bool is_dir = it->is_directory(ec);
    if (ec) {
      ec.clear();
      continue;
    }
    if (is_dir == want_dirs && ok(name))
      out.push_back(name);
  }
  std::sort(out.begin(), out.end(), std::greater<std::string>());
  return out;
}

inline std::vector<std::string> split_path(const std::string &p) {
  std::vector<std::string> out;
  std::string part;
  std::istringstream ss(p);
  while (std::getline(ss, part, '/'))
    if (!part.empty())
      out.push_back(part);
  return out;
}

// Un corte nunca deja camaras.json a medias ni en ceros (archivo_atomico.h).
inline bool write_file_atomic(const fs::path &path, const std::string &data) {
  return archivo_atomico::escribir(path, data);
}

}  // namespace detail

class Cameras {
 public:
  Cameras(std::string state_dir, std::string data_dir) : state_dir_(std::move(state_dir)), data_dir_(std::move(data_dir)) {
    if (this->state_dir_.empty())
      return;
    std::ifstream f(this->state_path(), std::ios::binary);
    if (f)
      this->cams_ = cam::read_config(std::string(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>()));
  }
  ~Cameras() { this->stop(); }
  Cameras(const Cameras &) = delete;
  Cameras &operator=(const Cameras &) = delete;

  // Sin --data no hay dónde guardar fotos: no arranca el hilo programado y avisa una vez. El live sigue andando.
  void start(ClockFn clock) {
    this->clock_ = std::move(clock);
    if (this->data_dir_.empty()) {
      std::printf("camaras: sin --data, no hay fotos programadas ni fotos a mano\n");
      std::fflush(stdout);
      return;
    }
    this->running_ = true;
    this->thread_ = std::thread([this] { this->loop(); });
  }

  // Respaldo (main.cpp): la lista sin fotos, para el campo "camaras" del respaldo.
  std::string config_json() {
    std::lock_guard<std::mutex> lock(this->mu_);
    return cam::write_config(this->cams_);
  }
  // Respaldo: true si body es una lista válida, con la misma regla que save (sin id inválido ni repetido).
  static bool valid_list(const std::string &body) {
    JsonDocument doc;
    if (deserializeJson(doc, body) || !doc.is<JsonArrayConst>())
      return false;
    return cam::read_config(body).size() == doc.as<JsonArrayConst>().size();
  }
  // Respaldo: reemplaza la lista (body ya validado con valid_list). Responde como POST /cp/api/cameras.
  void replace(const std::string &body, httplib::Response &res) { this->save(body, res, true); }

  void stop() {
    this->running_ = false;
    if (this->thread_.joinable())
      this->thread_.join();
  }

  // Sólo para /cp/api/cameras...; la autorización la hace main antes de llamar acá.
  void route(const httplib::Request &req, httplib::Response &res) {
    const std::vector<std::string> p = detail::split_path(req.path);
    const bool get = req.method == "GET";
    const bool post = req.method == "POST";
    if (p.size() == 3 && get)
      return this->list(res);
    if (p.size() == 3 && post)
      return this->save(req.body, res);
    if (p.size() == 4 && p[3] == "probe" && post)
      return this->probe(req.body, res);
    if (p.size() == 4 && p[2] == "cameras" && p[3] == "photo-ids" && get)
      return this->photo_ids(res);
    if (p.size() >= 5 && p[0] == "cp" && p[1] == "api" && p[2] == "cameras") {
      const std::string &id = p[3];
      const std::string &what = p[4];
      if (p.size() == 5 && what == "frame" && get)
        return this->frame(id, res);
      if (p.size() == 5 && what == "photo" && post)
        return this->photo(id, res);
      if (p.size() == 5 && what == "photos" && get)
        return this->photos(id, req.get_param_value("date"), res);
      if (p.size() == 7 && what == "photos" && get)
        return this->file(id, p[5], p[6], res);
    }
    detail::fail(res, 404, "no existe");
  }

 private:
  void loop() {
    while (this->running_.load()) {
      const Clock now = this->now();
      if (now.wall.valid)
        this->tick(now);
      for (int i = 0; i < 10 && this->running_.load(); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
  }

  Clock now() const { return this->clock_ ? this->clock_() : Clock{}; }

  std::string state_path() const { return (fs::path(this->state_dir_) / "camaras.json").string(); }

  fs::path photos_dir(const std::string &id) const { return fs::path(this->data_dir_) / "fotos" / id; }

  // Hay carpeta de fotos para el id: queda de una cámara quitada, y un alta con ese id no la hereda.
  bool tiene_fotos(const std::string &id) const {
    if (this->data_dir_.empty())
      return false;
    std::error_code ec;
    return fs::is_directory(this->photos_dir(id), ec);
  }

  std::vector<cam::Config> snapshot() {
    std::lock_guard<std::mutex> lock(this->mu_);
    return this->cams_;
  }

  bool find(const std::string &id, cam::Config &out) {
    std::lock_guard<std::mutex> lock(this->mu_);
    for (const cam::Config &c : this->cams_)
      if (c.id == id) {
        out = c;
        return true;
      }
    return false;
  }

  std::shared_ptr<cam::Shared> shared_for(const std::string &id) {
    std::lock_guard<std::mutex> lock(this->mu_);
    std::shared_ptr<cam::Shared> &s = this->shared_[id];
    if (!s)
      s = std::make_shared<cam::Shared>();
    return s;
  }

  enum class Snapshot { Jpeg, Offline, Timeout, Format };
  static constexpr int kSnapshotTimeoutS = 5;

  // GET http://host:port/ de esp32_camera_web_server en modo snapshot. Red sin ningún mutex tomado.
  static Snapshot snapshot_jpeg(const cam::Config &c, std::string &jpeg, bool probe = false) {
    if (c.host.empty())
      return Snapshot::Offline;
    httplib::Client cli(c.host, c.port);
    cli.set_connection_timeout(kSnapshotTimeoutS, 0);
    cli.set_read_timeout(kSnapshotTimeoutS, 0);
    if (probe)
      cli.set_max_timeout(std::chrono::seconds(kSnapshotTimeoutS));
    const auto start = std::chrono::steady_clock::now();
    httplib::Result res = cli.Get("/");
    if (!res) {
      // cpp-httplib también puede informar el vencimiento como un error genérico de lectura.
      const auto elapsed = std::chrono::steady_clock::now() - start;
      if (res.error() == httplib::Error::Timeout || res.error() == httplib::Error::ConnectionTimeout ||
          (probe && elapsed >= std::chrono::seconds(kSnapshotTimeoutS) - std::chrono::milliseconds(50)))
        return Snapshot::Timeout;
      return Snapshot::Offline;
    }
    const std::string &b = res->body;
    if (res->status != 200 || b.size() < 3 || b.compare(0, 2, "\xFF\xD8") != 0)
      return Snapshot::Format;
    if (probe && (b.size() < 4 || b.compare(b.size() - 2, 2, "\xFF\xD9") != 0))
      return Snapshot::Format;
    jpeg = b;
    return Snapshot::Jpeg;
  }

  void probe(const std::string &body, httplib::Response &res) {
    JsonDocument doc;
    if (deserializeJson(doc, body) || !doc["host"].is<const char *>() || !doc["port"].is<int>())
      return detail::fail(res, 400, "host o puerto inválido");
    cam::Config c;
    c.host = doc["host"].as<std::string>();
    c.port = doc["port"].as<int>();
    if (c.host.empty() || c.host.size() > 253 ||
        c.host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-_") != std::string::npos ||
        c.port < 1 || c.port > 65535)
      return detail::fail(res, 400, "host o puerto inválido");

    std::string jpeg;
    switch (snapshot_jpeg(c, jpeg, true)) {
      case Snapshot::Offline: return detail::fail(res, 503, "camera offline");
      case Snapshot::Timeout: return detail::fail(res, 504, "camera timeout");
      case Snapshot::Format: return detail::fail(res, 422, "JPEG snapshot expected");
      case Snapshot::Jpeg:
        JsonDocument ok;
        ok["ok"] = true;
        return detail::reply(res, 200, ok);
    }
  }

  // Captura y guarda una foto. 0 ok, 1 sin conexión, 2 no se pudo guardar.
  int take_photo(const cam::Config &c, const cp::WallTime &wall, std::string &date, std::string &file) {
    std::string jpeg;
    const uint64_t ms = detail::steady_ms();
    // interval 0: nunca reusa el cuadro, la foto es nueva; igual pasa por la captura única de la cámara.
    if (!this->shared_for(c.id)->frame(ms, 0, [c](std::string &j) { return snapshot_jpeg(c, j) == Snapshot::Jpeg; }, jpeg))
      return 1;
    date = cp::phase_date(wall.day);
    file = cam::photo_name(static_cast<uint32_t>(wall.sec_of_day), static_cast<uint32_t>(ms % 1000));
    const fs::path dir = this->photos_dir(c.id) / date;
    std::error_code ec;
    fs::create_directories(dir, ec);
    std::ofstream f(dir / file, std::ios::binary | std::ios::trunc);
    f.write(jpeg.data(), static_cast<std::streamsize>(jpeg.size()));
    // Cerrar antes de dar la foto por guardada: un error al vaciar el buffer aparece recién en close().
    f.close();
    if (f)
      return 0;
    std::error_code removed;
    fs::remove(dir / file, removed);
    return 2;
  }

  // Fechas (más nuevas primero) y archivos de un día; vacío sin --data.
  std::vector<std::string> dates_of(const std::string &id) const {
    if (this->data_dir_.empty())
      return {};
    return detail::entries(this->photos_dir(id), true, cam::valid_date);
  }

  std::vector<std::string> files_of(const std::string &id, const std::string &date) const {
    if (this->data_dir_.empty() || date.empty())
      return {};
    return detail::entries(this->photos_dir(id) / date, false, cam::valid_photo_name);
  }

  // Última foto guardada: el día más nuevo que tenga archivos, y su archivo más nuevo.
  bool last_photo(const std::string &id, std::string &date, std::string &file) const {
    for (const std::string &d : this->dates_of(id)) {
      const std::vector<std::string> files = this->files_of(id, d);
      if (!files.empty()) {
        date = d;
        file = files.front();
        return true;
      }
    }
    return false;
  }

  // Ids con carpeta de fotos que no están en la lista: la web los saltea al elegir el id de un alta.
  void photo_ids(httplib::Response &res) {
    std::vector<std::string> en_lista;
    {
      std::lock_guard<std::mutex> lock(this->mu_);
      for (const cam::Config &c : this->cams_)
        en_lista.push_back(c.id);
    }
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    if (!this->data_dir_.empty())
      for (const std::string &id : detail::entries(fs::path(this->data_dir_) / "fotos", true, cam::valid_id))
        if (std::find(en_lista.begin(), en_lista.end(), id) == en_lista.end())
          arr.add(id);
    detail::reply(res, 200, doc);
  }

  void list(httplib::Response &res) {
    JsonDocument doc;
    JsonArray arr = doc.to<JsonArray>();
    for (const cam::Config &c : this->snapshot()) {
      JsonObject o = arr.add<JsonObject>();
      o["id"] = c.id;
      o["name"] = c.name;
      o["host"] = c.host;
      o["port"] = c.port;
      o["photos_per_day"] = c.photos_per_day;
      o["live_interval_s"] = c.live_interval_s;
      std::string date, file;
      if (this->last_photo(c.id, date, file)) {
        JsonObject lp = o["last_photo"].to<JsonObject>();
        lp["date"] = date;
        lp["file"] = file;
      } else {
        o["last_photo"] = nullptr;
      }
    }
    detail::reply(res, 200, doc);
  }

  // respaldo: la restauración de un respaldo no es un alta, así que puede volver una cámara con sus fotos.
  void save(const std::string &body, httplib::Response &res, bool respaldo = false) {
    JsonDocument doc;
    if (deserializeJson(doc, body) || !doc.is<JsonArrayConst>())
      return detail::fail(res, 400, "se espera una lista de cámaras");
    const std::vector<cam::Config> list = cam::read_config(body);
    // read_config descarta id inválido o repetido: si se descartó algo, el cuerpo no era válido.
    if (list.size() != doc.as<JsonArrayConst>().size())
      return detail::fail(res, 400, "id inválido o repetido");
    // El disco se escribe fuera de mu_; save_mu_ sólo ordena los guardados entre sí.
    std::lock_guard<std::mutex> save_lock(this->save_mu_);
    // cams_ sólo cambia dentro de save(), que tiene save_mu_: leerla acá es seguro.
    if (!respaldo) {
      for (const cam::Config &c : list) {
        bool nueva = true;
        for (const cam::Config &old : this->cams_)
          nueva = nueva && old.id != c.id;
        if (nueva && this->tiene_fotos(c.id))
          return detail::fail(res, 409, "ese id tiene fotos de una cámara quitada");
      }
    }
    if (!this->state_dir_.empty()) {
      std::error_code ec;
      fs::create_directories(this->state_dir_, ec);
      if (!detail::write_file_atomic(this->state_path(), cam::write_config(list)))
        return detail::fail(res, 500, "no se pudo guardar camaras.json");
    }
    {
      std::lock_guard<std::mutex> lock(this->mu_);
      // Una marca es por posición dentro de las tomas del día: si cambia la cantidad, la posición ya no es la misma.
      for (const cam::Config &c : list)
        for (const cam::Config &old : this->cams_)
          if (old.id == c.id && old.photos_per_day != c.photos_per_day)
            this->done_.erase(c.id);
      this->cams_ = list;
    }
    JsonDocument ok;
    ok["ok"] = true;
    detail::reply(res, 200, ok);
  }

  void frame(const std::string &id, httplib::Response &res) {
    cam::Config c;
    if (!this->find(id, c))
      return detail::fail(res, 404, "cámara inexistente");
    std::string jpeg;
    const uint32_t interval_ms = static_cast<uint32_t>(c.live_interval_s) * 1000u;
    const bool ok = this->shared_for(id)->frame(detail::steady_ms(), interval_ms,
                                                [c](std::string &j) { return snapshot_jpeg(c, j) == Snapshot::Jpeg; }, jpeg);
    if (!ok)
      return detail::fail(res, 503, "sin conexión");
    res.set_header("Cache-Control", "no-store");
    res.set_content(jpeg, "image/jpeg");
  }

  void photo(const std::string &id, httplib::Response &res) {
    cam::Config c;
    if (!this->find(id, c))
      return detail::fail(res, 404, "cámara inexistente");
    if (this->data_dir_.empty())
      return detail::fail(res, 500, "sin carpeta de fotos (--data)");
    const Clock now = this->now();
    if (!now.wall.valid)
      return detail::fail(res, 503, "sin hora");
    std::string date, file;
    const int st = this->take_photo(c, now.wall, date, file);
    if (st == 1)
      return detail::fail(res, 503, "sin conexión");
    if (st == 2)
      return detail::fail(res, 500, "no se pudo guardar la foto");
    JsonDocument doc;
    doc["ok"] = true;
    doc["date"] = date;
    doc["file"] = file;
    detail::reply(res, 200, doc);
  }

  void photos(const std::string &id, const std::string &date_q, httplib::Response &res) {
    cam::Config c;
    if (!this->find(id, c))
      return detail::fail(res, 404, "cámara inexistente");
    if (!date_q.empty() && !cam::valid_date(date_q))
      return detail::fail(res, 400, "fecha inválida");
    const std::vector<std::string> dates = this->dates_of(id);
    std::string date = date_q;
    if (date.empty() && !dates.empty())
      date = dates.front();
    const std::vector<std::string> files = this->files_of(id, date);
    JsonDocument doc;
    JsonArray d = doc["dates"].to<JsonArray>();
    for (const std::string &x : dates)
      d.add(x);
    if (date.empty())
      doc["date"] = nullptr;
    else
      doc["date"] = date;
    JsonArray f = doc["files"].to<JsonArray>();
    for (const std::string &x : files)
      f.add(x);
    detail::reply(res, 200, doc);
  }

  void file(const std::string &id, const std::string &date, const std::string &name, httplib::Response &res) {
    cam::Config c;
    if (!this->find(id, c))
      return detail::fail(res, 404, "cámara inexistente");
    if (this->data_dir_.empty() || !cam::valid_date(date) || !cam::valid_photo_name(name))
      return detail::fail(res, 404, "no hay foto");
    std::ifstream f(this->photos_dir(id) / date / name, std::ios::binary);
    if (!f)
      return detail::fail(res, 404, "no hay foto");
    const std::string body((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    res.set_header("Cache-Control", "no-store");
    res.set_content(body, "image/jpeg");
  }

  // Scheduler: una vez por segundo, las tomas del día según la luz de la fase activa.
  void tick(const Clock &now) {
    const uint32_t on_s = static_cast<uint32_t>(now.light.on_minute) * 60u;
    const uint32_t light_s = static_cast<uint32_t>(now.light.minutes_on) * 60u;
    {
      std::lock_guard<std::mutex> lock(this->mu_);
      if (now.wall.day != this->done_day_) {
        this->done_.clear();
        this->done_day_ = now.wall.day;
      }
      // Las posiciones dependen de la luz: si cambió, las marcas de hoy ya no dicen qué toma se hizo.
      if (on_s != this->light_on_s_ || light_s != this->light_s_) {
        this->done_.clear();
        this->light_on_s_ = on_s;
        this->light_s_ = light_s;
      }
    }
    for (const cam::Config &c : this->snapshot()) {
      if (c.photos_per_day <= 0 || c.host.empty())
        continue;
      const std::vector<uint32_t> times = cam::photo_times(on_s, light_s, c.photos_per_day);
      uint64_t done = 0;
      {
        std::lock_guard<std::mutex> lock(this->mu_);
        const auto it = this->done_.find(c.id);
        if (it != this->done_.end())
          done = it->second;
      }
      const int k = cam::due_photo(times, static_cast<uint32_t>(now.wall.sec_of_day), done);
      if (k < 0)
        continue;
      std::string date, file;
      // Si falla, la toma queda pendiente dentro de la ventana de gracia: el próximo tick reintenta.
      if (this->take_photo(c, now.wall, date, file) != 0)
        continue;
      std::lock_guard<std::mutex> lock(this->mu_);
      this->done_[c.id] |= uint64_t{1} << k;
    }
  }

  std::string state_dir_;
  std::string data_dir_;
  ClockFn clock_;
  std::mutex mu_;  // cams_, shared_, done_ y done_day_. Nunca se toma durante red ni disco.
  std::mutex save_mu_;  // ordena save(); el disco se escribe fuera de mu_.
  std::vector<cam::Config> cams_;
  std::map<std::string, std::shared_ptr<cam::Shared>> shared_;
  std::map<std::string, uint64_t> done_;
  int32_t done_day_ = -1;
  uint32_t light_on_s_ = 0;  // luz con la que se calcularon las posiciones de done_ (sólo tick, hilo programado)
  uint32_t light_s_ = 0;
  std::atomic<bool> running_{false};
  std::thread thread_;
};

}  // namespace sim_camaras
