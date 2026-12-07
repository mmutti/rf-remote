// Minimal self-registering test framework for host-side unit tests.
#pragma once

#include <functional>
#include <iostream>
#include <sstream>
#include <string>
#include <vector>

namespace testfw {

struct TestCase {
  const char* name;
  std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
  static std::vector<TestCase> tests;
  return tests;
}

inline int& currentFailures() {
  static int failures = 0;
  return failures;
}

struct Registrar {
  Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

inline void reportFailure(const char* file, int line, const std::string& message) {
  ++currentFailures();
  std::cerr << "  " << file << ":" << line << ": " << message << "\n";
}

template <typename T>
std::string toString(const T& value) {
  std::ostringstream out;
  out << value;
  return out.str();
}

template <typename T>
std::string toString(const std::vector<T>& values) {
  std::ostringstream out;
  out << "{";
  for (size_t i = 0; i < values.size(); ++i) {
    if (i) out << ",";
    out << +values[i];
  }
  out << "}";
  return out.str();
}

}  // namespace testfw

#define TEST(name)                                                       \
  static void test_##name();                                             \
  static testfw::Registrar registrar_##name(#name, test_##name);         \
  static void test_##name()

#define CHECK(cond)                                                      \
  do {                                                                   \
    if (!(cond)) testfw::reportFailure(__FILE__, __LINE__, "CHECK(" #cond ")"); \
  } while (0)

#define CHECK_EQ(actual, expected)                                       \
  do {                                                                   \
    const auto& a_ = (actual);                                           \
    const auto& e_ = (expected);                                         \
    if (!(a_ == e_))                                                     \
      testfw::reportFailure(__FILE__, __LINE__,                          \
                            std::string("CHECK_EQ(" #actual ", " #expected "): got ") + \
                                testfw::toString(a_) + ", expected " + testfw::toString(e_)); \
  } while (0)
