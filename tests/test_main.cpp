#include "test.h"

int main() {
  int passed = 0;
  int failed = 0;
  for (const auto& test : testfw::registry()) {
    testfw::currentFailures() = 0;
    test.fn();
    if (testfw::currentFailures() == 0) {
      ++passed;
    } else {
      ++failed;
      std::cerr << "FAIL " << test.name << "\n";
    }
  }
  std::cout << passed << " passed, " << failed << " failed\n";
  return failed == 0 ? 0 : 1;
}
