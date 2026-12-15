#pragma once

// Arnés mínimo: sin dependencias, suficiente para aserciones claras.
#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace harness {

struct Case {
  std::string name;
  std::function<void()> body;
};

inline std::vector<Case>& registry() {
  static std::vector<Case> cases;
  return cases;
}

struct Registrar {
  Registrar(const std::string& name, std::function<void()> body) {
    registry().push_back(Case{name, std::move(body)});
  }
};

class Failure : public std::exception {
 public:
  explicit Failure(std::string message) : message_(std::move(message)) {}
  const char* what() const noexcept override { return message_.c_str(); }

 private:
  std::string message_;
};

[[noreturn]] inline void fail(const std::string& message, const char* file, int line) {
  throw Failure(std::string(file) + ":" + std::to_string(line) + "  " + message);
}

inline int run() {
  std::size_t passed = 0;
  std::vector<std::string> failures;
  for (const auto& test : registry()) {
    try {
      test.body();
      ++passed;
    } catch (const Failure& error) {
      failures.push_back(test.name + "\n    " + error.what());
    } catch (const std::exception& error) {
      failures.push_back(test.name + "\n    excepción inesperada: " + error.what());
    }
  }
  std::printf("%zu de %zu pruebas pasaron\n", passed, registry().size());
  for (const auto& message : failures) std::printf("  ✗ %s\n", message.c_str());
  return failures.empty() ? 0 : 1;
}

}  // namespace harness

#define HARMONIQ_CONCAT_INNER(a, b) a##b
#define HARMONIQ_CONCAT(a, b) HARMONIQ_CONCAT_INNER(a, b)

#define TEST(name)                                                               \
  static void HARMONIQ_CONCAT(test_body_, __LINE__)();                           \
  static const harness::Registrar HARMONIQ_CONCAT(test_reg_, __LINE__)(          \
      name, &HARMONIQ_CONCAT(test_body_, __LINE__));                             \
  static void HARMONIQ_CONCAT(test_body_, __LINE__)()

#define CHECK(condition)                                                         \
  do {                                                                           \
    if (!(condition)) harness::fail("falló: " #condition, __FILE__, __LINE__);    \
  } while (false)

#define CHECK_EQ(actual, expected)                                               \
  do {                                                                           \
    auto a_ = (actual);                                                          \
    auto e_ = (expected);                                                        \
    if (!(a_ == e_)) {                                                           \
      harness::fail("se esperaba " #expected " pero llegó " #actual, __FILE__,    \
                    __LINE__);                                                   \
    }                                                                            \
  } while (false)

#define CHECK_NEAR(actual, expected, tolerance)                                  \
  do {                                                                           \
    const double a_ = static_cast<double>(actual);                               \
    const double e_ = static_cast<double>(expected);                             \
    if (!(std::fabs(a_ - e_) < (tolerance))) {                                   \
      char buffer_[160];                                                         \
      std::snprintf(buffer_, sizeof(buffer_), "%.17g no está cerca de %.17g", a_, \
                    e_);                                                        \
      harness::fail(buffer_, __FILE__, __LINE__);                                \
    }                                                                            \
  } while (false)

#define CHECK_THROWS(expression, type)                                           \
  do {                                                                           \
    bool thrown_ = false;                                                        \
    try {                                                                        \
      expression;                                                                \
    } catch (const type&) {                                                      \
      thrown_ = true;                                                            \
    } catch (...) {                                                              \
      harness::fail("lanzó otro tipo, no " #type, __FILE__, __LINE__);            \
    }                                                                            \
    if (!thrown_) harness::fail("no lanzó " #type, __FILE__, __LINE__);           \
  } while (false)
