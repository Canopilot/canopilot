#include "arbiter.h"

#include <algorithm>

#include "clock.h"

namespace cp {

const char *to_string(Owner owner) {
  switch (owner) {
    case Owner::BASE:
      return "base";
    case Owner::BACKUP:
      return "respaldo";
    case Owner::CONTROLLER:
      return "controlador";
    case Owner::RULE:
      return "regla";
    case Owner::MANUAL:
      return "manual";
  }
  return "?";
}

void Arbiter::claim(const std::string &output, Owner owner, const std::string &claimant, bool on,
                    const std::string &cause, uint32_t now_ms, uint32_t duration_ms) {
  Entry &entry = this->entries_[output];
  for (Claim &c : entry.claims) {
    if (c.owner == owner && c.claimant == claimant) {
      if (c.on != on || c.duration_ms != duration_ms || duration_ms > 0) {
        c.since_ms = now_ms;
        c.seq = ++this->seq_;
      }
      c.on = on;
      c.cause = cause;
      c.duration_ms = duration_ms;
      return;
    }
  }
  entry.claims.push_back(Claim{owner, claimant, on, cause, now_ms, duration_ms, ++this->seq_});
}

bool Arbiter::extend(const std::string &output, Owner owner, const std::string &claimant,
                     uint32_t now_ms, uint32_t extra_ms) {
  const auto it = this->entries_.find(output);
  if (it == this->entries_.end()) return false;
  for (Claim &c : it->second.claims) {
    if (c.owner != owner || c.claimant != claimant) continue;
    if (c.duration_ms == 0 || ms_since(c.since_ms, now_ms) >= c.duration_ms ||
        extra_ms > UINT32_MAX - c.duration_ms) return false;
    c.duration_ms += extra_ms;
    return true;
  }
  return false;
}

void Arbiter::release(const std::string &output, Owner owner, const std::string &claimant) {
  const auto it = this->entries_.find(output);
  if (it == this->entries_.end())
    return;
  auto &claims = it->second.claims;
  claims.erase(std::remove_if(claims.begin(), claims.end(),
                              [&](const Claim &c) { return c.owner == owner && c.claimant == claimant; }),
               claims.end());
}

void Arbiter::release_owner(Owner owner) {
  for (auto &kv : this->entries_) {
    auto &claims = kv.second.claims;
    claims.erase(std::remove_if(claims.begin(), claims.end(), [owner](const Claim &c) { return c.owner == owner; }),
                 claims.end());
  }
}

void Arbiter::release_rules(const std::set<std::string> &causes, uint32_t now_ms) {
  if (causes.empty()) return;
  for (auto &item : this->entries_) {
    auto &entry = item.second;
    auto &claims = entry.claims;
    claims.erase(std::remove_if(claims.begin(), claims.end(), [&](const Claim &claim) {
      return claim.owner == Owner::RULE && causes.count(claim.claimant);
    }), claims.end());
    if (entry.has_base && causes.count(entry.base_cause))
      this->set_base(item.first, false, "función reasignada", now_ms);
  }
}

void Arbiter::set_base(const std::string &output, bool on, const std::string &cause, uint32_t now_ms) {
  Entry &entry = this->entries_[output];
  if (!entry.has_base || entry.base_on != on)
    entry.base_since_ms = now_ms;
  entry.has_base = true;
  entry.base_on = on;
  entry.base_cause = cause;
}

void Arbiter::expire(uint32_t now_ms) {
  for (auto &kv : this->entries_) {
    auto &claims = kv.second.claims;
    claims.erase(std::remove_if(claims.begin(), claims.end(),
                                [now_ms](const Claim &c) {
                                  return c.duration_ms > 0 && ms_since(c.since_ms, now_ms) >= c.duration_ms;
                                }),
                 claims.end());
  }
}

Resolution Arbiter::resolve(const std::string &output) const {
  Resolution r;
  const auto it = this->entries_.find(output);
  if (it == this->entries_.end())
    return r;
  const Entry &entry = it->second;

  for (int level = static_cast<int>(Owner::MANUAL); level >= static_cast<int>(Owner::BACKUP); level--) {
    const Owner owner = static_cast<Owner>(level);
    const Claim *winner = nullptr;
    for (const Claim &c : entry.claims) {
      if (c.owner != owner)
        continue;
      if (winner == nullptr) {
        winner = &c;
      } else if (owner == Owner::CONTROLLER || owner == Owner::BACKUP) {
        if (c.on && !winner->on)
          winner = &c;  // si alguno pide prender, se prende
      } else if (c.seq > winner->seq) {
        winner = &c;  // regla y manual: el más reciente
      }
    }
    if (winner != nullptr) {
      r.known = true;
      r.on = winner->on;
      r.owner = owner;
      r.claimant = winner->claimant;
      r.cause = winner->cause;
      r.since_ms = winner->since_ms;
      r.duration_ms = winner->duration_ms;
      return r;
    }
  }
  if (entry.has_base) {
    r.known = true;
    r.on = entry.base_on;
    r.owner = Owner::BASE;
    r.cause = entry.base_cause;
    r.since_ms = entry.base_since_ms;
  }
  return r;
}

bool Arbiter::has_claim(const std::string &output, Owner owner, const std::string &claimant) const {
  const auto it = this->entries_.find(output);
  if (it == this->entries_.end())
    return false;
  for (const Claim &c : it->second.claims) {
    if (c.owner == owner && c.claimant == claimant)
      return true;
  }
  return false;
}

bool Arbiter::has_claim(const std::string &output, Owner owner) const {
  const auto it = this->entries_.find(output);
  if (it == this->entries_.end())
    return false;
  if (owner == Owner::BASE)
    return it->second.has_base;
  for (const Claim &c : it->second.claims) {
    if (c.owner == owner)
      return true;
  }
  return false;
}

bool Arbiter::has_untimed_claim(const std::string &output, Owner owner, const std::string &claimant) const {
  const auto entry = this->entries_.find(output);
  if (entry == this->entries_.end()) return false;
  for (const auto &claim : entry->second.claims)
    if (claim.owner == owner && claim.claimant == claimant) return claim.duration_ms == 0;
  return false;
}

std::vector<std::string> Arbiter::outputs() const {
  std::vector<std::string> ids;
  ids.reserve(this->entries_.size());
  for (const auto &kv : this->entries_)
    ids.push_back(kv.first);
  return ids;
}

}  // namespace cp
