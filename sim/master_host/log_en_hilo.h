// FileLog con las escrituras en su propio hilo: un disco lento no frena el tick, los datos de los nodos ni la API,
// que esperan el mutex del master. append() sólo arma la fila y la encola, en orden. Si matan el proceso se pierde
// lo que estaba en la cola: con el disco sano está vacía.
#pragma once
#include <algorithm>
#include <atomic>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <mutex>
#include <string>
#include <thread>

#include "pc_services.h"

namespace pc {

struct LogEnHilo : FileLog {
  using Clock = std::chrono::steady_clock;
  // Cerca de una hora de filas. Con el disco colgado y la cola llena se pierde la más vieja: append() corre en el tick
  // y no puede esperar.
  static constexpr size_t kMaxQueued = 2000;
  std::chrono::milliseconds saved_wait{5000};   // lo que espera una nota: corre con el mutex del master
  std::chrono::milliseconds late_after{60000};  // una fila esperando más que esto se informa como falla del disco
  int test_slow_ms{0};  // sólo para sim/test_disco_lento.sh: cada fila tarda esto en llegar al disco

  LogEnHilo() = default;
  LogEnHilo(const LogEnHilo &) = delete;
  LogEnHilo &operator=(const LogEnHilo &) = delete;
  ~LogEnHilo() override { this->stop(); }

  // Después de prepare_day(). Sin start() o sin carpeta de datos escribe en el momento, como FileLog.
  void start() {
    if (this->dir.empty() || this->writer_.joinable()) return;
    this->stopping_ = false;
    this->writer_ = std::thread([this]() { this->run_(); });
  }
  // Escribe lo que quede en la cola y termina el hilo.
  void stop() {
    if (!this->writer_.joinable()) return;
    {
      std::lock_guard<std::mutex> lock(this->queue_mutex_);
      this->stopping_ = true;
    }
    this->changed_.notify_all();
    this->writer_.join();
    this->csv.retry(0);  // último intento de lo que el disco no aceptó
  }

  void append(const cp::LogRecord &record) override {
    if (!this->writer_.joinable()) {
      this->test_delay_();
      return FileLog::append(record);
    }
    Row row{record.kind, cp::record_file_name(record, this->dir), cp::csv_line(record, this->room), Clock::now()};
    this->remember(record, row.line);
    {
      std::lock_guard<std::mutex> lock(this->queue_mutex_);
      if (this->queue_.size() >= kMaxQueued) {
        this->queue_.erase(this->queue_.begin() + 1);  // la primera se está escribiendo
        this->written_++;  // las posiciones que esperan saved() y wait_path() se corren una
        this->dropped_++;
      }
      this->queue_.push_back(std::move(row));
    }
    this->changed_.notify_all();
  }
  // Una nota o un riego a mano esperan a que el disco conteste. Si no llega a tiempo, la fila sigue en la cola.
  bool saved() override {
    std::unique_lock<std::mutex> lock(this->queue_mutex_);
    const uint64_t target = this->written_ + this->queue_.size();  // lo encolado hasta ahora, no lo que entre después
    const bool done = this->changed_.wait_for(lock, this->saved_wait, [&]() { return this->written_ >= target; });
    lock.unlock();
    return !done || FileLog::saved();
  }
  // Lo recién anotado se tiene que leer. Con el disco trabado, a los 2 s se lee lo que haya; un archivo sin filas
  // pendientes no espera.
  void wait_path(const std::string &path) {
    std::unique_lock<std::mutex> lock(this->queue_mutex_);
    uint64_t target = 0;
    for (size_t i = 0; i < this->queue_.size(); ++i)
      if (this->queue_[i].path == path) target = this->written_ + i + 1;
    this->changed_.wait_for(lock, std::chrono::seconds(2), [&]() { return this->written_ >= target; });
  }
  bool read_day(int32_t day, const ReadCallback &callback) override {
    if (!this->dir.empty()) this->wait_path(cp::daily_file_name(day, this->dir));
    return FileLog::read_day(day, callback);
  }
  bool ready() const override { return this->late_() == 0 && FileLog::ready(); }
  std::string last_error() const override {
    const size_t n = this->late_();
    return n > 0 ? "El disco no responde: " + std::to_string(n) + " filas del historial sin guardar" : FileLog::last_error();
  }
  Unsaved unsaved() const override {
    const Unsaved csv = FileLog::unsaved();
    return {csv.pending + this->late_(), csv.lost + this->dropped_};
  }

 private:
  struct Row {
    cp::LogKind kind;
    std::string path;
    std::string line;
    Clock::time_point since;
  };

  void test_delay_() const {
    if (this->test_slow_ms > 0) std::this_thread::sleep_for(std::chrono::milliseconds(this->test_slow_ms));
  }
  // Filas en la cola si la más vieja lleva demasiado esperando; si no, 0.
  size_t late_() const {
    std::lock_guard<std::mutex> lock(this->queue_mutex_);
    return !this->queue_.empty() && Clock::now() - this->queue_.front().since > this->late_after ? this->queue_.size() : 0;
  }
  void run_() {
    std::unique_lock<std::mutex> lock(this->queue_mutex_);
    for (;;) {
      this->changed_.wait(lock, [this]() { return this->stopping_ || !this->queue_.empty(); });
      if (this->queue_.empty()) return;
      const Row row = this->queue_.front();  // sale de la cola recién escrita: mientras tanto cuenta como pendiente
      lock.unlock();
      this->test_delay_();
      this->write_line(row.kind, row.path, row.line);
      lock.lock();
      this->queue_.pop_front();
      this->written_++;
      this->changed_.notify_all();
    }
  }

  mutable std::mutex queue_mutex_;
  std::condition_variable changed_;
  std::deque<Row> queue_;
  uint64_t written_{0};
  std::atomic<size_t> dropped_{0};
  bool stopping_{false};
  std::thread writer_;
};

}  // namespace pc
