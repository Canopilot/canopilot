#include <cstring>
#include <string>
#include <vector>

#include "harness.h"
#include "proto_esphome.h"
#include "proto_shelly_tasmota.h"
#include "sntp_packet.h"

using namespace cp;

// ---- Fixtures ------------------------------------------------------------------------------

// esphome-docs, src/content/docs/web-api/index.mdx:126-131 (sección Sensor, docs 2026-09-11).
static const char *ESPHOME_SENSOR_2026_8 = R"({
  "id": "sensor/Outside Temperature",
  "state": "19.8 °C",
  "value": 19.76666
})";

// esphome-docs, web-api/index.mdx:141-146 (sensor de un sub-dispositivo "Garage").
static const char *ESPHOME_SUBDEVICE = R"({
  "id": "sensor/Garage/Temperature",
  "state": "15.2 °C",
  "value": 15.23
})";

// esphome-docs, web-api/index.mdx:167-172 (binary sensor).
static const char *ESPHOME_BINARY = R"({
  "id": "binary_sensor/Living Room Status",
  "state": "ON",
  "value": true
})";

// esphome-docs, web-api/index.mdx:186-198 (light).
static const char *ESPHOME_LIGHT = R"({
  "id": "light/Living Room Lights",
  "state": "ON",
  "brightness": 255,
  "color": {
    "r": 255,
    "g": 255,
    "b": 255
  },
  "effect": "None",
  "white_value": 255
})";

// Formato legado y ventana 2026.1.3-2026.8.0, armados según web-api/index.mdx:50-57: antes de
// 2026.1.3 sólo "id" legado "domain-object_id" (ejemplo textual del doc: "sensor-temperature");
// en la ventana, "name_id" trae el formato nuevo e "id" sigue legado.
static const char *ESPHOME_LEGACY = R"({"id":"sensor-temperature","state":"19.8 °C","value":19.76666})";
static const char *ESPHOME_NAME_ID_WINDOW =
    R"({"id":"sensor-outside_temperature","name_id":"sensor/Outside Temperature","state":"19.8 °C","value":19.76666})";

// Shelly Gen2 docs, ComponentsAndServices/Switch, "Switch.GetStatus example" (Version 1.0,
// bajada 2026-09-13), respuesta HTTP GET.
static const char *SHELLY_GET_STATUS = R"({
 "id": 0,
 "source": "WS_in",
 "tag": null,
 "output": false,
 "apower": 0,
 "voltage": 225.9,
 "current": 0,
 "freq": 50,
 "aenergy": {
 "total": 11.679,
 "by_minute": [
 0,
 0,
 0
 ],
 "minute_ts": 1654511972
 },
 "ret_aenergy": {
 "total": 5.817,
 "by_minute": [
 0,
 0,
 0
 ],
 "minute_ts": 1654511615
 },
 "counts": {
 "on_time": 2100,
 "on_time_rst_ts": 1654512115,
 "switch_on": 10,
 "switch_on_rst_ts": 1654513510,
 "on_above_thr": 1500,
 "on_above_thr_rst_ts": 1654514611
 },
 "temperature": {
 "tC": 53.3,
 "tF": 127.9
 }
})";

// tasmota/docs master, docs/JSON-Status-Responses.md, "SHT3X (and DHT11, multiple Sensor example)".
static const char *TASMOTA_STATUS_10_SHT3X = R"(    {
      "StatusSNS": {
        "Time": "2018-02-07T20:16:19",
        "DHT11": {
          "Temperature": 78.8,
          "Humidity": 27.0
        },
        "SHT3X": {
          "Temperature": 74.8,
          "Humidity": 18.9
        },
        "TempUnit": "F"
      }
    })";

// tasmota/docs master, docs/JSON-Status-Responses.md, sección "POW" (bloque StatusSNS).
static const char *TASMOTA_STATUS_10_POW = R"({
      "StatusSNS": {
        "Time": "2018.02.04 23:17:01",
        "ENERGY": {
          "Total": 3.185,
          "Yesterday": 3.058,
          "Today": 0.127,
          "Power": 0,
          "Factor": 0.00,
          "Voltage": 221,
          "Current": 0.000
        }
      }
})";

// tasmota/docs master, docs/JSON-Status-Responses.md, "Basic Response" (bloque StatusSTS).
static const char *TASMOTA_STATUS_11 = R"({
      "StatusSTS": {
        "Time": "2018.02.15 01:00:50",
        "Uptime": "1 02:33:26",
        "Vcc": 3.504,
        "POWER": "OFF",
        "Wifi": {
          "AP": 1,
          "SSId": "XXX",
          "RSSI": 100,
          "APMac": "34:31:C4:XX:XX:XX"
        }
      }
})";

// ---- Tests ---------------------------------------------------------------------------------

// Comportamiento conocido de ArduinoJson 7.4.3, no es un bug a arreglar: acepta basura después del
// primer valor ({"a":1} x) y comillas simples ({'a':1}). Ningún equipo real manda eso.
TEST_CASE("proto: un JSON roto o de otra forma no da estado") {
  CHECK(!parse_esphome_state(R"({"id":"sensor/x","value":1,)").ok);
  CHECK(!parse_esphome_state(R"({"id":"sensor/sin cerrar)").ok);
  CHECK(!parse_esphome_state(R"(["sensor/x"])").ok);
  CHECK(!parse_esphome_state(R"({"state":"ON"})").ok);
  CHECK(!parse_shelly_switch_status(R"({"output":)").ok);
  CHECK(!parse_tasmota_status_sns(R"({"StatusSTS":{"POWER":"ON"}})").ok);
  std::vector<bool> relays;
  CHECK(!parse_tasmota_power("no es json", relays));
  CHECK(relays.empty());
}

TEST_CASE("proto shelly: la clave del canal requiere un número decimal completo") {
  const auto statuses = parse_shelly_status(R"({"switch:0x":{"id":0,"output":true}})");
  CHECK(statuses.empty());
}

TEST_CASE("proto sse: evento de ESPHome con formato de web_server_idf 2026.8.2, en trozos") {
  // Formato de AsyncEventSourceResponse::try_send_nodefer (web_server_idf.cpp:961-1011 @2026.8.2):
  // "retry: N\r\n" "id: N\r\n" "event: X\r\n" "data: ...\r\n" y línea en blanco. Ya sin chunked.
  const std::string stream = std::string("retry: 30000\r\nid: 10012\r\nevent: ping\r\ndata: {\"title\":\"cp-node\"}\r\n\r\n") +
                             "event: state\r\ndata: " + ESPHOME_LEGACY + "\r\n\r\n" + ": comentario\r\n" +
                             "event: log\r\ndata: linea 1\r\ndata: linea 2\r\n\r\n";
  std::vector<SseEvent> events;
  SseParser parser([&events](const SseEvent &e) { events.push_back(e); });
  // Trozos de 1, 2, 3... bytes: cortes en medio de "\r\n" incluidos.
  size_t pos = 0;
  size_t n = 1;
  while (pos < stream.size()) {
    const size_t take = std::min(n, stream.size() - pos);
    parser.feed(stream.data() + pos, take);
    pos += take;
    n = n % 7 + 1;
  }
  CHECK_EQ(events.size(), 3U);
  if (events.size() != 3U)
    return;
  CHECK_EQ(events[0].event, std::string("ping"));
  CHECK_EQ(events[0].id, std::string("10012"));
  CHECK_EQ(parser.retry_ms(), 30000UL);
  CHECK_EQ(events[1].event, std::string("state"));
  CHECK_EQ(events[1].data, std::string(ESPHOME_LEGACY));
  CHECK_EQ(events[2].data, std::string("linea 1\nlinea 2"));
}

TEST_CASE("proto sse: acepta LF solo y CR solo") {
  std::vector<SseEvent> events;
  SseParser parser([&events](const SseEvent &e) { events.push_back(e); });
  parser.feed("event: state\ndata: a\n\nevent: state\rdata: b\r\r");
  CHECK_EQ(events.size(), 2U);
  if (events.size() == 2U) {
    CHECK_EQ(events[0].data, std::string("a"));
    CHECK_EQ(events[1].data, std::string("b"));
  }
}

TEST_CASE("proto sse: elimina BOM UTF-8 inicial aunque llegue partido") {
  const std::string stream = std::string("\xEF\xBB\xBF", 3) + "event: state\r\ndata: " +
                             std::string(ESPHOME_LEGACY) + "\r\n\r\n";
  std::vector<SseEvent> events;
  SseParser parser([&events](const SseEvent &e) { events.push_back(e); });
  for (size_t i = 0; i < stream.size(); ++i)
    parser.feed(stream.data() + i, 1);
  CHECK_EQ(events.size(), 1U);
  if (events.size() != 1U)
    return;
  CHECK_EQ(events[0].event, std::string("state"));
  CHECK_EQ(events[0].data, std::string(ESPHOME_LEGACY));
}

TEST_CASE("proto esphome: id de 2026.8, sub-dispositivo, name_id de la ventana y legado") {
  EsphomeState s = parse_esphome_state(ESPHOME_SENSOR_2026_8);
  CHECK(s.ok);
  CHECK_EQ(s.domain, std::string("sensor"));
  CHECK_EQ(s.name, std::string("Outside Temperature"));
  CHECK(s.device.empty());
  CHECK(s.has_value);
  CHECK_NEAR(s.value, 19.76666, 1e-4);
  CHECK_EQ(s.state, std::string("19.8 °C"));

  s = parse_esphome_state(ESPHOME_SUBDEVICE);
  CHECK_EQ(s.device, std::string("Garage"));
  CHECK_EQ(s.name, std::string("Temperature"));

  s = parse_esphome_state(ESPHOME_NAME_ID_WINDOW);
  CHECK_EQ(s.name, std::string("Outside Temperature"));
  CHECK(s.legacy_id.empty());

  s = parse_esphome_state(ESPHOME_LEGACY);
  CHECK(s.ok);
  CHECK_EQ(s.domain, std::string("sensor"));
  CHECK_EQ(s.legacy_id, std::string("sensor-temperature"));
  CHECK(s.name.empty());

  s = parse_esphome_state(ESPHOME_BINARY);
  CHECK_EQ(s.domain, std::string("binary_sensor"));
  CHECK_NEAR(s.value, 1.0, 1e-9);

  s = parse_esphome_state(ESPHOME_LIGHT);
  CHECK(s.has_brightness);
  CHECK_EQ(s.brightness, 255);
  CHECK(!s.has_value);

  CHECK(!parse_esphome_state("no es json").ok);
}

TEST_CASE("proto esphome: un number de 2026.8 manda el valor como texto") {
  // Capturado del nodo de riego (31-10): sin esto los ajustes numéricos quedaban en NaN en Equipos.
  EsphomeState s = parse_esphome_state(
      R"({"id":"number/Bomba max","domain":"number","name":"Bomba max","entity_category":1,"value":"600","state":"600 s","min_value":"1","max_value":"3600","step":"1","mode":1,"uom":"s"})");
  CHECK(s.ok);
  CHECK(s.has_value);
  CHECK_NEAR(s.value, 600.0, 1e-6);
  CHECK_NEAR(s.min_value, 1.0, 1e-6);
  CHECK_NEAR(s.max_value, 3600.0, 1e-6);
  s = parse_esphome_state(R"({"id":"number/Zona max abierta","value":"0","state":"0 s"})");
  CHECK(s.has_value);
  CHECK_NEAR(s.value, 0.0, 1e-9);
  // Sin estado, ESPHome manda "NA": no es un valor.
  CHECK(!parse_esphome_state(R"({"id":"number/Bomba max","value":"NA","state":"NA"})").has_value);
  // Fuera de number, un texto no se lee como número.
  CHECK(!parse_esphome_state(R"({"id":"text_sensor/Version","value":"12","state":"12"})").has_value);
}

TEST_CASE("proto url: escape de nombres con espacios, mayúsculas y UTF-8") {
  // Ejemplos de web-api/index.mdx:104-108 y :231.
  CHECK_EQ(esphome_action_url("switch", "Living Room Light", "turn_on"),
           std::string("/switch/Living%20Room%20Light/turn_on"));
  CHECK_EQ(esphome_action_url("sensor", "Temperature", ""), std::string("/sensor/Temperature"));
  CHECK_EQ(esphome_action_url("light", "Main Light", "turn_on", "Garage"),
           std::string("/light/Garage/Main%20Light/turn_on"));
  CHECK_EQ(esphome_action_url("sensor", "\xE6\xB8\xA9\xE5\xBA\xA6", ""), std::string("/sensor/%E6%B8%A9%E5%BA%A6"));  // 温度
  CHECK_EQ(esphome_light_on_url("Living Room Lights", 128, 2.0f),
           std::string("/light/Living%20Room%20Lights/turn_on?brightness=128&transition=2"));
  CHECK_EQ(esphome_number_set_url("Desired Delay", 24.0f), std::string("/number/Desired%20Delay/set?value=24"));
  CHECK_EQ(esphome_action_url("switch", "Deshumidificador-2 (A/B)", "turn_off"), std::string("/switch/Deshumidificador-2%20%28A%2FB%29/turn_off"));
}

TEST_CASE("proto number: el signo positivo del exponente se codifica en la query") {
  CHECK_EQ(esphome_number_set_url("Maximo", 1e6f), std::string("/number/Maximo/set?value=1e%2B06"));
}

TEST_CASE("proto shelly: Switch.GetStatus del ejemplo oficial") {
  const ShellySwitchStatus st = parse_shelly_switch_status(SHELLY_GET_STATUS);
  CHECK(st.ok);
  CHECK_EQ(st.id, 0);
  CHECK(!st.output);
  CHECK_NEAR(st.apower_w, 0.0, 1e-9);
  CHECK_NEAR(st.voltage_v, 225.9, 1e-4);
  CHECK_NEAR(st.energy_wh, 11.679, 1e-4);  // aenergy.total, no ret_aenergy
  CHECK_EQ(shelly_get_status_url(0), std::string("/rpc/Switch.GetStatus?id=0"));
  CHECK_EQ(shelly_set_url(0, true), std::string("/rpc/Switch.Set?id=0&on=true"));

  const std::string frame = std::string(R"({"id":1,"src":"shellyplus1pm-441793ce3f08","result":)") + SHELLY_GET_STATUS + "}";
  CHECK(parse_shelly_switch_status(frame).ok);
  CHECK(!parse_shelly_switch_status(R"({"was_on":false})").ok);
}

TEST_CASE("proto tasmota: Status 10 (SHT3X + DHT11 en °F y POW) y Status 11") {
  TasmotaSensors sns = parse_tasmota_status_sns(TASMOTA_STATUS_10_SHT3X);
  CHECK(sns.ok);
  CHECK_EQ(sns.temp_unit, std::string("F"));
  CHECK_EQ(sns.readings.size(), 4U);
  bool sht_temp = false;
  for (const auto &r : sns.readings)
    sht_temp = sht_temp || (r.key == "SHT3X.Temperature" && std::fabs(r.value - 74.8f) < 1e-3f);
  CHECK(sht_temp);

  sns = parse_tasmota_status_sns(TASMOTA_STATUS_10_POW);
  CHECK(sns.ok);
  bool power = false;
  bool total = false;
  for (const auto &r : sns.readings) {
    power = power || (r.key == "ENERGY.Power" && r.value == 0.0f);
    total = total || (r.key == "ENERGY.Total" && std::fabs(r.value - 3.185f) < 1e-4f);
  }
  CHECK(power && total);

  std::vector<bool> relays;
  CHECK(parse_tasmota_power(TASMOTA_STATUS_11, relays));
  CHECK_EQ(relays.size(), 1U);
  CHECK(!relays[0]);
  CHECK(parse_tasmota_power(R"({"POWER1":"ON","POWER2":"OFF"})", relays));  // respuesta de "Power" multi-relé
  CHECK_EQ(relays.size(), 2U);
  CHECK(relays[0] && !relays[1]);
  CHECK(!parse_tasmota_power(TASMOTA_STATUS_10_POW, relays));

  CHECK_EQ(tasmota_command_url("Status 10"), std::string("/cm?cmnd=Status%2010"));
  CHECK_EQ(tasmota_power_url(1, true), std::string("/cm?cmnd=Power1%20On"));
}

TEST_CASE("sntp: paquete de 48 bytes, modo 4, stratum != 0 y hora en el offset 40") {
  // Pedido como el de lwIP (LI 0, VN 4, modo 3 = 0x23); campos según RFC 4330 §4.
  uint8_t request[kSntpPacketSize];
  sntp_build_request(1757757600LL, request);  // 2025-09-13 10:00:00 UTC
  CHECK_EQ(request[0], 0x23);
  SntpRequest parsed;
  CHECK(sntp_parse_request(request, sizeof(request), parsed));
  CHECK_EQ(parsed.version, 4);

  uint8_t reply[kSntpPacketSize];
  sntp_build_response(parsed, 1757757600LL, 500, 2, reply);
  CHECK_EQ(reply[0], 0x24);                     // LI 0, VN 4, modo 4
  CHECK_EQ(reply[1], 2);                        // stratum
  CHECK(memcmp(reply + 24, request + 40, 8) == 0);  // originate = transmit del pedido
  // Transmit: 1757757600 + 2208988800 = 3966746400 = 0xEC6FBF20, fracción 0,5 = 0x80000000.
  CHECK_EQ(reply[40], 0xEC);
  CHECK_EQ(reply[41], 0x6F);
  CHECK_EQ(reply[42], 0xBF);
  CHECK_EQ(reply[43], 0x20);
  CHECK_EQ(reply[44], 0x80);
  int64_t unix_s = 0;
  uint8_t stratum = 0;
  CHECK(sntp_parse_response(reply, sizeof(reply), unix_s, stratum));
  CHECK_EQ(unix_s, 1757757600LL);

  reply[0] |= 0xC0;  // LI=3: reloj no sincronizado
  CHECK(!sntp_parse_response(reply, sizeof(reply), unix_s, stratum));

  sntp_build_response(parsed, 1757757600LL, 0, 0, reply);
  CHECK_EQ(reply[1], 1);  // nunca stratum 0 (Kiss-o'-Death)
  CHECK(!sntp_parse_request(reply, sizeof(reply), parsed));  // una respuesta no es un pedido
  CHECK(!sntp_parse_request(request, 47, parsed));
}

TEST_CASE("reconexion SSE sin retry arranca en 5 s y duplica por fallo hasta 60 s") {
  CHECK_EQ(sse_reconnect_delay_ms(0, 0), 5000UL);
  CHECK_EQ(sse_reconnect_delay_ms(0, 1), 10000UL);
  CHECK_EQ(sse_reconnect_delay_ms(0, 2), 20000UL);
  CHECK_EQ(sse_reconnect_delay_ms(0, 3), 40000UL);
  CHECK_EQ(sse_reconnect_delay_ms(0, 4), 60000UL);
  CHECK_EQ(sse_reconnect_delay_ms(0, 50), 60000UL);
}

TEST_CASE("reconexion SSE toma el retry del servidor como base y lo respeta aunque pase el tope") {
  CHECK_EQ(sse_reconnect_delay_ms(2000, 0), 2000UL);
  CHECK_EQ(sse_reconnect_delay_ms(2000, 2), 8000UL);
  CHECK_EQ(sse_reconnect_delay_ms(30000, 0), 30000UL);
  CHECK_EQ(sse_reconnect_delay_ms(30000, 1), 60000UL);
  CHECK_EQ(sse_reconnect_delay_ms(120000, 3), 120000UL);
}
