// Canopilot — master en la PC: el mismo cp::Master de cp_core, con la API JSON y la SPA de web/
// servidas por HTTP, y los pedidos a los equipos hechos con cpp-httplib. Es el simulador y también el
// master de verdad de quien tiene una PC siempre prendida.
//
// Uso: cp_master_host [--port 8080] [--bind 0.0.0.0] [--web web/index.html] [--state dir] [--speed N]
//                     [--data dir] [--sntp 1] [--mdns 1] [--lan IP] [--timing archivo.csv]
//   --bind IP  dirección donde escuchan la web, SNTP y mDNS. 0.0.0.0 (toda la LAN) es el master de verdad;
//              las pruebas usan 127.0.0.1: en loopback Windows no pregunta ni deja una regla por ruta del exe.
//   --speed N  corre el reloj N veces más rápido (para el recorrido de punta a punta).
//   --data     un CSV por día en ese directorio (la SD del ESP32).
//   --timing   diagnóstico optativo de ticks, espera y tenencia del mutex en microsegundos reales.
//   --sntp 1   da la hora a los nodos por UDP/123.
//   --esperar-ntp 1  (Linux) no toma la hora del sistema hasta que NTP la sincroniza: una Pi sin pila arranca vieja.
//   --mdns 1   descubre equipos por mDNS cada 20 s; --lan fija la interfaz (si no, pregunta por todas).
//   --test-tick-lento-ms N  sólo para sim/test_ping.sh: cada tick tiene el mutex N ms más (un tick largo).
//   --test-disco-lento-ms N  sólo para sim/test_disco_lento.sh: cada fila del registro tarda N ms en guardarse.
//   --test-trabado-s N  sólo para sim/test_trabado.sh: a los 5 s un tick retiene el mutex N s, una sola vez.
//   --version  imprime la versión y sale. --help, este uso. Un flag desconocido o sin valor sale con 2 sin arrancar.
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <ctime>
#include <deque>
#include <fstream>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <sstream>
#include <string>
#include <thread>
#include <vector>

// cp_core antes que httplib: winsock2.h define NO_DATA y pisaría ControllerWhy::NO_DATA.
#include "master.h"
#include "profile.h"
#include "proto_esphome.h"
#include "device_dispatch.h"
#include "../mingw_atomicity.h"

#include "httplib.h"
#include "dispatch_http_client.h"
#ifdef _WIN32
#include <windows.h>
#endif

#include "sim_clock.h"
#include "sse_connections.h"
#include "host_timing.h"
#include "pc_services.h"
#include "log_en_hilo.h"
#include "mqtt_client.h"
#include "../../components/cp_master/web_index_gz.h"
#include "../../components/cp_master/web_pwa_gz.h"
#include "../../components/cp_master/api_request_body.h"
#include "archivo_atomico.h"
#include "camaras.h"
#include "latido.h"
#include "log_hora.h"
#include "pagina_web.h"

#ifndef CP_VERSION
#define CP_VERSION "dev"  // sim/build.sh la pone con -DCP_VERSION
#endif

namespace {

// ---- reloj: real o acelerado --------------------------------------------------------------------

using pc::SimClock;

// ---- config en disco (el NVS del simulador) ------------------------------------------------------

struct FileStore : cp::Store {
  std::string dir;
  bool load(const std::string &section, std::string &data) override {
    return this->read_(section, data) == cp::StoreRead::FOUND;
  }
  // Así se lee la config al arrancar. Una que no es un objeto JSON no se carga y el próximo guardado la pisa:
  // queda una copia al lado, en <sección>.json.ilegible.
  cp::StoreRead read_status(const std::string &section, std::string &data) override {
    const auto status = this->read_(section, data);
    if (status != cp::StoreRead::FOUND || data.empty())
      return status;
    JsonDocument doc;
    if (!deserializeJson(doc, data) && doc.is<JsonObjectConst>())
      return status;
    const std::string path = this->dir + "/" + section + ".json";
    std::error_code error;
    std::filesystem::copy_file(std::filesystem::u8path(path), std::filesystem::u8path(path + ".ilegible"),
                               std::filesystem::copy_options::overwrite_existing, error);
    printf("[estado] %s.json no se puede leer; %s\n", section.c_str(),
           error ? "no se pudo guardar una copia" : "queda una copia en .ilegible");
    return status;
  }
  bool save(const std::string &section, const std::string &data) override {
    if (this->dir.empty())
      return true;
    return archivo_atomico::escribir(std::filesystem::u8path(this->dir + "/" + section + ".json"), data);
  }

 private:
  cp::StoreRead read_(const std::string &section, std::string &data) {
    if (this->dir.empty())
      return cp::StoreRead::ABSENT;  // Modo deliberado sin disco; save ya conserva ese contrato.
    const auto file = std::filesystem::u8path(this->dir + "/" + section + ".json");
    std::error_code error;
    const bool exists = std::filesystem::exists(file, error);
    if (error)
      return cp::StoreRead::READ_FAILED;
    if (!exists)
      return cp::StoreRead::ABSENT;
    std::ifstream f(file, std::ios::binary);
    if (!f)
      return cp::StoreRead::READ_FAILED;
    std::stringstream ss;
    ss << f.rdbuf();
    if (f.bad() || ss.fail())
      return cp::StoreRead::READ_FAILED;
    data = ss.str();
    return cp::StoreRead::FOUND;
  }
};

struct HostClockSetter : cp::ClockSetter {
  SimClock *clock{nullptr};
  void set_epoch(int64_t epoch_s) override {
    this->clock->valid = true;
    this->clock->offset_s = 0;
    this->clock->offset_s = static_cast<double>(epoch_s) - this->clock->epoch_now();
  }
};

std::string read_file(const std::string &path) {
  std::ifstream f(path, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

const char *const kUso =
    "Uso: cp_master_host [--port 8080] [--bind 0.0.0.0] [--web web/index.html] [--state dir] [--speed N]\n"
    "                    [--data dir] [--sntp 1] [--mdns 1] [--lan IP] [--timing archivo.csv] [--no-time 1]\n"
    "                    [--esperar-ntp 1] [--test-tick-lento-ms N] [--test-trabado-s N]\n"
    "                    [--test-disco-lento-ms N] | --version | --help\n";

// Todos los flags llevan valor. Un error de tipeo arrancaba un master de fábrica en 0.0.0.0:8080 al lado del de la sala.
const char *const kFlags[] = {"--port", "--bind",   "--web",     "--state",        "--speed",
                              "--data", "--sntp",   "--mdns",    "--lan",          "--timing",
                              "--no-time", "--esperar-ntp", "--test-tick-lento-ms", "--test-trabado-s",
                              "--test-disco-lento-ms"};

enum class Pedido { CORRER, VERSION, AYUDA, INVALIDO };

Pedido revisar_argumentos(int argc, char **argv, std::string &error) {
  for (int i = 1; i < argc; i++) {
    const std::string a = argv[i];
    if (a == "--version")
      return Pedido::VERSION;
    if (a == "--help" || a == "-h")
      return Pedido::AYUDA;
    bool conocido = false;
    for (const char *f : kFlags)
      conocido = conocido || a == f;
    if (!conocido) {
      error = "argumento desconocido: " + a;
      return Pedido::INVALIDO;
    }
    if (i + 1 >= argc) {
      error = a + " necesita un valor";
      return Pedido::INVALIDO;
    }
    i++;
  }
  return Pedido::CORRER;
}

std::string arg(int argc, char **argv, const std::string &name, const std::string &fallback) {
  for (int i = 1; i + 1 < argc; i++) {
    if (name == argv[i])
      return argv[i + 1];
  }
  return fallback;
}

}  // namespace

int main(int argc, char **argv) {
  {
    std::string error;
    switch (revisar_argumentos(argc, argv, error)) {
      case Pedido::VERSION:
        std::printf("cp_master_host %s\n", CP_VERSION);
        return 0;
      case Pedido::AYUDA:
        std::printf("%s", kUso);
        return 0;
      case Pedido::INVALIDO:
        std::fprintf(stderr, "%s\n%s", error.c_str(), kUso);
        return 2;
      case Pedido::CORRER:
        break;
    }
  }
  const int port = std::stoi(arg(argc, argv, "--port", "8080"));
  const std::string bind = arg(argc, argv, "--bind", "0.0.0.0");
  in_addr bind_check{};
  if (inet_pton(AF_INET, bind.c_str(), &bind_check) != 1) {
    std::printf("--bind tiene que ser una IPv4 (\"%s\" no lo es)\n", bind.c_str());
    return 2;
  }
  pc::HostTiming timing(arg(argc, argv, "--timing", ""));
  if (!timing.good()) {
    std::fprintf(stderr, "--timing: no se pudo abrir el archivo de diagnóstico\n");
    return 2;
  }
  pc::PaginaWeb web(arg(argc, argv, "--web", "web/index.html"), esphome::cp_master::CP_WEB_INDEX_GZ,
                    sizeof(esphome::cp_master::CP_WEB_INDEX_GZ));
  SimClock clock;
  clock.speed = std::stod(arg(argc, argv, "--speed", "1"));
  clock.valid = arg(argc, argv, "--no-time", "0") == "0";

  FileStore store;
  store.dir = arg(argc, argv, "--state", "");
  pc::LogEnHilo log;
  log.dir = arg(argc, argv, "--data", "");
  log.test_slow_ms = std::stoi(arg(argc, argv, "--test-disco-lento-ms", "0"));
  HostClockSetter setter;
  setter.clock = &clock;

  std::mutex mutex;  // un solo hilo toca el Master a la vez, como el loop de ESPHome
  // Todas las entradas usan el millis del último tick, como el loop de ESPHome: si una entrada llevara un
  // millis adelantado, ms_since daría la vuelta y un equipo recién oído parecería callado.
  std::atomic<uint32_t> tick_ms{0};
  cp::Master master(&store, &log, &setter);
  master.begin();
  log.room = master.room().config().id.empty() ? cp::kFactoryRoomId : master.room().config().id;
  // Lo que lee el disco entero va acá, antes de que existan los hilos y el mutex: el contexto de análisis relee
  // varios días de CSV y el primer append de hoy relee el archivo del día (4 MB). Con el mutex tomado, el tick, la
  // API y el ping esperaban ese disco.
  {
    const cp::WallTime ahora = clock.now();
    master.preload_analysis_context(ahora);
    if (ahora.valid) log.prepare_day(ahora.day);
  }
  log.start();
  // --esperar-ntp 1 (master Linux): sin la hora sincronizada del sistema el master arranca sin hora, como un ESP32
  // recién prendido, y la toma cuando el kernel la da por buena. Si mientras tanto la ponen desde la web, la del sistema la reemplaza al sincronizar.
  if (arg(argc, argv, "--esperar-ntp", "0") == "1" && !pc::system_clock_synced()) {
    clock.valid = false;
    pc::log_stdout("[hora] el reloj del sistema no está sincronizado: espero a NTP antes de usarlo");
    std::fflush(stdout);
    std::thread([&clock]() {
      while (!pc::system_clock_synced())
        std::this_thread::sleep_for(std::chrono::seconds(5));
      clock.offset_s = 0;
      clock.valid = true;
      pc::log_stdout("[hora] reloj del sistema sincronizado");
      std::fflush(stdout);
    }).detach();
  }
  pc::Latido latido;
  const int tick_lento_ms = std::stoi(arg(argc, argv, "--test-tick-lento-ms", "0"));
  int trabado_s = std::stoi(arg(argc, argv, "--test-trabado-s", "0"));

  // Hora para los nodos: su primer servidor es master_ip (receta). Si el puerto está tomado, usan el segundo.
  if (arg(argc, argv, "--sntp", "0") == "1") {
    std::thread([&clock, bind]() {
      const bool ok = pc::serve_sntp(bind, [&clock](int64_t &unix_s, uint32_t &ms) {
        if (!clock.valid)
          return false;
        const double e = clock.epoch_now();
        unix_s = static_cast<int64_t>(std::floor(e));
        ms = static_cast<uint32_t>((e - std::floor(e)) * 1000.0) % 1000U;
        return true;
      });
      if (!ok)
        pc::log_stdout("[sntp] no se pudo abrir UDP/123: los nodos usan su segundo servidor de hora");
    }).detach();
  }

  // Descubrimiento: una pasada por servicio cada 20 s, como el master ESP32 (poll_mdns_).
  if (arg(argc, argv, "--mdns", "0") != "1") {
    master.on_mdns_report(cp::Master::MdnsReport::OFF, tick_ms.load());
  } else {
    master.on_mdns_report(cp::Master::MdnsReport::SEARCHING, tick_ms.load());
    const std::string lan = arg(argc, argv, "--lan", "");
    std::thread([&, lan]() {
      using K = cp::Master::MdnsService;
      const std::pair<K, const char *> services[] = {
          {K::ESPHOMELIB, "_esphomelib._tcp.local"}, {K::HTTP, "_http._tcp.local"}, {K::SHELLY, "_shelly._tcp.local"}};
      std::set<std::string> seen;  // para anotar cada equipo una sola vez
      for (size_t i = 0;; i++) {
        const auto &svc = services[i % 3];
        for (const auto &hit : pc::mdns_browse(svc.first, svc.second, lan, bind, 3000)) {
          if (seen.insert(std::string(svc.second) + " " + hit.instance.name + "@" + hit.instance.host).second) {
            std::printf("[mdns] %s: %s en %s:%u\n", svc.second, hit.instance.name.c_str(), hit.instance.host.c_str(),
                        hit.instance.port);
            std::fflush(stdout);
          }
          bool esphome_txt = false;
          for (const auto &k : hit.instance.txt_keys)
            esphome_txt = esphome_txt || (svc.first == K::HTTP && k == "config_hash");
          std::lock_guard<std::mutex> lock(mutex);
          master.on_mdns(svc.first, hit.instance.host, hit.instance.name, hit.instance.port, esphome_txt,
                         tick_ms.load());
        }
        {
          std::lock_guard<std::mutex> lock(mutex);
          master.on_mdns_report(cp::Master::MdnsReport::PASS, tick_ms.load());
        }
        std::this_thread::sleep_for(std::chrono::seconds(17));  // cada servicio ~cada 60 s
      }
    }).detach();
  }

  // Streams SSE de los nodos ESPHome: un hilo por equipo, los eventos entran al Master con el mutex.
  std::map<std::string, std::shared_ptr<std::atomic<bool>>> streams;
  pc::SseConnections sse_connections;
  auto sync_streams = [&]() {
    for (const auto &d : master.registry().devices()) {
      // Al confirmarse, el stream se reabre: el volcado inicial trae los valores para los links nuevos.
      // Al restaurar un respaldo también (streams_generation): la sala nueva necesita el volcado de cada nodo.
      const std::string stream_key = d.id + "@" + d.host + ":" + std::to_string(d.port) +
                                     (d.status == cp::DeviceStatus::CONFIRMED ? "#ok" : "#nuevo") + "#" +
                                     std::to_string(master.streams_generation()) + "#" + std::to_string(d.endpoint_revision);
      const auto existing = streams.find(stream_key);
      if (d.driver != cp::DriverKind::ESPHOME || (existing != streams.end() && !existing->second->load()))
        continue;
      for (auto &kv : streams) {
        if (kv.first.rfind(d.id + "@", 0) == 0)
          kv.second->store(true);
      }
      auto stop = std::make_shared<std::atomic<bool>>(false);
      streams[stream_key] = stop;
      const std::string id = d.id, host = d.host;
      const int dport = d.port;
      std::thread([&, id, host, dport, stop, revision = d.endpoint_revision]() {
        while (!stop->load()) {
          httplib::Client cli(host, dport);
          cli.set_read_timeout(35, 0);
          auto parser = sse_connections.open([&](const cp::SseEvent &e, uint32_t connection) {
            std::lock_guard<std::mutex> lock(mutex);
            if (stop->load()) return;  // el origen cancelado no puede actualizar el equipo reutilizado
            master.on_esphome_event(id, e, clock.now(), tick_ms.load(), connection, revision);
          });
          cli.Get("/events", [&](const char *data, size_t len) {
            parser.feed(data, len);
            return !stop->load();
          });
          std::this_thread::sleep_for(std::chrono::seconds(2));
        }
      }).detach();
    }
  };

  pc::HttpDispatchLedger http_dispatch;

  // Una cola por equipo. Sólo la escritura de COMMAND comparte exclusión con la pausa.
  pc::DeviceDispatch device_http([&](const pc::PendingHttp &operation) {
    const auto r = operation->request();  // snapshot propio; ningún Device/Room cruza la espera
    pc::TimingSample send_sample{r.purpose == cp::HttpRequest::Purpose::COMMAND ? "command" : "dispatch"};
    pc::TimingSample response_sample{"response"};
    pc::TimingSample http_sample{r.purpose == cp::HttpRequest::Purpose::COMMAND ? "http_command" :
                                 r.purpose == cp::HttpRequest::Purpose::POLL ? "http_poll" : "http_other"};
    std::unique_lock<std::mutex> send_lock(mutex, std::defer_lock);
    bool attempted = false;
    auto finish_send = [&]() {
      if (send_lock.owns_lock()) {
        send_sample.end_us = timing.now_us();
        send_lock.unlock();
      }
    };
    // Un cliente por hilo de equipo (cada equipo tiene su hilo, que vive lo que el master): ver DispatchHttpClient.
    thread_local std::unique_ptr<pc::DispatchHttpClient> reused;
    if (!reused || !reused->serves(r.host, r.port)) {
      reused = std::make_unique<pc::DispatchHttpClient>(r.host, r.port);
      reused->set_connection_timeout(2, 0);
      reused->set_read_timeout(3, 0);
    }
    pc::DispatchHttpClient &cli = *reused;
    cli.arm([&, operation]() {
      send_sample.start_us = timing.now_us();
      send_lock.lock();
      send_sample.acquired_us = timing.now_us();
      attempted = true;
      if (!operation->start(master.room(), clock.millis())) {
        finish_send();
        return false;
      }
      if (r.purpose != cp::HttpRequest::Purpose::COMMAND) finish_send();
      return true;
    }, finish_send);
    // Siempre se fija (vacío = sin auth): el cliente reutilizado no arrastra credenciales del pedido anterior.
    if (!r.user.empty() && !r.digest)
      cli.set_basic_auth(r.user, r.password);  // digest necesita TLS: conserva el soporte existente
    else
      cli.set_basic_auth("", "");
    http_sample.start_us = http_sample.acquired_us = timing.now_us();
    httplib::Result res =
        r.method == "POST" ? cli.Post(r.path, r.body, r.body.empty() ? "text/plain" : "application/json") : cli.Get(r.path);
    cli.disarm();  // las funciones apuntan a variables de este pedido
    http_sample.end_us = timing.now_us();
    // Status/body son del worker. Aplicar nunca conserva referencias a equipos durante la red.
    const int status = res ? res->status : -1;
    std::string body = res ? std::move(res->body) : "";
    response_sample.start_us = timing.now_us();
    {
      std::lock_guard<std::mutex> lock(mutex);
      response_sample.acquired_us = timing.now_us();
      operation->receive(status, std::move(body));
      operation->apply(master, clock.now(), tick_ms.load());
      response_sample.end_us = timing.now_us();
    }
    timing.write(http_sample);
    if (attempted) timing.write(send_sample);
    timing.write(response_sample);
  });

  // Tick de 1 s (acelerado con --speed) y pedidos HTTP a los equipos.
  std::atomic<bool> running{true};
  std::thread mqtt_worker([&]() {
    pc::MqttClient client;
    cp::MasterSettings active;
    uint32_t active_generation = 0;
    bool connected = false;
    unsigned backoff = 1;
    auto retry = pc::MqttClient::Clock::now();
    const auto id = "canopilot-" + std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    while (running.load()) {
      cp::MasterSettings settings;
      uint32_t generation = 0;
      {
        std::lock_guard<std::mutex> lock(mutex);
        settings = master.settings();
        generation = master.mqtt_generation();
      }
      if (!pc::same_mqtt(active, settings) || generation != active_generation) {
        client.close(); connected = false; active = settings; backoff = 1; retry = pc::MqttClient::Clock::now();
        active_generation = generation;
      }
      if (!settings.mqtt_host.empty() && !connected && pc::MqttClient::Clock::now() >= retry) {
        std::string error;
        connected = client.open(settings, id, error);
        std::lock_guard<std::mutex> lock(mutex);
        if (!pc::same_mqtt(settings, master.settings()) || generation != master.mqtt_generation()) { client.close(); connected = false; }
        else master.on_mqtt_status(connected, error, tick_ms.load());
        if (!connected) {
          retry = pc::MqttClient::Clock::now() + std::chrono::seconds(backoff);
          backoff = std::min(backoff * 2U, 30U);
        } else backoff = 1;
      }
      if (connected) {
        std::string error;
        connected = client.pump([&](const auto &topic, const auto &payload) {
          std::lock_guard<std::mutex> lock(mutex);
          if (pc::same_mqtt(settings, master.settings()) && generation == master.mqtt_generation())
            master.on_mqtt_message(topic, payload, clock.now(), tick_ms.load());
        }, error);
        {
          // Escrituras no bloqueantes serializadas con API/pausa: ningún ON sale después de inhibirlo.
          std::lock_guard<std::mutex> lock(mutex);
          if (!pc::same_mqtt(settings, master.settings()) || generation != master.mqtt_generation()) { client.close(); connected = false; }
          if (connected) {
            for (const auto &publish : master.take_mqtt_outbox(clock.millis())) {
              // Un envío bloqueante anterior del mismo lote puede cruzar el plazo: se mira de nuevo antes de cada uno.
              if (!publish.command.current(clock.millis())) continue;
              if (!client.send(cp::mqtt::publish(publish.topic, publish.payload))) {
                connected = false; error = "MQTT PUBLISH write failed"; break;
              }
            }
          }
          if (!connected) master.on_mqtt_status(false, error, tick_ms.load());
        }
        if (!connected) retry = pc::MqttClient::Clock::now() + std::chrono::seconds(backoff);
      }
      std::this_thread::sleep_for(std::chrono::milliseconds(50));
    }
  });
  std::thread ticker([&]() {
    int64_t previous_tick_us = 0;
    uint32_t last = 0;
    bool first = true;
    while (running.load()) {
      std::vector<pc::PendingHttp> out;
      std::vector<pc::TimingSample> tick_samples;
      pc::TimingSample lock_sample{"ticker"};
      lock_sample.start_us = timing.now_us();
      {
        std::lock_guard<std::mutex> lock(mutex);
        lock_sample.acquired_us = timing.now_us();
        const uint32_t now = clock.millis();
        const double sampled_epoch = clock.epoch_now();
        // Ponerse al día no retiene el mutex más de 100 ms reales: si los ticks tardan, suelta después del que
        // pasa ese tiempo (siempre corre uno), entran la API y las órdenes, y sigue en la vuelta siguiente sin la
        // pausa. No se saltea ningún segundo: el simulador acelerado ve los mismos ticks.
        const auto suelta = std::chrono::steady_clock::now() + std::chrono::milliseconds(100);
        // Con el reloj a x1, un atraso grande es el master que estuvo parado.
        if (!first && clock.speed == 1.0) master.note_stall(last, now - (now - last) % 1000U);
        while (first || now - last >= 1000) {
          last = first ? now : last + 1000;
          first = false;
          const int64_t tick_start_us = timing.now_us();  // host-timing
          master.tick(clock.at_tick(last, now, sampled_epoch), last);
          if (tick_lento_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(tick_lento_ms));
          if (trabado_s > 0 && last >= 5000) {
            std::this_thread::sleep_for(std::chrono::seconds(trabado_s));
            trabado_s = 0;
          }
          // Con el reloj acelerado (--speed) el atraso no está en milisegundos reales: no se informa.
          latido.marcar(clock.speed == 1.0 ? static_cast<int64_t>(clock.millis() - last) : 0);
          if (timing.enabled()) tick_samples.push_back({"tick", tick_start_us, tick_start_us, timing.now_us(), previous_tick_us ? tick_start_us - previous_tick_us : 0, last});  // host-timing
          previous_tick_us = tick_start_us;  // host-timing
          if (std::chrono::steady_clock::now() >= suelta) break;
        }
        // El nombre de la sala se puede cambiar desde la web: el CSV lo toma al vuelo.
        log.room = master.room().config().id.empty() ? cp::kFactoryRoomId : master.room().config().id;
        tick_ms.store(last);
        for (auto &r : master.take_outbox()) out.push_back(http_dispatch.prepare(std::move(r)));
        http_dispatch.invalidate_paused(master.room());
        sync_streams();
        lock_sample.end_us = timing.now_us();
      }
      timing.write(lock_sample);
      for (const auto &sample : tick_samples) timing.write(sample);
      for (const auto &operation : out) {
        const auto &r = operation->request();
        if (r.https) {
          if (clock.speed != 1.0)
            continue;  // Telegram no sale del recorrido acelerado
          // Telegram por curl, en su hilo: no frena el tick ni las órdenes a los equipos.
          std::thread([&, r]() {
            std::string body;
            const int status = pc::https_via_curl(r, body);
            if (status != 200) {  // un token o chat mal puesto no deja otro rastro; la ruta va sin el token
              pc::log_stdout("[telegram] " + cp::request_label(r) + " -> " + std::to_string(status));
              std::fflush(stdout);
            }
            std::lock_guard<std::mutex> lock(mutex);
            master.on_response(r, status, body, clock.now(), tick_ms.load());
          }).detach();
          continue;
        }
        device_http.submit(operation);
      }
      // Atrasado: 1 ms para que la API tome el mutex, y a seguir poniéndose al día.
      const bool atrasado = clock.millis() - last >= 1000;
      std::this_thread::sleep_for(std::chrono::milliseconds(atrasado ? 1 : SimClock::poll_pause_ms(clock.speed)));
    }
  });

  httplib::Server server;
  auto deny = [](httplib::Response &res) {
    res.status = 401;
    res.set_header("WWW-Authenticate", "Basic realm=\"canopilot\"");
    res.set_content("{\"ok\":false,\"error\":\"falta la contraseña\"}", "application/json");
  };
  auto page = [&](const httplib::Request &req, httplib::Response &res) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      if (!master.authorized(req.get_header_value("Authorization"))) {
        deny(res);
        res.set_content(master.login_page(), "text/html; charset=utf-8");
        return;
      }
    }
    // no-cache: el navegador la guarda pero pregunta siempre; una web nueva se ve al recargar.
    const auto pagina = web.leer();
    res.set_header("ETag", pagina->etag);
    res.set_header("Cache-Control", "no-cache");
    res.set_header("Vary", "Accept-Encoding");
    if (pc::etag_coincide(req.get_header_value("If-None-Match"), pagina->etag)) {
      res.status = 304;
      return;
    }
    if (pagina->embebida && pc::acepta_gzip(req.get_header_value("Accept-Encoding"))) {
      res.set_header("Content-Encoding", "gzip");
      res.set_content(reinterpret_cast<const char *>(esphome::cp_master::CP_WEB_INDEX_GZ),
                      sizeof(esphome::cp_master::CP_WEB_INDEX_GZ), "text/html; charset=utf-8");
      return;
    }
    res.set_content(pagina->html, "text/html; charset=utf-8");
  };
  server.Get("/", page);
  server.Get("/cp", page);
  server.Get("/cp/", page);
  // Sólo estos assets públicos: Chrome pide el manifest sin credenciales.
  for (const auto &asset : esphome::cp_master::CP_WEB_PWA_ASSETS) {
    server.Get(asset.path, [asset](const httplib::Request &req, httplib::Response &res) {
      // httplib interpreta el patrón como regex: el punto debe seguir siendo literal.
      if (req.path != asset.path) { res.status = 404; return; }
      res.set_header("Content-Encoding", "gzip");
      res.set_content(reinterpret_cast<const char *>(asset.data), asset.size, asset.content_type);
    });
  }
  // CSRF: un POST de otro sitio no pasa aunque el navegador mande la clave. Lo usan todas las entradas que escriben.
  auto origen_ajeno = [](const httplib::Request &req, httplib::Response &res) {
    if (req.method != "POST" ||
        esphome::cp_master::api_origin_allowed(req.get_header_value("Origin"), req.get_header_value("Host")))
      return false;
    res.status = 403;
    res.set_content("{\"ok\":false,\"error\":\"origen\"}", "application/json");
    return true;
  };
  auto api = [&](const httplib::Request &req, httplib::Response &res) {
    if (origen_ajeno(req, res))
      return;
    std::string query;
    for (const auto &p : req.params)
      query += (query.empty() ? "" : "&") + p.first + "=" + cp::url_encode_segment(p.second);
    cp::ApiResponse r;
    std::optional<cp::HistoryQueryContext> history;
    pc::TimingSample sample{req.path == "/cp/api/history" ? "api_history" : "api"};
    sample.start_us = timing.now_us();
    {
      std::lock_guard<std::mutex> lock(mutex);
      sample.acquired_us = timing.now_us();
      if (req.method == "GET" && req.path == "/cp/api/history" &&
          master.authorized(req.get_header_value("Authorization")))
        history = master.prepare_history(query, clock.now(), tick_ms.load());
      if (!history)
        r = master.api(req.method, req.path, query, req.body, clock.now(), tick_ms.load(),
                       req.get_header_value("Authorization"));
      http_dispatch.invalidate_paused(master.room());
      sample.end_us = timing.now_us();
    }
    timing.write(sample);
    if (history) {
      pc::TimingSample query_sample{"history_query"};
      query_sample.start_us = query_sample.acquired_us = timing.now_us();
      // FileLog vive hasta después de server.listen y sus lecturas no acceden al estado de Master.
      r = cp::query_history(*history, [&log](int32_t day, const cp::DataLog::ReadCallback &read) {
        return log.read_day(day, read);
      });
      query_sample.end_us = timing.now_us();
      timing.write(query_sample);
    }
    if (r.status == 401)
      return deny(res);
    res.status = r.status;
    if (r.status == 200 && req.method == "GET" && req.path == "/cp/api/backup")
      res.set_header("Content-Disposition", "attachment; filename=\"canopilot-config.json\"");
    res.set_content(r.body, r.content_type);
  };
  // Export del CSV de un día, como el master ESP32 (run_api_job_): ?date=AAAA-MM-DD.
  server.Get("/cp/api/export", [&](const httplib::Request &req, httplib::Response &res) {
    {
      std::lock_guard<std::mutex> lock(mutex);
      if (!master.authorized(req.get_header_value("Authorization")))
        return deny(res);
    }
    int y = 0;
    unsigned m = 0, d = 0;
    const std::string date = req.get_param_value("date");
    std::string csv;
    if (!log.dir.empty() && std::sscanf(date.c_str(), "%4d-%2u-%2u", &y, &m, &d) == 3 && m >= 1 && m <= 12 &&
        d >= 1 && d <= 31) {
      const std::string path = cp::daily_file_name(cp::days_from_civil(y, m, d), log.dir);
      log.wait_path(path);
      csv = read_file(path);
    }
    if (csv.empty()) {
      res.status = 404;
      res.set_content("{\"ok\":false,\"error\":\"no hay datos de ese día\"}", "application/json");
      return;
    }
    res.set_header("Content-Disposition", "attachment; filename=\"" + date + ".csv\"");
    res.set_content(csv, "text/csv");
  });
  // Cámaras (camaras.h). El master se toca sólo para autorizar y para la hora; red y disco van fuera del mutex.
  sim_camaras::Cameras cams(store.dir, log.dir);
  auto cams_api = [&](const httplib::Request &req, httplib::Response &res) {
    bool ok = false;
    {
      std::lock_guard<std::mutex> lock(mutex);
      ok = master.authorized(req.get_header_value("Authorization"));
    }
    if (!ok)
      return deny(res);
    if (origen_ajeno(req, res))
      return;
    cams.route(req, res);
  };
  server.Get(R"(/cp/api/cameras(/.*)?)", cams_api);
  server.Post(R"(/cp/api/cameras(/.*)?)", cams_api);
  cams.start([&]() {
    std::lock_guard<std::mutex> lock(mutex);
    return sim_camaras::Clock{clock.now(), cp::schedule_of(master.room().phases().active())};
  });
  // Respaldo: el master arma su parte y acá se suma la lista de cámaras en "camaras", fuera de "config".
  // Van antes del comodín /cp/api/.* (httplib gana el primer match).
  server.Get("/cp/api/backup", [&](const httplib::Request &req, httplib::Response &res) {
    api(req, res);
    if (res.status != 200)
      return;
    JsonDocument doc, camaras;
    if (deserializeJson(doc, res.body) || deserializeJson(camaras, cams.config_json()))
      return;
    doc["camaras"].set(camaras);
    std::string out;
    serializeJson(doc, out);
    res.set_content(out, "application/json");
  });
  server.Post("/cp/api/backup", [&](const httplib::Request &req, httplib::Response &res) {
    // La clave va antes de mirar la lista: si no, una lista inválida contesta 400 sin contraseña.
    {
      std::lock_guard<std::mutex> lock(mutex);
      if (!master.authorized(req.get_header_value("Authorization")))
        return deny(res);
    }
    // La lista se valida antes de tocar el master: si el respaldo no entra, las cámaras no cambian.
    JsonDocument doc;
    std::string list;
    const bool es_json = !deserializeJson(doc, req.body);
    const bool con_camaras = es_json && doc["camaras"].is<JsonArrayConst>();
    if (con_camaras) {
      serializeJson(doc["camaras"], list);
      if (!sim_camaras::Cameras::valid_list(list)) {
        res.status = 400;
        res.set_content("{\"ok\":false,\"error\":\"lista de cámaras inválida\"}", "application/json");
        return;
      }
    }
    // El master no recibe "camaras" ni "views" (las vistas no son parte del respaldo). Si el cuerpo no es JSON, pasa tal cual.
    httplib::Request r2 = req;
    if (es_json) {
      doc.as<JsonObject>().remove("camaras");
      doc.as<JsonObject>().remove("views");
      serializeJson(doc, r2.body);
    }
    api(r2, res);
    if (res.status != 200 || !con_camaras)
      return;
    // Si el master ya se restauró y el guardado de cámaras falla, queda estado parcial: se informa con 500.
    httplib::Response cres;
    cams.replace(list, cres);
    if (cres.status != 200) {
      res.status = 500;
      res.set_content(cres.body, "application/json");
    }
  });
  // El ping va antes que la API y no toma el mutex: dice que el proceso vive y cuánto hace que avanzó el tick.
  // Sin contraseña: no expone nada más, y el supervisor no la tiene.
  // La fila api de --timing se anota igual, sin ese mutex: acquired_us == start_us. Así el witness
  // distingue este proceso de un ping que contestó otro master en el mismo puerto.
  server.Get("/cp/api/ping", [&](const httplib::Request &, httplib::Response &res) {
    pc::TimingSample sample{"api"};
    sample.start_us = timing.now_us();
    sample.acquired_us = sample.start_us;
    sample.tick_ms = tick_ms.load();
    res.set_content(pc::ping_json(latido), "application/json");
    sample.end_us = timing.now_us();
    timing.write(sample);
  });
  server.Get(R"(/cp/api/.*)", api);
  server.Post(R"(/cp/api/.*)", api);
  // Ayuda para el recorrido de punta a punta: estado del log en memoria. Pide la misma clave que /cp/api.
  server.Get("/sim/log", [&](const httplib::Request &req, httplib::Response &res) {
    std::lock_guard<std::mutex> lock(mutex);
    if (!master.authorized(req.get_header_value("Authorization")))
      return deny(res);
    std::string body;
    for (const auto &l : log.lines)
      body += l + "\n";
    res.set_content(body, "text/plain; charset=utf-8");
  });

  std::printf("cp_master_host en http://localhost:%d, escucha en %s (reloj x%g)\n", port, bind.c_str(), clock.speed);
  std::fflush(stdout);
  const bool listened = server.listen(bind, port);
  if (!listened)
    std::printf("no se pudo escuchar en %s:%d (¿puerto tomado?)\n", bind.c_str(), port);
  running.store(false);
  cams.stop();
  ticker.join();
  mqtt_worker.join();
  return listened ? 0 : 1;
}
