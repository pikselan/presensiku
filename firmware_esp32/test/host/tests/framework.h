// =====================================================================
//  tests/framework.h - tiny assertion framework for host tests
// =====================================================================
#pragma once

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace test {

struct Case {
  const char *name;
  void (*fn)();
};

inline std::vector<Case> &registry() {
  static std::vector<Case> cases;
  return cases;
}

inline int &currentFailures() {
  static int failures = 0;
  return failures;
}

inline bool &verbose() {
  static bool v = false;
  return v;
}

struct Registrar {
  Registrar(const char *name, void (*fn)()) { registry().push_back({name, fn}); }
};

inline void report(bool ok, const char *expr, const char *file, int line,
                   const std::string &detail) {
  if (ok) {
    if (verbose()) printf("   ok   %s\n", expr);
    return;
  }
  currentFailures()++;
  printf("   FAIL %s : %s:%d\n", expr, file, line);
  if (!detail.empty()) printf("        %s\n", detail.c_str());
}

template <typename A, typename B>
inline void reportEq(const A &a, const B &b, const char *expr, const char *file,
                     int line) {
  if (a == b) {
    if (verbose()) printf("   ok   %s\n", expr);
    return;
  }
  currentFailures()++;
  printf("   FAIL %s : %s:%d\n", expr, file, line);
}

inline void reportStr(const std::string &a, const std::string &b, const char *expr,
                      const char *file, int line) {
  if (a == b) {
    if (verbose()) printf("   ok   %s\n", expr);
    return;
  }
  currentFailures()++;
  printf("   FAIL %s : %s:%d\n", expr, file, line);
  printf("        expected: [%s]\n        actual  : [%s]\n", b.c_str(), a.c_str());
}

inline void reportContains(const std::string &haystack, const std::string &needle,
                           const char *expr, const char *file, int line) {
  if (haystack.find(needle) != std::string::npos) {
    if (verbose()) printf("   ok   %s\n", expr);
    return;
  }
  currentFailures()++;
  printf("   FAIL %s : %s:%d\n", expr, file, line);
  printf("        [%s] does not contain [%s]\n", haystack.c_str(), needle.c_str());
}

}  // namespace test

#define TEST_CASE(name)                                          \
  static void name();                                            \
  static test::Registrar registrar_##name{#name, &name};         \
  static void name()

#define CHECK(cond)                                                    \
  test::report(static_cast<bool>(cond), #cond, __FILE__, __LINE__, "")

#define CHECK_MSG(cond, msg)                                            \
  test::report(static_cast<bool>(cond), #cond, __FILE__, __LINE__, (msg))

#define CHECK_EQ(a, b) test::reportEq((a), (b), #a " == " #b, __FILE__, __LINE__)

#define CHECK_STR(a, b) \
  test::reportStr((a), (b), #a " == " #b, __FILE__, __LINE__)

#define CHECK_CONTAINS(haystack, needle) \
  test::reportContains((haystack), (needle), #haystack " ~ " #needle, __FILE__, __LINE__)

#define CHECK_NEAR(a, b, tol)                                              \
  test::report(std::abs((long)(a) - (long)(b)) <= (tol),                   \
               #a " ~= " #b, __FILE__, __LINE__,                           \
               std::string("values ") + std::to_string((long)(a)) + " vs " + \
                   std::to_string((long)(b)))
