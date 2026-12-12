// =====================================================================
//  tests/main.cpp - host test runner
// =====================================================================
#include <cstring>

#include "framework.h"

int main(int argc, char **argv) {
  for (int i = 1; i < argc; ++i) {
    if (strcmp(argv[i], "--verbose") == 0 || strcmp(argv[i], "-v") == 0) {
      test::verbose() = true;
    }
  }

  int totalFailures = 0;
  int ran = 0;
  for (const auto &c : test::registry()) {
    const int before = test::currentFailures();
    printf("\n[ TEST ] %s\n", c.name);
    c.fn();
    ++ran;
    const int failures = test::currentFailures() - before;
    if (failures > 0) totalFailures += failures;
  }

  printf("\n========================================\n");
  printf("%d test case(s), %d check failure(s)\n", ran, totalFailures);
  printf("========================================\n");
  return totalFailures == 0 ? 0 : 1;
}
