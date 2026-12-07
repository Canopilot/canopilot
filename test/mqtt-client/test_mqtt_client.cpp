#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <thread>

#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
using TestSocket = SOCKET;
using TestSockLen = int;
constexpr TestSocket kInvalidSocket = INVALID_SOCKET;
static void close_socket(TestSocket socket) { closesocket(socket); }
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>
using TestSocket = int;
using TestSockLen = socklen_t;
constexpr TestSocket kInvalidSocket = -1;
static void close_socket(TestSocket socket) { close(socket); }
#endif

#include <httplib.h>
// winsock2.h y el <netdb.h> que httplib trae en Linux definen NO_DATA, que pisaría ControllerWhy::NO_DATA.
#ifdef NO_DATA
#undef NO_DATA
#endif
#include "mqtt_client.h"

namespace {

bool read_exact(TestSocket socket, char *data, size_t size) {
  size_t done = 0;
  while (done < size) {
    const int count = recv(socket, data + done, static_cast<int>(size - done), 0);
    if (count <= 0) return false;
    done += static_cast<size_t>(count);
  }
  return true;
}

bool read_packet(TestSocket socket, std::string &packet) {
  char byte = 0;
  if (!read_exact(socket, &byte, 1)) return false;
  packet.assign(1, byte);
  size_t remaining = 0, multiplier = 1;
  for (int i = 0; i < 4; ++i) {
    if (!read_exact(socket, &byte, 1)) return false;
    packet.push_back(byte);
    const auto value = static_cast<uint8_t>(byte);
    remaining += (value & 0x7fU) * multiplier;
    if ((value & 0x80U) == 0) {
      if (remaining > 1024U * 1024U) return false;
      const size_t old_size = packet.size();
      packet.resize(old_size + remaining);
      return remaining == 0 || read_exact(socket, packet.data() + old_size, remaining);
    }
    multiplier *= 128U;
  }
  return false;
}

bool send_exact(TestSocket socket, const std::string &data) {
  size_t sent = 0;
  while (sent < data.size()) {
    const int count = send(socket, data.data() + sent, static_cast<int>(data.size() - sent), 0);
    if (count <= 0) return false;
    sent += static_cast<size_t>(count);
  }
  return true;
}

bool send_packet(TestSocket socket, const std::string &packet) { return send_exact(socket, packet); }

}  // namespace

int main() {
#ifdef _WIN32
  WSADATA winsock{};
  if (WSAStartup(MAKEWORD(2, 2), &winsock) != 0) {
    std::fprintf(stderr, "FAIL: WSAStartup\n");
    return 2;
  }
#endif

  TestSocket listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
  if (listener == kInvalidSocket) {
    std::fprintf(stderr, "FAIL: socket\n");
    return 2;
  }
  sockaddr_in address{};
  address.sin_family = AF_INET;
  address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
  address.sin_port = 0;
  if (bind(listener, reinterpret_cast<sockaddr *>(&address), sizeof(address)) != 0 || listen(listener, 1) != 0) {
    std::fprintf(stderr, "FAIL: bind/listen\n");
    close_socket(listener);
    return 2;
  }
  TestSockLen address_size = sizeof(address);
  if (getsockname(listener, reinterpret_cast<sockaddr *>(&address), &address_size) != 0) {
    std::fprintf(stderr, "FAIL: getsockname\n");
    close_socket(listener);
    return 2;
  }
  const int port = ntohs(address.sin_port);

  std::atomic<bool> broker_ok{false};
  std::thread broker([&]() {
    TestSocket client = accept(listener, nullptr, nullptr);
    if (client == kInvalidSocket) return;
    std::string packet;
    if (!read_packet(client, packet) || static_cast<uint8_t>(packet[0]) != 0x10) {
      close_socket(client);
      return;
    }
    if (!send_packet(client, std::string("\x20\x02\x00\x00", 4)) || !read_packet(client, packet) ||
        static_cast<uint8_t>(packet[0]) != 0x82) {
      close_socket(client);
      return;
    }

    const std::string retained = cp::mqtt::publish("canopilot/nodes/node-a/state", "online", true);
    const std::string suback("\x90\x03\x00\x01\x00", 5);
    const bool sent = send_packet(client, retained + suback);
    broker_ok.store(sent);
    if (sent) {
      char byte = 0;
      (void)recv(client, &byte, 1, 0);  // keep the fake broker alive through pump(); wait for mqtt.close().
    }
    close_socket(client);
  });

  cp::MasterSettings settings;
  settings.mqtt_host = "127.0.0.1";
  settings.mqtt_port = static_cast<uint16_t>(port);
  settings.mqtt_base_topic = "canopilot";
  pc::MqttClient mqtt;
  std::string error;
  const bool opened = mqtt.open(settings, "m3-session-test", error);
  close_socket(listener);
  std::string received_topic, received_payload;
  const bool pumped = opened && mqtt.pump(
      [&](const std::string &topic, const std::string &payload) {
        received_topic = topic;
        received_payload = payload;
      }, error);
  mqtt.close();
  broker.join();

#ifdef _WIN32
  WSACleanup();
#endif

  if (!broker_ok.load() || !opened || !pumped || received_topic != "canopilot/nodes/node-a/state" ||
      received_payload != "online") {
    std::fprintf(stderr, "FAIL: opened=%d pumped=%d broker=%d topic=%s payload=%s error=%s\n", opened, pumped,
                 broker_ok.load(), received_topic.c_str(), received_payload.c_str(), error.c_str());
    return 1;
  }
  std::puts("PASS: retained PUBLISH before SUBACK reaches pump()");
  return 0;
}
