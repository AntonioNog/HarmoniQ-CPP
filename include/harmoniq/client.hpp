#pragma once

#include <memory>
#include <optional>
#include <string>
#include <vector>

#include "harmoniq/circuit.hpp"
#include "harmoniq/json.hpp"
#include "harmoniq/logging.hpp"
#include "harmoniq/results.hpp"
#include "harmoniq/transport.hpp"

namespace harmoniq {

inline constexpr const char* kDefaultBaseURL = "https://api-planq.dev.com.pro";

/** Servicio remoto donde se ejecutan los circuitos. */
struct Backend {
  std::string name = "PlanQ";
  std::string baseURL = kDefaultBaseURL;

  std::string toString() const { return name + " (" + baseURL + ")"; }
};

Backend planq();

/** API key o token de sesión. */
class Credential {
 public:
  enum class Kind { None, ApiKey, Bearer };

  Credential() = default;
  static Credential apiKey(std::string value);
  static Credential bearer(std::string value);

  Kind kind() const { return kind_; }
  const std::string& value() const { return value_; }
  /** Nunca imprime el secreto completo. */
  std::string redacted() const;
  std::string description() const;

 private:
  Credential(Kind kind, std::string value) : kind_(kind), value_(std::move(value)) {}

  Kind kind_ = Kind::None;
  std::string value_;
};

/** Cuerpo de /backends/simulate y /api-keys/backends (camelCase). */
Json simulationBody(const QuantumCircuit& circuit, const RunOptions& options);

/** Formato de persistencia del compositor (snake_case). */
Json circuitCreateBody(const QuantumCircuit& circuit, const std::string& name,
                       const std::optional<std::string>& description = std::nullopt,
                       bool isPrivate = true);

/** Reconstruye un circuito guardado, conservando su rejilla. */
QuantumCircuit circuitFromStored(const Json& payload);

/** Traduce un estado HTTP al error que corresponde. */
void throwForStatus(int status, const std::string& body,
                    const std::optional<std::string>& retryAfter);

class HarmoniQClient {
 public:
  struct Options {
    Credential credential;
    Backend backend = planq();
    std::shared_ptr<Logger> logger;
    std::shared_ptr<Transport> transport;
    std::size_t maxRetries = 2;
    double retryBaseDelay = 0.5;
    double timeoutSeconds = 120;
  };

  explicit HarmoniQClient(Options options);

  const Backend& backend() const { return options_.backend; }
  const Credential& credential() const { return options_.credential; }
  Logger& logger() const { return *options_.logger; }

  Json request(const std::string& method, const std::string& path,
               const std::optional<Json>& body = std::nullopt,
               const std::optional<std::string>& form = std::nullopt,
               const std::string& query = {});

  RunResult run(const QuantumCircuit& circuit, const RunOptions& options);
  RunResult run(const QuantumCircuit& circuit, std::size_t shots = 1024,
                const std::optional<std::string>& service = std::nullopt);

  /** Estima el costo sin ejecutar ni cobrar. Requiere API key. */
  CreditQuote estimate(const QuantumCircuit& circuit, std::size_t shots = 1024,
                       const std::optional<std::string>& service = std::nullopt);

  void validateCredential();
  bool isCredentialValid();

  Json accountMe();
  Json creditsBalance();
  Json workspaceUsage(const std::string& id);
  Json apiKeysList();
  std::vector<Json> workspacesList();
  Json apiKeysCreate(const std::string& name,
                     const std::optional<std::string>& description = std::nullopt,
                     const std::optional<std::string>& workspaceId = std::nullopt);

  Json circuitsSave(const QuantumCircuit& circuit, const std::string& name,
                    const std::optional<std::string>& description = std::nullopt,
                    bool isPrivate = true);
  Json circuitsGet(const std::string& id);
  /** Cierra el viaje redondo: lo del compositor vuelve a C++. */
  QuantumCircuit circuitsLoad(const std::string& id);
  Json jobsSubmit(const std::string& circuitId, const std::string& simulator,
                  const RunOptions& options = {});

 private:
  QuantumCircuit prepare(const QuantumCircuit& circuit, const RunOptions& options);
  std::string executionPath() const;

  Options options_;
};

/**
 * Conecta con una API key y la valida contra el backend.
 * La validación no consume créditos.
 */
HarmoniQClient connect(const std::string& apiKey, const Backend& backend = planq(),
                       LogLevel logLevel = LogLevel::Info, bool validate = true);

/** Inicia sesión y devuelve el cliente listo. */
HarmoniQClient signIn(const std::string& email, const std::string& password,
                      const Backend& backend = planq(),
                      LogLevel logLevel = LogLevel::Info);

/** Cliente con una credencial ya construida. */
HarmoniQClient client(Credential credential, const Backend& backend = planq(),
                      LogLevel logLevel = LogLevel::Info);

}  // namespace harmoniq
