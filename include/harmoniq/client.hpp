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
  /** Nombre legible del servicio. */
  std::string name = "PlanQ";
  /** URL base contra la que se arman las rutas. */
  std::string baseURL = kDefaultBaseURL;

  /** Nombre y URL base del servicio. */
  std::string toString() const { return name + " (" + baseURL + ")"; }
};

/** El servicio de PlanQ, que es el backend por omisión. */
Backend planq();

/** API key o token de sesión. */
class Credential {
 public:
  /** Qué clase de credencial es: ninguna, API key o sesión. */
  enum class Kind { None, ApiKey, Bearer };

  Credential() = default;
  /** Credencial a partir de una API key. */
  static Credential apiKey(std::string value);
  /** Credencial a partir de un token de sesión. */
  static Credential bearer(std::string value);

  /** Qué clase de credencial es. */
  Kind kind() const { return kind_; }
  /** El secreto, que nunca se imprime entero. */
  const std::string& value() const { return value_; }
  /** Nunca imprime el secreto completo. */
  std::string redacted() const;
  /** Nombre legible del tipo de credencial. */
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

/** Cliente de la API de un backend. */
class HarmoniQClient {
 public:
  /** Los ajustes del cliente: reintentos, espera y tiempo límite. */
  struct Options {
    /** Con qué credencial se habla. */
    Credential credential;
    /** A qué servicio se habla. */
    Backend backend = planq();
    /** A dónde van los mensajes del registro. */
    std::shared_ptr<Logger> logger;
    /** Quién hace la llamada HTTP; se puede sustituir en pruebas. */
    std::shared_ptr<Transport> transport;
    /** Cuántas veces se reintenta un fallo reintentable. */
    std::size_t maxRetries = 2;
    /** Espera inicial entre reintentos, que va creciendo. */
    double retryBaseDelay = 0.5;
    /** Segundos que se espera antes de rendirse. */
    double timeoutSeconds = 120;
  };

  explicit HarmoniQClient(Options options);

  /** A qué servicio se habla. */
  const Backend& backend() const { return options_.backend; }
  /** La credencial con la que habla este cliente. */
  const Credential& credential() const { return options_.credential; }
  /** A dónde van los mensajes del registro. */
  Logger& logger() const { return *options_.logger; }

  /** La llamada cruda al servicio, con reintentos y traducción de errores. */
  Json request(const std::string& method, const std::string& path,
               const std::optional<Json>& body = std::nullopt,
               const std::optional<std::string>& form = std::nullopt,
               const std::string& query = {});

  /** Ejecuta el circuito en el servicio y devuelve los conteos. */
  RunResult run(const QuantumCircuit& circuit, const RunOptions& options);
  /** Ejecuta el circuito en el servicio y devuelve los conteos. */
  RunResult run(const QuantumCircuit& circuit, std::size_t shots = 1024,
                const std::optional<std::string>& service = std::nullopt);

  /** Estima el costo sin ejecutar ni cobrar. Requiere API key. */
  CreditQuote estimate(const QuantumCircuit& circuit, std::size_t shots = 1024,
                       const std::optional<std::string>& service = std::nullopt);

  /** Comprueba que la credencial sirve, sin gastar créditos. */
  void validateCredential();
  /** Como `validate_credential`, pero devuelve un booleano en lugar de lanzar. */
  bool isCredentialValid();

  /** Datos de la cuenta dueña de la credencial. */
  Json accountMe();
  /** Créditos disponibles en la cuenta. */
  Json creditsBalance();
  /** Consumo acumulado de un espacio de trabajo. */
  Json workspaceUsage(const std::string& id);
  /** Las API keys de la cuenta, sin su valor secreto. */
  Json apiKeysList();
  /** Los espacios de trabajo que la credencial puede ver. */
  std::vector<Json> workspacesList();
  /** Crea una API key nueva. Su valor solo se puede leer en esta respuesta. */
  Json apiKeysCreate(const std::string& name,
                     const std::optional<std::string>& description = std::nullopt,
                     const std::optional<std::string>& workspaceId = std::nullopt);

  /** Guarda el circuito en la plataforma y devuelve su registro. */
  Json circuitsSave(const QuantumCircuit& circuit, const std::string& name,
                    const std::optional<std::string>& description = std::nullopt,
                    bool isPrivate = true);
  /** Trae un circuito guardado tal como lo almacenó la plataforma. */
  Json circuitsGet(const std::string& id);
  /** Cierra el viaje redondo: lo del compositor vuelve a C++. */
  QuantumCircuit circuitsLoad(const std::string& id);
  /** Encola un circuito ya guardado y devuelve el trabajo creado. */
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
