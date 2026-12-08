// Adaptador de cpp-httplib: incluir después de httplib.h (o su doble de transporte).
// La conexión precede al gate; la primera lectura libera la exclusión del envío.
#pragma once
#include <chrono>
#include <functional>
#include <utility>

namespace pc {
class HttpWriteStream : public httplib::Stream {
 public:
  HttpWriteStream(httplib::Stream &wire, std::function<void()> finish)
      : wire_(wire), finish_(std::move(finish)) {}
  ~HttpWriteStream() override { finish_write_(); }
  bool is_readable() const override { finish_write_(); return wire_.is_readable(); }
  bool wait_readable() const override { finish_write_(); return wire_.wait_readable(); }
  bool wait_writable() const override { return !finished_ && wire_.wait_writable(); }
  bool is_peer_alive() const override { return wire_.is_peer_alive(); }
  ssize_t write(const char *data, size_t size) override {
    // Nada puede volver a enviar después de soltar el gate, ni siquiera un body tardío.
    if (finished_) return -1;
    const auto written = wire_.write(data, size);
    error_ = wire_.get_error();
    return written;
  }
  ssize_t read(char *data, size_t size) override {
    finish_write_();
    const auto received = wire_.read(data, size);
    error_ = wire_.get_error();
    return received;
  }
  void get_remote_ip_and_port(std::string &ip, int &port) const override { wire_.get_remote_ip_and_port(ip, port); }
  void get_local_ip_and_port(std::string &ip, int &port) const override { wire_.get_local_ip_and_port(ip, port); }
  auto socket() const -> decltype(std::declval<httplib::Stream>().socket()) override { return wire_.socket(); }
  time_t duration() const override { return wire_.duration(); }
  void set_read_timeout(time_t sec, time_t usec = 0) override { wire_.set_read_timeout(sec, usec); }
  const char *buffered_data(size_t &size) const override { finish_write_(); return wire_.buffered_data(size); }
  void consume_buffered(size_t size) override { wire_.consume_buffered(size); }
 private:
  void finish_write_() const {
    if (finished_) return;
    finished_ = true;
    finish_();
  }
  httplib::Stream &wire_;
  std::function<void()> finish_;
  mutable bool finished_{false};
};

// Se reutiliza pedido a pedido (uno por equipo): con MinGW, cada std::mutex de un ClientImpl destruido pierde lo que
// winpthreads reserva en su primer lock (std::mutex no llama a pthread_mutex_destroy). Un cliente por pedido eran
// ~20 B por pedido, 0,7 MB por día simulado en el soak. Sin keep-alive, httplib igual cierra la conexión en cada pedido.
class DispatchHttpClient : public httplib::ClientImpl {
 public:
  DispatchHttpClient(const std::string &host, int port) : httplib::ClientImpl(host, port), host_(host), port_(port) {}
  DispatchHttpClient(const std::string &host, int port, std::function<bool()> begin, std::function<void()> finish)
      : DispatchHttpClient(host, port) { this->arm(std::move(begin), std::move(finish)); }
  bool serves(const std::string &host, int port) const { return this->host_ == host && this->port_ == port; }
  // El gate de un pedido: armar antes de Get/Post y desarmar después (las funciones apuntan a variables del pedido).
  void arm(std::function<bool()> begin, std::function<void()> finish) {
    this->begin_ = std::move(begin);
    this->finish_ = std::move(finish);
  }
  void disarm() { this->arm(nullptr, nullptr); }
 protected:
  bool process_socket(const Socket &socket, std::chrono::steady_clock::time_point start,
                      std::function<bool(httplib::Stream &)> callback) override {
    if (!this->begin_ || !this->finish_) return false;  // sin armar no sale nada
    // process_socket es virtual privado en esta versión: reproducir su único adaptador de stream.
    return httplib::detail::process_client_socket(
        socket.sock, read_timeout_sec_, read_timeout_usec_, write_timeout_sec_, write_timeout_usec_,
        max_timeout_msec_, start, [&](httplib::Stream &wire) {
      // cpp-httplib ya terminó DNS/conexión. El gate abarca headers y body completos.
      if (!begin_()) return false;
      HttpWriteStream gated(wire, finish_);
      return callback(gated);
    });
  }
 private:
  std::string host_;
  int port_;
  std::function<bool()> begin_;
  std::function<void()> finish_;
};
}  // namespace pc
