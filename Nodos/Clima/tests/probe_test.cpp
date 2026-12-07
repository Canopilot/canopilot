#include "../components/cp_clima/probe.h"
#include "../components/cp_clima/dht_frame.h"
#include "../components/cp_clima/presence.h"
#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <map>
#include <tuple>
#include <vector>
using clima::Family;
struct FakeBus : clima::Bus {
  using Key = std::tuple<int, std::vector<uint8_t>, size_t>;
  std::map<Key, std::vector<uint8_t>> replies;
  std::vector<uint8_t> last;
  std::vector<std::pair<int, std::vector<uint8_t>>> writes;
  bool ack{true};
  bool write(uint8_t a, const uint8_t *p, size_t n) override {
    last = n ? std::vector<uint8_t>(p, p+n) : std::vector<uint8_t>{};
    writes.push_back({a, last});
    return ack;
  }
  bool read(uint8_t a, uint8_t *p, size_t n) override {
    auto it = replies.find({a,last,n});
    if (it == replies.end()) return false;
    std::copy(it->second.begin(), it->second.end(), p);
    return true;
  }
  uint32_t waited{0};
  void wait(uint32_t ms) override { waited += ms; }
};
int passed=0, failed=0;
void check(bool ok, const char *name) {
  if (ok) ++passed; else { ++failed; std::cerr << "FAIL " << name << '\n'; }
}
int main() {
  const uint8_t word[]{0xBE,0xEF};
  check(clima::crc8(word,2,0xFF)==0x92,"Sensirion published CRC vector");
  FakeBus empty; empty.ack=false;
  for (uint8_t a : {0x23,0x38,0x40,0x44,0x45,0x46,0x5C,0x76,0x77})
    check(clima::detect(empty,a)==Family::NONE,"empty connector stays absent");
  FakeBus ack_only;
  check(clima::detect(ack_only,0x44)==Family::NONE,"ACK is not sensor identity");
  // Fixed wire frames with CRCs, not values produced by the code under test.
  FakeBus sht4; sht4.replies[{0x44,{0x89},6}]={0xBE,0xEF,0x92,0xBE,0xEF,0x92};
  check(clima::detect(sht4,0x44)==Family::SHT4X,"SHT4x serial and both CRCs");
  sht4.replies.begin()->second[5]^=1;
  check(clima::detect(sht4,0x44)==Family::NONE,"bad second CRC rejects SHT4x");
  FakeBus sht3; sht3.replies[{0x45,{0x36,0x82},6}]={0xBE,0xEF,0x92,0xBE,0xEF,0x92};
  check(clima::detect(sht3,0x45)==Family::SHT3X,"SHT3x alternate address");
  FakeBus clone; clone.replies[{0x44,{0x24,0x00},6}]={0xBE,0xEF,0x92,0xBE,0xEF,0x92};
  check(clima::detect(clone,0x44)==Family::SHT3X,"SHT3x measurement fallback without serial");
  // Seen on a real SHT30 at 0x45: valid CRCs to the SHT4x serial command too.
  FakeBus sht30_89; sht30_89.replies[{0x45,{0x89},6}]={0xBE,0xEF,0x92,0xBE,0xEF,0x92};
  sht30_89.replies[{0x45,{0x24,0x00},6}]={0xBE,0xEF,0x92,0xBE,0xEF,0x92};
  check(clima::detect(sht30_89,0x45)==Family::SHT3X,"SHT3x answering 0x89 is still SHT3x");
  sht4.replies.begin()->second[5]^=1; sht4.waited=0;
  check(clima::detect(sht4,0x44)==Family::SHT4X && sht4.waited>=110,"SHT4x waits out the 0x24 heater pulse");
  FakeBus bme; bme.replies[{0x76,{0xD0},1}]={0x60};
  check(clima::detect(bme,0x76)==Family::BME280,"BME280 chip ID");
  FakeBus bmp; bmp.replies[{0x76,{0xD0},1}]={0x58};
  check(clima::detect(bmp,0x76)==Family::BMP280,"BMP280 chip ID at 0x76");
  bmp.replies[{0x77,{0xD0},1}]={0x58};
  check(clima::detect(bmp,0x77)==Family::BMP280,"BMP280 chip ID at 0x77");
  FakeBus unknown_id; unknown_id.replies[{0x76,{0xD0},1}]={0x00};
  check(clima::detect(unknown_id,0x76)==Family::NONE,"unknown chip ID is not BMP/BME");
  FakeBus bh; bh.replies[{0x23,{0x20},2}]={0x00,0x00};
  check(clima::detect(bh,0x23)==Family::BH1750,"darkness zero is a real BH1750 reading");
  FakeBus ht;
  ht.replies[{0x40,{0xF3},3}]={0x68,0x3A,0x7C};
  ht.replies[{0x40,{0xF5},3}]={0x68,0x3A,0x7C};
  check(clima::detect(ht,0x40)==Family::HT21,"HT21 compatible measurements and CRC");
  ht.replies[{0x40,{0xF5},3}][2]^=1;
  check(clima::detect(ht,0x40)==Family::NONE,"HT21 corrupt humidity rejected");
  FakeBus aht; aht.replies[{0x38,{0xAC,0x33,0x00},6}]={0x08,0x80,0x00,0x06,0x00,0x00};
  check(clima::detect(aht,0x38)==Family::AHT10,"AHT10 calibrated sample");
  aht.replies.begin()->second[0]=0x88;
  check(clima::detect(aht,0x38)==Family::NONE,"busy AHT is not ready");
  FakeBus unknown;
  check(clima::detect(unknown,0x50)==Family::NONE && unknown.writes.empty(),"unknown address is untouched");
  FakeBus mixed;
  mixed.replies[{0x44,{0x89},6}]={0xBE,0xEF,0x92,0xBE,0xEF,0x92};
  mixed.replies[{0x45,{0x36,0x82},6}]={0xBE,0xEF,0x92,0xBE,0xEF,0x92};
  mixed.replies[{0x23,{0x20},2}]={0x00,0x00};
  check(clima::detect(mixed,0x44)==Family::SHT4X && clima::detect(mixed,0x45)==Family::SHT3X &&
        clima::detect(mixed,0x23)==Family::BH1750,"mixed families remain independent on one bus");
  const uint8_t dht11[]{60,0,24,5,89}, dht22[]{2,88,0,245,79};
  auto r=clima::decode_dht(dht11);
  check(r.model==clima::DhtModel::DHT11 && r.temperature==24.5f && r.humidity==60,"DHT11 payload selects its own format");
  r=clima::decode_dht(dht22);
  check(r.model==clima::DhtModel::DHT22 && r.temperature==24.5f && r.humidity==60,"DHT22 payload is not decoded as DHT11");
  const uint8_t negative[]{1,244,128,55,172}; r=clima::decode_dht(negative);
  check(r.model==clima::DhtModel::DHT22 && r.temperature==-5.5f && r.humidity==50,"negative DHT22 uses sign magnitude");
  const uint8_t corrupt[]{2,88,0,245,80}, stuck[]{0,0,0,0,0}, stuck_high[]{255,255,255,255,255};
  check(clima::decode_dht(corrupt).model==clima::DhtModel::NONE,"DHT checksum rejects corrupt sample");
  check(clima::decode_dht(stuck).model==clima::DhtModel::NONE,"stuck low does not announce a sensor");
  check(clima::decode_dht(stuck_high).model==clima::DhtModel::NONE,"stuck high does not announce a sensor");
  const uint8_t impossible[]{3,233,0,245,225};
  check(clima::decode_dht(impossible).model==clima::DhtModel::NONE,"DHT humidity above 100 rejected");
  const uint8_t zero_temp[]{1,244,0,0,245}; r=clima::decode_dht(zero_temp);
  check(r.model==clima::DhtModel::DHT22 && r.temperature==0 && r.humidity==50,"zero temperature is valid");
  clima::Presence state(15000);
  check(!state.accept(NAN,0) && !state.seen,"no entity for an absent sensor");
  check(!state.accept(INFINITY,100) && !state.seen,"infinity cannot announce presence");
  check(!state.expire(60000),"empty slot has no expiry to publish");
  check(state.accept(0,1000) && state.seen,"first valid zero announces the entity");
  check(!state.expire(15999),"last valid sample remains fresh before its deadline");
  check(state.expire(16000),"silent sensor expires at deadline");
  check(!state.expire(17000),"expiry is emitted once per outage");
  check(state.accept(25,18000) && !state.missing,"recovery reuses known entity");
  check(state.accept(NAN,19000) && state.missing,"known sensor reports explicit failure");
  check(!state.expire(40000),"explicit failure is not republished as another expiry");
  clima::Presence wrap(30000);
  wrap.accept(24,0xFFFFF000U);
  check(!wrap.expire(0x00002000U),"millis wrap does not expire a fresh DHT sample");
  check(wrap.expire(0x00007000U),"DHT expiry works across millis wrap");
  std::cout << "CLIMA_PROBE passed=" << passed << " failed=" << failed << '\n';
  return failed ? EXIT_FAILURE : EXIT_SUCCESS;
}
