#include "mdns_packet.h"

#include <cctype>
#include <map>

namespace cp {

namespace {

constexpr uint16_t kTypeA = 1;
constexpr uint16_t kTypePtr = 12;
constexpr uint16_t kTypeTxt = 16;
constexpr uint16_t kTypeSrv = 33;

uint16_t be16(const uint8_t *p) { return static_cast<uint16_t>((p[0] << 8) | p[1]); }

std::string lower(std::string s) {
  for (auto &c : s)
    c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
  return s;
}

// Lee un nombre con compresión desde `pos`. Deja `pos` después del nombre en el lugar original.
bool read_name(const uint8_t *buf, size_t len, size_t &pos, std::vector<std::string> &labels, size_t end) {
  labels.clear();
  size_t p = pos;
  bool jumped = false;
  int jumps = 0;
  while (true) {
    const size_t limit = jumped ? len : end;
    if (p >= limit)
      return false;
    const uint8_t n = buf[p];
    if (n == 0) {
      if (!jumped)
        pos = p + 1;
      return true;
    }
    if ((n & 0xC0) == 0xC0) {
      if (p + 1 >= limit || ++jumps > 16)
        return false;
      const size_t target = static_cast<size_t>(((n & 0x3F) << 8) | buf[p + 1]);
      if (!jumped)
        pos = p + 2;
      jumped = true;
      p = target;
      continue;
    }
    if ((n & 0xC0) != 0 || p + 1 + n > limit)
      return false;
    labels.emplace_back(reinterpret_cast<const char *>(buf + p + 1), n);
    p += 1 + n;
  }
}

bool read_name(const uint8_t *buf, size_t len, size_t &pos, std::vector<std::string> &labels) {
  return read_name(buf, len, pos, labels, len);
}

std::string join(const std::vector<std::string> &labels) {
  std::string out;
  for (const auto &l : labels)
    out += (out.empty() ? "" : ".") + l;
  return out;
}

}  // namespace

std::vector<uint8_t> mdns_build_query(const std::string &service, uint16_t id) {
  std::vector<uint8_t> out = {static_cast<uint8_t>(id >> 8), static_cast<uint8_t>(id & 0xFF), 0, 0, 0, 1, 0, 0, 0, 0, 0, 0};
  size_t start = 0;
  while (start <= service.size()) {
    size_t dot = service.find('.', start);
    if (dot == std::string::npos)
      dot = service.size();
    const size_t n = dot - start;
    if (n > 0 && n < 64) {
      out.push_back(static_cast<uint8_t>(n));
      out.insert(out.end(), service.begin() + static_cast<std::ptrdiff_t>(start),
                 service.begin() + static_cast<std::ptrdiff_t>(dot));
    }
    start = dot + 1;
  }
  out.push_back(0);
  out.insert(out.end(), {0, kTypePtr, 0, 1});  // PTR, clase IN
  return out;
}

bool mdns_parse_response(const uint8_t *buf, size_t len, const std::string &service, std::vector<MdnsInstance> &out) {
  if (len < 12 || (buf[2] & 0x80) == 0)  // tiene que ser respuesta (QR = 1)
    return false;
  const uint16_t questions = be16(buf + 4);
  const size_t records = static_cast<size_t>(be16(buf + 6)) + be16(buf + 8) + be16(buf + 10);
  size_t pos = 12;
  std::vector<std::string> labels;
  for (uint16_t i = 0; i < questions; i++) {
    if (!read_name(buf, len, pos, labels) || pos + 4 > len)
      return false;
    pos += 4;
  }

  const std::string wanted = lower(service);
  std::vector<std::string> instances;  // nombres completos, en minúscula
  std::map<std::string, std::string> first_label;
  struct Srv {
    std::string target;
    uint16_t port;
  };
  std::map<std::string, Srv> srv;
  std::map<std::string, std::vector<std::string>> txt;
  std::map<std::string, std::string> a;

  for (size_t i = 0; i < records; i++) {
    if (!read_name(buf, len, pos, labels) || pos + 10 > len)
      return false;
    const std::string name = lower(join(labels));
    const uint16_t type = be16(buf + pos);
    const uint16_t rdlen = be16(buf + pos + 8);
    pos += 10;
    if (pos + rdlen > len)
      return false;
    const size_t rdata = pos;
    pos += rdlen;
    if (type == kTypePtr && name == wanted) {
      size_t p = rdata;
      if (!read_name(buf, len, p, labels, rdata + rdlen) || labels.empty())
        continue;
      const std::string full = lower(join(labels));
      first_label[full] = labels.front();
      instances.push_back(full);
    } else if (type == kTypeSrv && rdlen >= 7) {
      size_t p = rdata + 6;
      if (!read_name(buf, len, p, labels, rdata + rdlen))
        continue;
      srv[name] = Srv{lower(join(labels)), be16(buf + rdata + 4)};
    } else if (type == kTypeTxt) {
      std::vector<std::string> keys;
      for (size_t p = rdata; p < rdata + rdlen;) {
        const size_t n = buf[p];
        if (p + 1 + n > rdata + rdlen)
          break;
        const std::string entry(reinterpret_cast<const char *>(buf + p + 1), n);
        if (!entry.empty())
          keys.push_back(entry.substr(0, entry.find('=')));
        p += 1 + n;
      }
      txt[name] = keys;
    } else if (type == kTypeA && rdlen == 4) {
      const uint8_t *ip = buf + rdata;
      a[name] = std::to_string(ip[0]) + "." + std::to_string(ip[1]) + "." + std::to_string(ip[2]) + "." +
                std::to_string(ip[3]);
    }
  }

  for (const auto &full : instances) {
    const auto s = srv.find(full);
    if (s == srv.end())
      continue;
    MdnsInstance inst;
    inst.name = first_label[full];
    const auto ip = a.find(s->second.target);
    inst.host = ip != a.end() ? ip->second : s->second.target;
    inst.port = s->second.port;
    const auto t = txt.find(full);
    if (t != txt.end())
      inst.txt_keys = t->second;
    out.push_back(inst);
  }
  return true;
}

}  // namespace cp
