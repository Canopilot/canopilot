// Transporte HTTP por equipo: la espera de red nunca corre en el hilo de control.
#pragma once
#include <algorithm>
#include <condition_variable>
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include "http_operation.h"

namespace pc {

class DeviceDispatch {
 public:
  explicit DeviceDispatch(std::function<void(const PendingHttp &)> send) : send_(std::move(send)) {}
  ~DeviceDispatch() {
    // Detener todas las colas antes de esperar los HTTP que ya estaban en curso.
    for (auto &entry : workers_) entry.second->stop();
    for (auto &entry : workers_) entry.second->join();
  }

  void submit(const PendingHttp &operation) {
    const auto &request = operation->request();
    std::lock_guard<std::mutex> lock(mutex_);
    if (request.purpose == cp::HttpRequest::Purpose::COMMAND && !request.output.empty()) {
      // El endpoint de una salida puede cambiar mientras queda un comando anterior en otra cola.
      for (auto &entry : workers_) entry.second->cancel_command(request.output);
    }
    const std::string endpoint = request.host + ":" + std::to_string(request.port);
    auto &worker = workers_[endpoint];
    if (!worker) worker = std::make_unique<Worker>(send_);
    worker->enqueue(operation);
  }

 private:
  class Worker {
   public:
    explicit Worker(std::function<void(const PendingHttp &)> send)
        : send_(std::move(send)), thread_([this]() { run_(); }) {}
    ~Worker() { stop(); join(); }
    void enqueue(const PendingHttp &operation) {
      const auto &request = operation->request();
      {
        std::lock_guard<std::mutex> lock(mutex_);
        // Un ON que todavía no salió no sobrevive al OFF posterior de esa salida.
        queue_.erase(std::remove_if(queue_.begin(), queue_.end(), [&](const PendingHttp &pending) {
          const auto &old = pending->request();
          if (request.purpose == cp::HttpRequest::Purpose::COMMAND)
            return !request.output.empty() && old.purpose == request.purpose && old.output == request.output;
          return old.purpose == request.purpose && old.path == request.path;
        }), queue_.end());
        queue_.push_back(operation);
      }
      cv_.notify_one();
    }
    void cancel_command(const std::string &output) {
      std::lock_guard<std::mutex> lock(mutex_);
      queue_.erase(std::remove_if(queue_.begin(), queue_.end(), [&](const PendingHttp &pending) {
        const auto &old = pending->request();
        return old.purpose == cp::HttpRequest::Purpose::COMMAND && old.output == output;
      }), queue_.end());
    }
    void stop() {
      {
        std::lock_guard<std::mutex> lock(mutex_);
        stopped_ = true;
        queue_.clear();
      }
      cv_.notify_one();
    }
    void join() { if (thread_.joinable()) thread_.join(); }

   private:
    void run_() {
      for (;;) {
        PendingHttp request;
        {
          std::unique_lock<std::mutex> lock(mutex_);
          cv_.wait(lock, [&]() { return stopped_ || !queue_.empty(); });
          if (stopped_) return;
          request = std::move(queue_.front());
          queue_.pop_front();
        }
        send_(request);
      }
    }
    std::function<void(const PendingHttp &)> send_;
    std::mutex mutex_;
    std::condition_variable cv_;
    std::deque<PendingHttp> queue_;
    bool stopped_{false};
    std::thread thread_;
  };
  std::function<void(const PendingHttp &)> send_;
  std::mutex mutex_;
  std::map<std::string, std::unique_ptr<Worker>> workers_;
};

}  // namespace pc
