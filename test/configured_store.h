#pragma once

#include "master.h"

namespace cptest {

// Los bancos de API, control y persistencia representan un master ya instalado.
struct ConfiguredStore : cp::Store {
  cp::StoreRead read_status(const std::string &section, std::string &data) override {
    const auto status = Store::read_status(section, data);
    if (status != cp::StoreRead::ABSENT || section != "formato") return status;
    data = R"({"version":1})";
    return cp::StoreRead::FOUND;
  }
};

}  // namespace cptest
