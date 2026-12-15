#pragma once

#include <optional>
#include <stdexcept>
#include <string>

namespace harmoniq {

/** Base de todos los errores de la librería. */
class Error : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
  virtual bool retryable() const { return false; }
  virtual std::optional<int> statusCode() const { return std::nullopt; }
  /** Qué hacer al respecto, en una línea. */
  virtual std::string hint() const = 0;
};

/** El circuito no es válido: se detecta antes de gastar una llamada. */
class CircuitError : public Error {
 public:
  using Error::Error;
  std::string hint() const override { return "revisa la construcción del circuito"; }
};

class EmptyCircuit : public CircuitError {
 public:
  EmptyCircuit() : CircuitError("el circuito no tiene compuertas") {}
  std::string hint() const override { return "agrega al menos una compuerta antes de ejecutar"; }
};

class WrongTargetCount : public CircuitError {
 public:
  WrongTargetCount(const std::string& kind, std::size_t expected, std::size_t got);
  std::string hint() const override { return "corrige los cúbits objetivo de esa compuerta"; }
};

class WrongAngleCount : public CircuitError {
 public:
  WrongAngleCount(const std::string& kind, std::size_t expected, std::size_t got);
  std::string hint() const override { return "pasa los ángulos que la compuerta necesita"; }
};

class RepeatedQubit : public CircuitError {
 public:
  RepeatedQubit(const std::string& kind, std::size_t qubit);
  std::string hint() const override {
    return "una compuerta no puede usar el mismo cúbit como control y objetivo";
  }
};

class QubitOutOfRange : public CircuitError {
 public:
  QubitOutOfRange(std::size_t qubit, std::size_t count);
  std::string hint() const override { return "amplía el circuito o corrige el índice"; }
};

class TooManyQubits : public CircuitError {
 public:
  TooManyQubits(std::size_t requested, std::size_t limit);
  std::string hint() const override {
    return "usa menos cúbits en local, o ejecuta en el backend remoto";
  }
};

class UnsupportedInQASM : public CircuitError {
 public:
  explicit UnsupportedInQASM(const std::string& kind);
  std::string hint() const override {
    return "usa HQC, el formato nativo, que sí la representa";
  }
};

class UnsupportedInSimulator : public CircuitError {
 public:
  explicit UnsupportedInSimulator(const std::string& kind);
  std::string hint() const override { return "el simulador local no implementa esa compuerta"; }
};

class MissingCircuitData : public CircuitError {
 public:
  MissingCircuitData() : CircuitError("al circuito guardado le faltan compuertas o cúbits") {}
  std::string hint() const override { return "verifica el id del circuito en la plataforma"; }
};

/** Falta la credencial por completo. */
class MissingCredential : public Error {
 public:
  MissingCredential() : Error("no hay credencial configurada") {}
  std::string hint() const override {
    return "usa harmoniq::connect(apiKey) o harmoniq::signIn(correo, contraseña)";
  }
};

/** Errores que vienen del servidor. */
class ApiError : public Error {
 public:
  ApiError(std::string message, int status) : Error(std::move(message)), status_(status) {}
  std::optional<int> statusCode() const override { return status_; }

 private:
  int status_;
};

class InvalidAPIKey : public ApiError {
 public:
  InvalidAPIKey() : ApiError("el servidor rechazó la API key", 401) {}
  std::string hint() const override {
    return "revisa la clave en la plataforma; debe empezar con qk_live_ o qk_test_";
  }
};

class InsufficientCredits : public ApiError {
 public:
  explicit InsufficientCredits(const std::string& detail);
  std::string hint() const override {
    return "recarga créditos o usa un espacio de trabajo con tokens disponibles";
  }
};

class Forbidden : public ApiError {
 public:
  explicit Forbidden(const std::string& detail);
  std::string hint() const override {
    return "la clave no tiene permiso para ese servicio o espacio de trabajo";
  }
};

class NotFound : public ApiError {
 public:
  explicit NotFound(const std::string& detail);
  std::string hint() const override { return "verifica el id o la ruta solicitada"; }
};

class InvalidRequest : public ApiError {
 public:
  explicit InvalidRequest(const std::string& detail);
  std::string hint() const override {
    return "el servidor rechazó el cuerpo; revisa cúbits, disparos y servicio";
  }
};

class RateLimited : public ApiError {
 public:
  explicit RateLimited(std::optional<double> retryAfter);
  bool retryable() const override { return true; }
  std::optional<double> retryAfter() const { return retryAfter_; }
  std::string hint() const override { return "espera unos segundos y vuelve a intentar"; }

 private:
  std::optional<double> retryAfter_;
};

class ServerError : public ApiError {
 public:
  ServerError(int status, const std::string& detail);
  bool retryable() const override { return true; }
  std::string hint() const override {
    return "es del lado del servidor; la librería ya reintentó, intenta más tarde";
  }
};

class UnexpectedStatus : public ApiError {
 public:
  UnexpectedStatus(int status, const std::string& detail);
  std::string hint() const override { return "respuesta no prevista; revisa la versión de la API"; }
};

/** No se pudo hablar con el servidor. */
class TransportError : public Error {
 public:
  explicit TransportError(const std::string& detail);
  bool retryable() const override { return true; }
  std::string hint() const override {
    return "revisa la conexión y que la URL del backend sea alcanzable";
  }
};

}  // namespace harmoniq
