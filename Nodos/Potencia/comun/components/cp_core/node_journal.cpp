#include "node_journal.h"

#include <ArduinoJson.h>
#include <cstdlib>
#include <utility>

namespace cp {

NodeJournal::NodeJournal(std::vector<std::string> keys) : keys_(std::move(keys)) {
  this->intervals_.reserve(kCapacity);
}

bool NodeJournal::observe(const WallTime &wall, uint32_t now_ms, uint32_t on_mask, NodeMode mode,
                          HoraNodo::Source source) {
  if (!this->enabled()) return false;
  const TimeQuality time = !wall.valid ? TimeQuality::UNKNOWN :
      (wall.est ? TimeQuality::ESTIMATED : TimeQuality::REAL);
  const int64_t epoch = wall.valid ? wall.epoch_s : -1;
  if (this->keys_.size() < 32) on_mask &= (uint32_t{1} << this->keys_.size()) - 1;
  bool continuous = false;
  if (this->live_ && !this->intervals_.empty()) {
    auto &last = this->intervals_.back();
    const uint32_t elapsed = ms_since(last.end_ms, now_ms);
    continuous = elapsed <= 2500 && last.time == time;
    if (time != TimeQuality::UNKNOWN)
      continuous = continuous && epoch >= last.end_epoch &&
          std::llabs((epoch - last.end_epoch) * 1000 - static_cast<int64_t>(elapsed)) <= 1000;
    if (continuous) {
      last.end_ms = now_ms;
      last.end_epoch = epoch;
      ++this->revision_;
      if (last.on_mask == on_mask && last.mode == mode && last.source == source) return false;
    }
  }
  if (this->intervals_.size() == kCapacity) this->intervals_.erase(this->intervals_.begin());
  this->intervals_.push_back({this->session_, epoch, epoch, now_ms, now_ms, on_mask, time, mode, source});
  this->live_ = true;
  ++this->revision_;
  return true;
}

std::string NodeJournal::serialize() const {
  JsonDocument doc;
  doc["version"] = 1;
  doc["revision"] = this->revision_;
  doc["session"] = this->session_;
  JsonArray keys = doc["keys"].to<JsonArray>();
  for (const auto &key : this->keys_) keys.add(key);
  JsonArray rows = doc["rows"].to<JsonArray>();
  for (const auto &r : this->intervals_) {
    JsonArray row = rows.add<JsonArray>();
    row.add(r.session); row.add(r.start_epoch); row.add(r.end_epoch);
    row.add(r.start_ms); row.add(r.end_ms); row.add(r.on_mask);
    row.add(static_cast<uint8_t>(r.time)); row.add(static_cast<uint8_t>(r.mode));
    row.add(static_cast<uint8_t>(r.source));
  }
  if (doc.overflowed()) return {};
  std::string json;
  serializeJson(doc, json);
  return json;
}

bool NodeJournal::deserialize(const std::string &json) {
  if (!this->enabled() || json.size() > 32768) return false;
  JsonDocument doc;
  if (deserializeJson(doc, json) || !doc["version"].is<int>() || doc["version"] != 1 ||
      !doc["revision"].is<uint32_t>() || !doc["session"].is<uint32_t>() ||
      !doc["keys"].is<JsonArrayConst>() || !doc["rows"].is<JsonArrayConst>()) return false;
  const uint32_t session = doc["session"].as<uint32_t>();
  if (session == 0 || session == UINT32_MAX) return false;
  const JsonArrayConst keys = doc["keys"].as<JsonArrayConst>();
  if (keys.size() != this->keys_.size()) return false;
  for (size_t i = 0; i < this->keys_.size(); ++i)
    if (!keys[i].is<const char *>() || keys[i].as<std::string>() != this->keys_[i]) return false;
  const JsonArrayConst rows = doc["rows"].as<JsonArrayConst>();
  if (rows.size() > kCapacity) return false;
  std::vector<Interval> next;
  next.reserve(kCapacity);
  for (JsonVariantConst value : rows) {
    if (!value.is<JsonArrayConst>()) return false;
    const JsonArrayConst row = value.as<JsonArrayConst>();
    if (row.size() != 9 || !row[0].is<uint32_t>() || !row[1].is<int64_t>() || !row[2].is<int64_t>() ||
        !row[3].is<uint32_t>() || !row[4].is<uint32_t>() || !row[5].is<uint32_t>() ||
        !row[6].is<uint8_t>() || !row[7].is<uint8_t>() || !row[8].is<uint8_t>()) return false;
    Interval r{row[0].as<uint32_t>(), row[1].as<int64_t>(), row[2].as<int64_t>(),
               row[3].as<uint32_t>(), row[4].as<uint32_t>(), row[5].as<uint32_t>(),
               static_cast<TimeQuality>(row[6].as<uint8_t>()), static_cast<NodeMode>(row[7].as<uint8_t>()),
               static_cast<HoraNodo::Source>(row[8].as<uint8_t>())};
    if (r.session == 0 || r.session > session || row[6].as<uint8_t>() > 2 || row[7].as<uint8_t>() > 2 ||
        row[8].as<uint8_t>() > 3 ||
        (this->keys_.size() < 32 && (r.on_mask >> this->keys_.size()) != 0) ||
        (r.time == TimeQuality::UNKNOWN ? (r.start_epoch != -1 || r.end_epoch != -1) :
          (r.start_epoch < 0 || r.end_epoch < r.start_epoch))) return false;
    next.push_back(r);
  }
  this->intervals_ = std::move(next);
  this->session_ = session + 1;
  this->revision_ = doc["revision"].as<uint32_t>();
  this->live_ = false;
  return true;
}

}  // namespace cp
