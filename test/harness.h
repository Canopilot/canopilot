// Arnés mínimo de tests host para cp_core. Sin dependencias.
// TEST_CASE("nombre") { CHECK(...); }  — main.cpp corre todos e imprime el resumen.
#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <sstream>
#include <string>
#include <vector>

namespace cptest {

struct Case {
  const char *name;
  void (*fn)();
};

inline std::vector<Case> &cases() {
  static std::vector<Case> all;
  return all;
}

inline int &failures_in_case() {
  static int n = 0;
  return n;
}

struct Registrar {
  Registrar(const char *name, void (*fn)()) { cases().push_back({name, fn}); }
};

inline void report(const char *file, int line, const std::string &what) {
  ++failures_in_case();
  std::printf("      %s:%d: %s\n", file, line, what.c_str());
}

template<typename T> std::string show(const T &v) {
  std::ostringstream os;
  os << v;
  return os.str();
}
inline std::string show(bool v) { return v ? "true" : "false"; }
inline std::string show(const std::string &v) { return "\"" + v + "\""; }
inline std::string show(const char *v) { return v ? "\"" + std::string(v) + "\"" : "null"; }
inline std::string show(uint8_t v) { return std::to_string(v); }
inline std::string show(int8_t v) { return std::to_string(v); }

}  // namespace cptest

#define CP_TEST_CAT2(a, b) a##b
#define CP_TEST_CAT(a, b) CP_TEST_CAT2(a, b)
#define CP_TEST_CASE_IMPL(fn, name) \
  static void fn(); \
  static const cptest::Registrar CP_TEST_CAT(fn, _reg)(name, &fn); \
  static void fn()
#define TEST_CASE(name) CP_TEST_CASE_IMPL(CP_TEST_CAT(cp_test_, __COUNTER__), name)

#define CHECK(expr) \
  do { \
    if (!(expr)) \
      cptest::report(__FILE__, __LINE__, "CHECK(" #expr ")"); \
  } while (0)

// Copia los valores: una referencia a io.to(x).back() quedaría colgando del vector temporal.
#define CHECK_EQ(a, b) \
  do { \
    const auto cp_a_ = (a); \
    const auto cp_b_ = (b); \
    if (!(cp_a_ == cp_b_)) \
      cptest::report(__FILE__, __LINE__, \
                     "CHECK_EQ(" #a ", " #b "): " + cptest::show(cp_a_) + " != " + cptest::show(cp_b_)); \
  } while (0)

#define CHECK_NEAR(a, b, tol) \
  do { \
    const double cp_a_ = static_cast<double>(a); \
    const double cp_b_ = static_cast<double>(b); \
    if (!(std::fabs(cp_a_ - cp_b_) <= static_cast<double>(tol))) \
      cptest::report(__FILE__, __LINE__, \
                     "CHECK_NEAR(" #a ", " #b "): " + cptest::show(cp_a_) + " vs " + cptest::show(cp_b_)); \
  } while (0)
