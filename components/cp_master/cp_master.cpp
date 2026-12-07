#include "cp_master.h"

#include <cinttypes>
#include <cstdio>
#include <cstring>

#include <sys/stat.h>
#include <sys/time.h>

#include <esp_crt_bundle.h>
#include <esp_heap_caps.h>
#include <esp_http_client.h>
#include <esp_netif_ip_addr.h>
#include <freertos/task.h>
#include <lwip/sockets.h>
#include <nvs.h>

#ifdef CP_USE_SD
#include <driver/sdspi_host.h>
#include <driver/spi_common.h>
#include <esp_vfs_fat.h>
#include <sdmmc_cmd.h>
#endif

#include "esphome/components/cp_core/profile.h"
#include "esphome/components/cp_core/sntp_packet.h"
#include "esphome/components/network/util.h"
#ifdef USE_WIFI
#include "esphome/components/wifi/wifi_component.h"
#endif
#include "esphome/core/application.h"
#include "esphome/core/hal.h"
#include "esphome/core/log.h"
#include "api_job_lifecycle.h"
#include "api_request_body.h"
#include "web_index_gz.h"
#include "web_pwa_gz.h"

namespace esphome::cp_master {

static const char *const TAG = "cp_master";
static const char *const NVS_NAMESPACE = "canopilot";
static const uint8_t NVS_VERSION = 1;
static const uint32_t API_TIMEOUT_MS = 5000;
static const size_t MAX_BODY = 32768;
static const size_t MAX_RESPONSE = 16384;
static const size_t MAX_EXPORT = 4U * 1024U * 1024U;
static const uint32_t MDNS_EVERY_MS = 20000;
static const uint32_t MDNS_TIMEOUT_MS = 3000;
static const int64_t VALID_EPOCH = 1700000000LL;  // antes de esto el reloj no está en hora

// ---- NVS ----------------------------------------------------------------------------------------

bool NvsStore::load(const std::string &section, std::string &data) {
  return this->read_status(section, data) == cp::StoreRead::FOUND;
}

cp::StoreRead NvsStore::read_status(const std::string &section, std::string &data) {
  nvs_handle_t handle;
  const esp_err_t opened = nvs_open(NVS_NAMESPACE, NVS_READONLY, &handle);
  if (opened == ESP_ERR_NVS_NOT_FOUND)
    return cp::StoreRead::ABSENT;
  if (opened != ESP_OK)
    return cp::StoreRead::READ_FAILED;
  size_t len = 0;
  const esp_err_t got = nvs_get_blob(handle, section.c_str(), nullptr, &len);
  if (got == ESP_ERR_NVS_NOT_FOUND) {
    nvs_close(handle);
    return cp::StoreRead::ABSENT;
  }
  bool ok = got == ESP_OK && len > 1;
  if (ok) {
    std::string blob(len, '\0');
    ok = nvs_get_blob(handle, section.c_str(), &blob[0], &len) == ESP_OK &&
         static_cast<uint8_t>(blob[0]) == NVS_VERSION;
    if (ok)
      data.assign(blob.begin() + 1, blob.end());
  }
  nvs_close(handle);
  return ok ? cp::StoreRead::FOUND : cp::StoreRead::READ_FAILED;
}

bool NvsStore::save(const std::string &section, const std::string &data) {
  nvs_handle_t handle;
  esp_err_t err = nvs_open(NVS_NAMESPACE, NVS_READWRITE, &handle);
  if (err == ESP_OK) {
    std::string blob;
    blob.reserve(data.size() + 1);
    blob.push_back(static_cast<char>(NVS_VERSION));
    blob += data;
    err = nvs_set_blob(handle, section.c_str(), blob.data(), blob.size());
    if (err == ESP_OK)
      err = nvs_commit(handle);
    nvs_close(handle);
  }
  if (err != ESP_OK)
    ESP_LOGW(TAG, "No se pudo guardar la sección %s: %s", section.c_str(), esp_err_to_name(err));
  return err == ESP_OK;
}

// ---- SD -----------------------------------------------------------------------------------------

#ifdef CP_USE_SD
bool SdLog::mount(int cs, int mosi, int miso, int clk) {
  sdmmc_host_t host = SDSPI_HOST_DEFAULT();
  spi_bus_config_t bus = {};
  bus.mosi_io_num = mosi;
  bus.miso_io_num = miso;
  bus.sclk_io_num = clk;
  bus.quadwp_io_num = -1;
  bus.quadhd_io_num = -1;
  bus.max_transfer_sz = 4000;
  esp_err_t err = spi_bus_initialize(static_cast<spi_host_device_t>(host.slot), &bus, SDSPI_DEFAULT_DMA);
  if (err != ESP_OK) {
    ESP_LOGW(TAG, "SD: bus SPI: %s", esp_err_to_name(err));
    return false;
  }
  sdspi_device_config_t slot = SDSPI_DEVICE_CONFIG_DEFAULT();
  slot.gpio_cs = static_cast<gpio_num_t>(cs);
  slot.host_id = static_cast<spi_host_device_t>(host.slot);
  esp_vfs_fat_sdmmc_mount_config_t mount = {};
  mount.format_if_mount_failed = false;
  mount.max_files = 4;
  mount.allocation_unit_size = 16 * 1024;
  sdmmc_card_t *card = nullptr;
  err = esp_vfs_fat_sdspi_mount("/sd", &host, &slot, &mount, &card);
  if (err != ESP_OK) {
    ESP_LOGW(TAG, "SD: no se pudo montar (%s): los datos quedan sólo en el gráfico corto", esp_err_to_name(err));
    return false;
  }
  mkdir("/sd/cp", 0775);
  this->mounted_ = true;
  this->prepared_path_.clear();
  return true;
}

void SdLog::append(const cp::LogRecord &record) {
  if (!this->mounted_)
    return;
  const std::string path = cp::record_file_name(record);
  struct stat st;
  const bool exists = stat(path.c_str(), &st) == 0;
  if (this->prepared_path_ != path) {
    if (!cp::prepare_csv_append(path)) { this->mounted_ = false; return; }
    this->prepared_path_ = path;
  }
  FILE *f = fopen(path.c_str(), "a");
  if (f == nullptr) {
    this->mounted_ = false;
    return;
  }
  bool ok = exists || fprintf(f, "%s\n", cp::kCsvHeader) >= 0;
  if (fprintf(f, "%s\n", cp::csv_line(record, this->room_).c_str()) < 0) ok = false;
  if (fclose(f) != 0) ok = false;
  if (!ok) this->mounted_ = false;
}
#else
bool SdLog::mount(int, int, int, int) { return false; }
void SdLog::append(const cp::LogRecord &) {}
#endif

bool SdLog::read_day(int32_t day, const ReadCallback &callback) {
  return this->mounted_ && cp::stream_csv_file(cp::daily_file_name(day), callback);
}

void EspClockSetter::set_epoch(int64_t epoch_s) {
  struct timeval tv = {};
  tv.tv_sec = static_cast<time_t>(epoch_s);
  settimeofday(&tv, nullptr);
  ESP_LOGI(TAG, "Hora tomada del celular");
}

void EspWifiSaver::save_wifi(const std::string &ssid, const std::string &password) {
#ifdef USE_WIFI
  if (wifi::global_wifi_component != nullptr) {
    ESP_LOGI(TAG, "WiFi nuevo desde la web: %s", ssid.c_str());
    wifi::global_wifi_component->save_wifi_sta(ssid, password);
    this->saved_ms_ = millis();
    this->reboot_pending_ = true;
  }
#endif
}

// ---- componente ---------------------------------------------------------------------------------

void CpMaster::setup() {
  this->master_ = std::make_unique<cp::Master>(&this->store_, &this->sd_log_, &this->clock_setter_);
#ifdef USE_WIFI
  this->master_->set_wifi_saver(&this->wifi_saver_);
#endif
#ifdef CP_USE_SD
  if (this->sd_cs_ >= 0)
    this->sd_log_.mount(this->sd_cs_, this->sd_mosi_, this->sd_miso_, this->sd_clk_);
#endif
  this->master_->begin();
  // El master de producción es host. ESP32 conserva el build sin dependencia esp-mqtt.
  this->master_->set_mqtt_supported(false);
  this->master_->set_cameras_supported(false);
  this->sd_log_.set_room(this->master_->room().config().id);

  this->api_queue_ = xQueueCreate(8, sizeof(ApiJob *));
  this->net_queue_ = xQueueCreate(32, sizeof(NetJob *));
  this->poll_queue_ = xQueueCreate(16, sizeof(NetJob *));
  this->net_done_queue_ = xQueueCreate(32, sizeof(NetDone *));
  this->sse_queue_ = xQueueCreate(64, sizeof(SseItem *));
  if (this->api_queue_ == nullptr || this->net_queue_ == nullptr || this->poll_queue_ == nullptr ||
      this->net_done_queue_ == nullptr || this->sse_queue_ == nullptr) {
    ESP_LOGE(TAG, "Sin memoria para las colas");
    this->mark_failed();
    return;
  }
  for (int i = 0; i < CP_NET_WORKERS; i++)
    xTaskCreate(&CpMaster::net_task_, "cp_net", 8192, this, 5, nullptr);
  xTaskCreate(&CpMaster::sntp_task_, "cp_sntp", 3072, this, 5, nullptr);

  this->base_->init();
  this->base_->add_handler(this);
}

cp::WallTime CpMaster::wall_now_() const {
  cp::WallTime wall;
  if (this->time_ == nullptr)
    return wall;
  const ESPTime now = this->time_->now();
  if (!now.is_valid())
    return wall;
  wall.valid = true;
  wall.epoch_s = static_cast<int64_t>(now.timestamp);
  wall.sec_of_day = now.hour * 3600 + now.minute * 60 + now.second;
  wall.day = cp::days_from_civil(now.year, now.month, now.day_of_month);
  return wall;
}

void CpMaster::loop() {
  const uint32_t now = millis();
  const cp::WallTime wall = this->wall_now_();

  ApiJob *job = nullptr;
  while (xQueueReceive(this->api_queue_, &job, 0) == pdTRUE)
    this->run_api_job_(job, wall, now);

  SseItem *item = nullptr;
  for (int i = 0; i < 32 && xQueueReceive(this->sse_queue_, &item, 0) == pdTRUE; i++) {
    this->master_->on_esphome_event(item->device, item->event, wall, now, item->connection, item->endpoint_revision);
    delete item;
  }

  NetDone *done = nullptr;
  while (xQueueReceive(this->net_done_queue_, &done, 0) == pdTRUE) {
    this->master_->on_response(done->request, done->status, done->body, wall, now);
    delete done;
  }

  this->poll_mdns_();

  if (this->wifi_saver_.reboot_due(now)) {
    ESP_LOGI(TAG, "Reinicio para conectarse a la red WiFi nueva");
    App.safe_reboot();
  }

  if (now - this->last_tick_ms_ >= 1000) {
    this->last_tick_ms_ = now;
    this->master_->set_transport_drops(this->dropped_.load());
    this->master_->tick(wall, now);
    for (auto &request : this->master_->take_outbox()) {
      const bool poll = request.purpose == cp::HttpRequest::Purpose::POLL;
      auto *net = new NetJob{std::move(request)};
      if (xQueueSend(poll ? this->poll_queue_ : this->net_queue_, &net, 0) != pdTRUE) {
        // Cola llena: no se descarta en silencio. El master lo recibe como pedido fallido.
        ESP_LOGW(TAG, "Cola de red llena: no sale %s", cp::request_label(net->request).c_str());
        this->dropped_.fetch_add(1);
        this->master_->on_response(net->request, -1, "", wall, now);
        delete net;
      }
    }
  }
  if (now - this->last_streams_ms_ >= 10000) {
    this->last_streams_ms_ = now;
    this->sync_streams_();
  }
}

void CpMaster::run_api_job_(ApiJob *job, const cp::WallTime &wall, uint32_t now_ms) {
  const bool completed = run_api_job(job->state, [&]() {
    if (job->page) {
      job->response = this->master_->authorized(job->authorization)
                          ? cp::ApiResponse{200, ""}
                          : cp::ApiResponse{401, this->master_->login_page(!job->authorization.empty())};
    } else if (job->path == "/cp/api/export") {
      if (!this->master_->authorized(job->authorization)) {
        job->response = cp::ApiResponse{401, "{\"ok\":false,\"error\":\"falta la contraseña\"}"};
        return;
      }
      // La SD se lee acá, en el loop (T2); la tarea httpd sólo manda el buffer.
      int y = 0;
      unsigned m = 0;
      unsigned d = 0;
      const size_t eq = job->query.find("date=");
      const std::string date = eq == std::string::npos ? "" : job->query.substr(eq + 5, 10);
      FILE *f = nullptr;
      if (sscanf(date.c_str(), "%4d-%2u-%2u", &y, &m, &d) == 3 && m >= 1 && m <= 12 && d >= 1 && d <= 31)
        f = fopen(cp::daily_file_name(cp::days_from_civil(y, m, d)).c_str(), "rb");
      if (f == nullptr) {
        job->response = cp::ApiResponse{404, "{\"ok\":false,\"error\":\"no hay datos de ese día\"}"};
      } else {
        fseek(f, 0, SEEK_END);
        const long size = ftell(f);
        fseek(f, 0, SEEK_SET);
        if (size > 0 && static_cast<size_t>(size) <= MAX_EXPORT) {
          job->file = static_cast<uint8_t *>(heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT));
          if (job->file == nullptr && size < 65536)
            job->file = static_cast<uint8_t *>(heap_caps_malloc(size, MALLOC_CAP_8BIT));
        }
        if (job->file != nullptr) {
          job->file_len = fread(job->file, 1, size, f);
        } else {
          job->response = cp::ApiResponse{507, "{\"ok\":false,\"error\":\"archivo demasiado grande\"}"};
        }
        fclose(f);
      }
    } else {
      job->response =
          this->master_->api(job->method, job->path, job->query, job->body, wall, now_ms, job->authorization);
    }
  });

  finish_api_job_(job, completed);
}

// BEGIN API JOB SHARED LIFECYCLE METHODS
void CpMaster::finish_api_job_(ApiJob *job, bool completed) {
  if (!completed) {
    // Httpd ya respondió timeout. El trabajo pudo haber empezado; descarta la respuesta y limpia.
    if (job->file != nullptr) {
      heap_caps_free(job->file);
      job->file = nullptr;
    }
  } else {
    xSemaphoreGive(job->done);
  }
  release_api_job_(job);
}

void CpMaster::release_api_job_(ApiJob *job) {
  if (job->references.fetch_sub(1, std::memory_order_acq_rel) != 1)
    return;
  if (job->file != nullptr)
    heap_caps_free(job->file);
  if (job->done != nullptr)
    vSemaphoreDelete(job->done);
  delete job;
}

bool CpMaster::timeout_api_job_(AsyncWebServerRequest *request, ApiJob *job) {
  int expected = API_JOB_PENDING;
  if (job->state.compare_exchange_strong(expected, API_JOB_ABANDONED)) {
    request->send(503, "application/json",
                  "{\"ok\":false,\"error\":\"el pedido venció antes de iniciar; no se ejecutó\"}");
    release_api_job_(job);
    return false;
  }
  expected = API_JOB_RUNNING;
  if (job->state.compare_exchange_strong(expected, API_JOB_ABANDONED)) {
    request->send(503, "application/json",
                  "{\"ok\":false,\"error\":\"resultado incierto: el pedido ya había empezado; consultá el estado antes de repetirlo\"}");
    release_api_job_(job);
    return false;
  }
  if (expected != API_JOB_RESOLVED) {
    request->send(503, "application/json",
                  "{\"ok\":false,\"error\":\"resultado incierto; consultá el estado antes de repetirlo\"}");
    release_api_job_(job);
    return false;
  }
  // RESOLVED publica la respuesta: el loop ya no la modifica. La referencia compartida evita
  // liberar el job antes de que el loop alcance xSemaphoreGive().
  return true;
}
// END API JOB SHARED LIFECYCLE METHODS

// ---- web ----------------------------------------------------------------------------------------

bool CpMaster::canHandle(AsyncWebServerRequest *request) const {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = request->url_to(buf);
  return url == "/cp" || url.starts_with("/cp/");
}

void CpMaster::handleBody(AsyncWebServerRequest *request, uint8_t *data, size_t len, size_t index, size_t total) {
  if (index == 0)
    this->body_.clear();
  if (this->body_.size() + len <= MAX_BODY)
    this->body_.append(reinterpret_cast<const char *>(data), len);
}

void CpMaster::handleRequest(AsyncWebServerRequest *request) {
  char buf[AsyncWebServerRequest::URL_BUF_SIZE];
  StringRef url = request->url_to(buf);
  const bool is_get = request->method() == HTTP_GET;
  const bool is_post = request->method() == HTTP_POST;

  // Assets públicos, sin pasar por la cola/autenticación de página y API.
  if (is_get) {
    for (const auto &asset : CP_WEB_PWA_ASSETS) {
      if (url == asset.path) {
        auto *response = request->beginResponse(200, asset.content_type, asset.data, asset.size);
        response->addHeader("Content-Encoding", "gzip");
        request->send(response);
        return;
      }
    }
  }

  const bool is_page = is_get && (url == "/cp" || url == "/cp/");
  if (!is_page && (!url.starts_with("/cp/api/") || (!is_get && !is_post))) {
    request->send(404, "application/json", "{\"ok\":false}");
    return;
  }
  if (is_post) {
    // handleBody guarda hasta MAX_BODY: más largo llegaría cortado y se leería como otro JSON.
    if (request->contentLength() > MAX_BODY) {
      this->body_.clear();
      request->send(413, "application/json", "{\"ok\":false,\"error\":\"demasiado_grande\"}");
      return;
    }
    const auto origin = request->get_header("Origin");
    const auto host = request->get_header("Host");
    if (!api_origin_allowed(origin ? *origin : std::string(), host ? *host : std::string())) {
      request->send(403, "application/json", "{\"ok\":false,\"error\":\"origen\"}");
      return;
    }
  }
  auto *job = new ApiJob();
  job->page = is_page;
  if (auto auth = request->get_header("Authorization"))
    job->authorization = *auth;
  job->method = is_get ? "GET" : "POST";
  job->path = std::string(url.c_str(), url.size());
  for (const char *param : {"key", "date", "hours", "observed", "keys", "limit", "since", "stats", "n", "history"}) {
    if (request->hasArg(param))
      job->query += std::string(job->query.empty() ? "" : "&") + param + "=" + cp::url_encode_segment(request->arg(param));
  }
  job->body = take_api_request_body(this->body_, is_post, request->contentLength());
  job->done = xSemaphoreCreateBinary();
  if (job->done == nullptr || xQueueSend(this->api_queue_, &job, 0) != pdTRUE) {
    if (job->done != nullptr)
      vSemaphoreDelete(job->done);
    delete job;
    request->send(503, "application/json", "{\"ok\":false,\"error\":\"ocupado\"}");
    return;
  }
  if (xSemaphoreTake(job->done, pdMS_TO_TICKS(API_TIMEOUT_MS)) != pdTRUE) {
    if (!timeout_api_job_(request, job))
      return;  // Si RESOLVED ganó la carrera, la respuesta ya está lista y sólo falta el give.
  }

  if (job->response.status == 401) {
    // El navegador usa el mismo realm para la página y la API.
    auto *response = request->beginResponse(401, job->page ? "text/html; charset=utf-8" : "application/json",
                                            job->response.body);
    response->addHeader("WWW-Authenticate", "Basic realm=\"canopilot\"");
    request->send(response);
  } else if (job->page) {
    auto *response = request->beginResponse(200, "text/html", CP_WEB_INDEX_GZ, sizeof(CP_WEB_INDEX_GZ));
    response->addHeader("Content-Encoding", "gzip");
    request->send(response);
  } else if (job->file != nullptr) {
    auto *response = request->beginResponse(200, "text/csv", job->file, job->file_len);
    response->addHeader("Content-Disposition", "attachment");
    request->send(response);
    heap_caps_free(job->file);
    job->file = nullptr;
  } else if (job->method == "GET" && job->path == "/cp/api/backup" && job->response.status == 200) {
    // La web navega aca (location.href): sin attachment el JSON se muestra en la pestaña, no se baja.
    auto *response = request->beginResponse(200, job->response.content_type.c_str(), job->response.body);
    response->addHeader("Content-Disposition", "attachment; filename=\"canopilot-config.json\"");
    request->send(response);
  } else {
    request->send(job->response.status, job->response.content_type.c_str(), job->response.body.c_str());
  }
  release_api_job_(job);
}

// ---- red ----------------------------------------------------------------------------------------

void CpMaster::post_sse(SseItem *item) {
  if (xQueueSend(this->sse_queue_, &item, 0) != pdTRUE) {
    delete item;
    this->dropped_.fetch_add(1);
  }
}

void CpMaster::post_net_done(NetDone *done) {
  if (xQueueSend(this->net_done_queue_, &done, 0) != pdTRUE) {
    delete done;
    this->dropped_.fetch_add(1);
  }
}

void CpMaster::net_task_(void *arg) {
  auto *self = static_cast<CpMaster *>(arg);
  NetJob *job = nullptr;
  for (;;) {
    // Primero lo urgente; un sondeo sólo si no hay órdenes esperando (espera corta para mirar de nuevo).
    if (xQueueReceive(self->net_queue_, &job, 0) != pdTRUE &&
        xQueueReceive(self->poll_queue_, &job, pdMS_TO_TICKS(20)) != pdTRUE)
      continue;
    const cp::HttpRequest &r = job->request;
    const uint16_t default_port = r.https ? 443 : 80;
    std::string url = std::string(r.https ? "https://" : "http://") + r.host;
    if (r.port != default_port)
      url += ":" + std::to_string(r.port);
    url += r.path;

    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.method = r.method == "POST" ? HTTP_METHOD_POST : HTTP_METHOD_GET;
    config.timeout_ms = 5000;
    if (r.https)
      config.crt_bundle_attach = esp_crt_bundle_attach;
    if (!r.user.empty()) {
      config.username = r.user.c_str();
      config.password = r.password.c_str();
      // Shelly con Shelly.SetAuth pide digest SHA-256 (G2.13); ESPHome y Tasmota, basic. [sin placa]
      config.auth_type = r.digest ? HTTP_AUTH_TYPE_DIGEST : HTTP_AUTH_TYPE_BASIC;
    }

    int status = -1;
    std::string body;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client != nullptr) {
      if (!r.body.empty())
        esp_http_client_set_header(client, "Content-Type", "application/json");
      // Abre, manda el cuerpo y lee los headers; devuelve el status o -1.
      auto send_once = [&]() {
        if (!r.shortcut_current(millis())) return -1;  // plazo vencido o atajo terminado mientras esperaba en la cola
        // POST vacío igual lleva Content-Length: 0 (G2.10, T3).
        if (esp_http_client_open(client, static_cast<int>(r.body.size())) != ESP_OK)
          return -1;
        if (!r.body.empty())
          esp_http_client_write(client, r.body.data(), static_cast<int>(r.body.size()));
        if (esp_http_client_fetch_headers(client) < 0 && !esp_http_client_is_chunked_response(client))
          return -1;
        return esp_http_client_get_status_code(client);
      };
      status = send_once();
      if (status == 401 && !r.user.empty()) {
        // El digest necesita el desafío del primer 401: se lee, se arma la auth y se repite.
        int flushed = 0;
        esp_http_client_flush_response(client, &flushed);
        esp_http_client_add_auth(client);
        esp_http_client_close(client);
        status = send_once();
      }
      if (status >= 0) {
        char chunk[512];
        int n = 0;
        while ((n = esp_http_client_read(client, chunk, sizeof(chunk))) > 0 && body.size() < MAX_RESPONSE)
          body.append(chunk, n);
      }
      esp_http_client_close(client);
      esp_http_client_cleanup(client);
    }
    if (status != 200 && r.purpose != cp::HttpRequest::Purpose::PROBE)
      ESP_LOGW(TAG, "%s %s -> %d", r.method.c_str(), r.device.c_str(), status);
    if (cp::wants_response(r)) {
      self->post_net_done(new NetDone{r, status, std::move(body)});
    }
    delete job;
  }
}

void CpMaster::sse_task_(void *arg) {
  auto *stream = static_cast<SseStream *>(arg);
  while (!stream->stop.load()) {
    const std::string url = "http://" + stream->host + ":" + std::to_string(stream->port) + "/events";
    esp_http_client_config_t config = {};
    config.url = url.c_str();
    config.timeout_ms = 5000;
    if (!stream->user.empty()) {
      config.username = stream->user.c_str();
      config.password = stream->password.c_str();
      config.auth_type = HTTP_AUTH_TYPE_BASIC;
    }
    bool got_data = false;
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client != nullptr) {
      if (esp_http_client_open(client, 0) == ESP_OK) {
        esp_http_client_fetch_headers(client);
        if (esp_http_client_get_status_code(client) == 200) {
          CpMaster *owner = stream->owner;
          const std::string device = stream->device;
          const uint32_t connection = ++stream->connection;
          cp::SseParser parser([owner, &device, connection, revision = stream->endpoint_revision](const cp::SseEvent &e) {
            owner->post_sse(new SseItem{device, e, connection, revision});
          });
          char chunk[512];
          // T26: esp_http_client ya des-chunkea. esp_http_client_read junta hasta llenar el buffer salvo
          // que venza el timeout: con 200 ms devuelve lo que llegó y el evento no espera a los pings.
          esp_http_client_set_timeout_ms(client, 200);
          uint32_t quiet_ms = 0;
          while (!stream->stop.load()) {
            const int n = esp_http_client_read(client, chunk, sizeof(chunk));
            if (n > 0) {
              parser.feed(chunk, static_cast<size_t>(n));
              quiet_ms = 0;
              got_data = true;
            } else if (n == -ESP_ERR_HTTP_EAGAIN && quiet_ms < 35000) {
              quiet_ms += 200;  // el nodo manda ping cada 10 s (G2.4): 35 s callado = muerto
            } else {
              break;
            }
          }
          if (parser.retry_ms() > 0)
            stream->server_retry_ms = parser.retry_ms();
        }
        esp_http_client_close(client);
      }
      esp_http_client_cleanup(client);
    }
    // T9: el LRU del httpd del nodo puede cortar la conexión; se reconecta solo.
    // La espera sale de "retry:" del servidor, con backoff si las conexiones no traen datos.
    stream->failures = got_data ? 0 : stream->failures + 1;
    const unsigned long wait_ms = cp::sse_reconnect_delay_ms(stream->server_retry_ms, stream->failures);
    for (unsigned long waited = 0; waited < wait_ms && !stream->stop.load(); waited += 100)
      vTaskDelay(pdMS_TO_TICKS(100));
  }
  stream->running.store(false);
  vTaskDelete(nullptr);
}

void CpMaster::sync_streams_() {
  // Confirmados primero: con el tope lleno, un nodo propio desplaza a uno nuevo o ajeno.
  std::vector<const cp::Device *> devices = this->master_->gateway().esphome_streams();
  if (devices.size() > CP_MAX_STREAMS)
    devices.resize(CP_MAX_STREAMS);
  // Restaurar un respaldo sube la generación: se reabren todos y el volcado inicial rearma lo que mostraban los nodos.
  const uint32_t generation = this->master_->streams_generation();
  const auto same = [generation](const SseStream *s, const cp::Device *d) {
    return d->id == s->device && d->host == s->host && d->port == s->port && d->endpoint_revision == s->endpoint_revision &&
           (d->status == cp::DeviceStatus::CONFIRMED) == s->confirmed && s->generation == generation;
  };
  // Parar lo que ya no está, cambió de dirección o quedó fuera del tope.
  for (auto *s : this->streams_) {
    bool wanted = false;
    for (const auto *d : devices)
      wanted = wanted || same(s, d);
    if (!wanted)
      s->stop.store(true);
  }
  // Borrar las tareas que ya terminaron.
  for (auto it = this->streams_.begin(); it != this->streams_.end();) {
    if ((*it)->stop.load() && !(*it)->running.load()) {
      delete *it;
      it = this->streams_.erase(it);
    } else {
      ++it;
    }
  }
  // Abrir los que faltan (un stream parado ocupa lugar hasta que su tarea termina).
  for (const auto *d : devices) {
    bool open = false;
    for (auto *s : this->streams_)
      open = open || (same(s, d) && !s->stop.load());
    if (open || this->streams_.size() >= CP_MAX_STREAMS)
      continue;
    // Al confirmarse se abre de nuevo: el volcado inicial trae los valores de los links recién atados.
    auto *s = new SseStream{this, d->id, d->host, d->port, d->user, d->password, d->endpoint_revision};
    s->confirmed = d->status == cp::DeviceStatus::CONFIRMED;
    s->generation = generation;
    s->running.store(true);
    if (xTaskCreate(&CpMaster::sse_task_, "cp_sse", 6144, s, 4, nullptr) != pdPASS) {
      delete s;
      continue;
    }
    this->streams_.push_back(s);
  }
}

void CpMaster::poll_mdns_() {
  static const char *const SERVICES[][2] = {{"_esphomelib", "_tcp"}, {"_http", "_tcp"}, {"_shelly", "_tcp"}};
  const uint32_t now = millis();
  if (this->mdns_search_ == nullptr) {
    if (!network::is_connected() || (this->mdns_started_ && now - this->mdns_last_ms_ < MDNS_EVERY_MS))
      return;
    this->mdns_started_ = true;
    this->mdns_last_ms_ = now;
    this->mdns_service_ = (this->mdns_service_ + 1) % 3;
    this->mdns_search_ = mdns_query_async_new(nullptr, SERVICES[this->mdns_service_][0],
                                              SERVICES[this->mdns_service_][1], MDNS_TYPE_PTR, MDNS_TIMEOUT_MS, 20,
                                              nullptr);
    this->master_->on_mdns_report(cp::Master::MdnsReport::SEARCHING, now);
    return;
  }
  mdns_result_t *results = nullptr;
  uint8_t count = 0;
  if (!mdns_query_async_get_results(this->mdns_search_, 0, &results, &count))
    return;

  static const cp::Master::MdnsService KINDS[] = {cp::Master::MdnsService::ESPHOMELIB, cp::Master::MdnsService::HTTP,
                                                  cp::Master::MdnsService::SHELLY};
  for (mdns_result_t *r = results; r != nullptr; r = r->next) {
    // _http._tcp lo anuncia cualquiera: con la TXT de ESPHome sin api es un nodo (G2.9); sin ella sólo
    // sirve para saber el puerto del web_server de un ESPHome con api (Master::on_mdns).
    bool esphome_txt = false;
    for (size_t i = 0; this->mdns_service_ == 1 && i < r->txt_count; i++)
      esphome_txt = esphome_txt || strcmp(r->txt[i].key, "config_hash") == 0;
    std::string host;
    for (mdns_ip_addr_t *a = r->addr; a != nullptr && host.empty(); a = a->next) {
      if (a->addr.type == ESP_IPADDR_TYPE_V4) {
        char ip[16];
        snprintf(ip, sizeof(ip), IPSTR, IP2STR(&a->addr.u_addr.ip4));
        host = ip;
      }
    }
    if (host.empty() && r->hostname != nullptr)
      host = std::string(r->hostname) + ".local";
    if (host.empty())
      continue;
    const std::string name = r->instance_name != nullptr ? r->instance_name : (r->hostname != nullptr ? r->hostname : "");
    this->master_->on_mdns(KINDS[this->mdns_service_], host, name, r->port, esphome_txt, now);
  }
  mdns_query_results_free(results);
  mdns_query_async_delete(this->mdns_search_);
  this->mdns_search_ = nullptr;
  this->master_->on_mdns_report(cp::Master::MdnsReport::PASS, now);
}

// SNTP para los nodos (§4.8, G5.14): responde sólo con hora válida.
void CpMaster::sntp_task_(void *arg) {
  (void) arg;
  const int sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_IP);
  struct sockaddr_in addr = {};
  addr.sin_family = AF_INET;
  addr.sin_port = htons(123);
  addr.sin_addr.s_addr = htonl(INADDR_ANY);
  if (sock < 0 || bind(sock, reinterpret_cast<struct sockaddr *>(&addr), sizeof(addr)) != 0) {
    ESP_LOGW(TAG, "SNTP: no se pudo abrir el puerto 123");
    if (sock >= 0)
      close(sock);
    vTaskDelete(nullptr);
    return;
  }
  uint8_t in[64];
  uint8_t out[cp::kSntpPacketSize];
  for (;;) {
    struct sockaddr_in from = {};
    socklen_t from_len = sizeof(from);
    const int n = recvfrom(sock, in, sizeof(in), 0, reinterpret_cast<struct sockaddr *>(&from), &from_len);
    cp::SntpRequest request;
    if (n < 0 || !cp::sntp_parse_request(in, static_cast<size_t>(n), request))
      continue;
    struct timeval tv = {};
    gettimeofday(&tv, nullptr);
    if (tv.tv_sec < VALID_EPOCH)
      continue;
    cp::sntp_build_response(request, tv.tv_sec, static_cast<uint32_t>(tv.tv_usec / 1000), 3, out);
    sendto(sock, out, sizeof(out), 0, reinterpret_cast<struct sockaddr *>(&from), from_len);
  }
}

void CpMaster::dump_config() {
  ESP_LOGCONFIG(TAG,
                "Canopilot master:\n"
                "  Cuarto: %s\n"
                "  Dispositivos: %u\n"
                "  SD: %s\n"
                "  Streams SSE: hasta %d",
                this->master_ ? this->master_->room().config().id.c_str() : "?",
                this->master_ ? static_cast<unsigned>(this->master_->registry().devices().size()) : 0U,
                this->sd_log_.mounted() ? "montada" : "no", CP_MAX_STREAMS);
}

}  // namespace esphome::cp_master
