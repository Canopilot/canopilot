// Corre todos los TEST_CASE registrados. Un argumento opcional filtra por substring del nombre.
#include <cstring>

#include "harness.h"

int main(int argc, char **argv) {
  const char *filter = argc > 1 ? argv[1] : nullptr;
  int passed = 0;
  int failed = 0;
  for (const auto &c : cptest::cases()) {
    if (filter != nullptr && std::strstr(c.name, filter) == nullptr)
      continue;
    cptest::failures_in_case() = 0;
    c.fn();
    if (cptest::failures_in_case() == 0) {
      ++passed;
      std::printf("  ok     %s\n", c.name);
    } else {
      ++failed;
      std::printf("  FALLA  %s\n", c.name);
    }
  }
  std::printf("\n%d tests: %d passed, %d failed\n", passed + failed, passed, failed);
  return failed == 0 ? 0 : 1;
}
