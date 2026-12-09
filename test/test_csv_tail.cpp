#include <filesystem>
#include <cstdio>
#include <fstream>
#include <deque>
#include <sys/stat.h>
#include "datalog.h"
#include "harness.h"
#include "phase.h"  // kFactoryRoomId, que usa el FileLog extraído
#include "profile.h"
#include "../sim/master_host/history_reader.h"

namespace csv_tail_pc {
#include "audit-filelog.inc"
}
using namespace cp;
namespace {
struct Fixture {
  csv_tail_pc::FileLog first;
  const int32_t day=days_from_civil(2026,10,10);
  Fixture() { static unsigned n=0;first.dir=".build/csv-tail-"+std::to_string(++n);CHECK(!std::filesystem::exists(first.dir));std::filesystem::create_directories(first.dir); }
  ~Fixture() { std::filesystem::remove_all(first.dir); }
  LogRecord record(const char *value,const std::string &cause="") { LogRecord r;r.time_valid=true;r.day=day;r.sec_of_day=36000;r.epoch_s=int64_t(day)*86400+36000+10800;r.kind=LogKind::EVENT;r.id="fixture";r.value=value;r.cause=cause;return r; }
  void raw(const std::string &tail) { std::ofstream out(daily_file_name(day,first.dir),std::ios::binary|std::ios::app);out<<tail; }
  std::vector<LogRecord> read() { std::vector<LogRecord> rows;CHECK(first.read_day(day,[&](const std::string &line){LogRecord r;if(read_csv_record(line,-10800,r))rows.push_back(r);}));return rows; }
  std::string bytes() { std::ifstream in(daily_file_name(day,first.dir),std::ios::binary);return {std::istreambuf_iterator<char>(in),std::istreambuf_iterator<char>()}; }
};
}

TEST_CASE("CSV: siguiente append tras reboot no se pega a cola incompleta") {
  Fixture f;f.first.append(f.record("antes"));const auto prefix=f.bytes();
  const auto broken=csv_line(f.record("incompleto"),"Sala");f.raw(broken.substr(0,broken.size()/2));
  csv_tail_pc::FileLog reboot;reboot.dir=f.first.dir;reboot.append(f.record("despues"));CHECK(!reboot.write_failed);
  const auto rows=f.read();CHECK_EQ(rows.size(),2U);if(rows.size()==2){CHECK_EQ(rows[0].value,std::string("antes"));CHECK_EQ(rows[1].value,std::string("despues"));}
  CHECK(f.bytes().find(prefix)==0);
}

TEST_CASE("CSV: cola cortada dentro de comillas con newline no traga registros nuevos") {
  Fixture f;f.first.append(f.record("antes"));const auto prefix=f.bytes();
  const auto broken=csv_line(f.record("incompleto","regla \"a\"\nsegunda linea"),"Sala");const auto cut=broken.find('\n');CHECK(cut!=std::string::npos);f.raw(broken.substr(0,cut+1));
  csv_tail_pc::FileLog reboot;reboot.dir=f.first.dir;reboot.append(f.record("despues1"));reboot.append(f.record("despues2"));
  const auto rows=f.read();CHECK_EQ(rows.size(),3U);if(rows.size()==3){CHECK_EQ(rows[1].value,std::string("despues1"));CHECK_EQ(rows[2].value,std::string("despues2"));}
  CHECK(f.bytes().find(prefix)==0);
}

TEST_CASE("CSV: CSV multilinea completo y comillas dobles queda intacto al reabrir") {
  Fixture f;const auto r=f.record("antes","primera \"comilla\"\nsegunda, con coma\r\ntercera");f.first.append(r);const auto prefix=f.bytes();
  csv_tail_pc::FileLog reboot;reboot.dir=f.first.dir;reboot.append(f.record("despues"));
  const auto rows=f.read();CHECK_EQ(rows.size(),2U);if(rows.size()==2){CHECK_EQ(rows[0].cause,r.cause);CHECK_EQ(rows[1].value,std::string("despues"));}
  CHECK(f.bytes()==prefix+csv_line(f.record("despues"),"Sala")+'\n');
}
