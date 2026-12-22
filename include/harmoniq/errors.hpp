#pragma once

#include <optional>
#include <stdexcept>
#include <string>

namespace harmoniq {

/** Base de todos los errores de la librería. */
class Error : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
  /** Si vale la pena reintentar la llamada. */
  virtual bool retryable() const { return false; }
  /** El estado HTTP que lo provocó, si vino de la red. */
  virtual std::optional<int> statusCode() const { return std::nullopt; }
  /** Qué hacer al respecto, en una línea. */
  virtual std::string hint() const = 0;
};

/** El circuito no es válido: se detecta antes de gastar una llamada. */
class CircuitError : public Error {
 public:
  using Error::Error;
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "revisa la construcción del circuito"; }
};

/** Se pidió un circuito con cero cúbits. */
class EmptyCircuit : public CircuitError {
 public:
  EmptyCircuit() : CircuitError("el circuito no tiene compuertas") {}
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "agrega al menos una compuerta antes de ejecutar"; }
};

/** La compuerta recibió un número de objetivos distinto del que admite. */
class WrongTargetCount : public CircuitError {
 public:
  WrongTargetCount(const std::string& kind, std::size_t expected, std::size_t got);
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "corrige los cúbits objetivo de esa compuerta"; }
};

/** La compuerta recibió un número de ángulos distinto del que admite. */
class WrongAngleCount : public CircuitError {
 public:
  WrongAngleCount(const std::string& kind, std::size_t expected, std::size_t got);
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "pasa los ángulos que la compuerta necesita"; }
};

/** La compuerta repite un cúbit entre objetivos y controles. */
class RepeatedQubit : public CircuitError {
 public:
  RepeatedQubit(const std::string& kind, std::size_t qubit);
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "una compuerta no puede usar el mismo cúbit como control y objetivo";
  }
};

/** Una compuerta apunta a un cúbit que el circuito no reservó. */
class QubitOutOfRange : public CircuitError {
 public:
  QubitOutOfRange(std::size_t qubit, std::size_t count);
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "amplía el circuito o corrige el índice"; }
};

/** El circuito excede los cúbits que admite el simulador local. */
class TooManyQubits : public CircuitError {
 public:
  TooManyQubits(std::size_t requested, std::size_t limit);
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "usa menos cúbits en local, o ejecuta en el backend remoto";
  }
};

/** La compuerta no tiene equivalente en OpenQASM 2.0; en HQC sí. */
class UnsupportedInQASM : public CircuitError {
 public:
  explicit UnsupportedInQASM(const std::string& kind);
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "usa HQC, el formato nativo, que sí la representa";
  }
};

/** El simulador local todavía no implementa esa compuerta. */
class UnsupportedInSimulator : public CircuitError {
 public:
  explicit UnsupportedInSimulator(const std::string& kind);
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "el simulador local no implementa esa compuerta"; }
};

/** La respuesta del servidor no trae las compuertas del circuito. */
class MissingCircuitData : public CircuitError {
 public:
  MissingCircuitData() : CircuitError("al circuito guardado le faltan compuertas o cúbits") {}
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "verifica el id del circuito en la plataforma"; }
};

/** Falta la credencial por completo. */
class MissingCredential : public Error {
 public:
  MissingCredential() : Error("no hay credencial configurada") {}
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "usa harmoniq::configure(apiKey), la variable HARMONIQ_API_KEY, "
           "harmoniq::connect(apiKey) o harmoniq::signIn(correo, contraseña)";
  }
};

/** Errores que vienen del servidor. */
class ApiError : public Error {
 public:
  ApiError(std::string message, int status) : Error(std::move(message)), status_(status) {}
  /** El estado HTTP que devolvió el servicio. */
  std::optional<int> statusCode() const override { return status_; }

 private:
  int status_;
};

/** El servidor rechazó la API key: inactiva, mal copiada o revocada. */
class InvalidAPIKey : public ApiError {
 public:
  InvalidAPIKey() : ApiError("el servidor rechazó la API key", 401) {}
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "revisa la clave en la plataforma; debe empezar con qk_live_ o qk_test_";
  }
};

/** No hay saldo para ejecutar lo que se pidió. */
class InsufficientCredits : public ApiError {
 public:
  explicit InsufficientCredits(const std::string& detail);
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "recarga créditos o usa un espacio de trabajo con tokens disponibles";
  }
};

/** La credencial es válida pero no cubre esta operación. */
class Forbidden : public ApiError {
 public:
  explicit Forbidden(const std::string& detail);
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "la clave no tiene permiso para ese servicio o espacio de trabajo";
  }
};

/** El recurso no existe: identificador o URL base equivocados. */
class NotFound : public ApiError {
 public:
  explicit NotFound(const std::string& detail);
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "verifica el id o la ruta solicitada"; }
};

/** El servidor rechazó el cuerpo de la petición. */
class InvalidRequest : public ApiError {
 public:
  explicit InvalidRequest(const std::string& detail);
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "el servidor rechazó el cuerpo; revisa cúbits, disparos y servicio";
  }
};

/** Se alcanzó el límite de peticiones; trae el tiempo de espera si el servidor lo indicó. */
class RateLimited : public ApiError {
 public:
  explicit RateLimited(std::optional<double> retryAfter);
  /** Cierto: conviene reintentar después de esperar. */
  bool retryable() const override { return true; }
  /** Cuántos segundos pide esperar el servicio. */
  std::optional<double> retryAfter() const { return retryAfter_; }
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "espera unos segundos y vuelve a intentar"; }

 private:
  std::optional<double> retryAfter_;
};

/** Fallo del lado del servidor, de los que vale la pena reintentar. */
class ServerError : public ApiError {
 public:
  ServerError(int status, const std::string& detail);
  /** Cierto: el fallo es del servidor y suele ser pasajero. */
  bool retryable() const override { return true; }
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "es del lado del servidor; la librería ya reintentó, intenta más tarde";
  }
};

/** El servidor respondió con un estado que la librería no esperaba. */
class UnexpectedStatus : public ApiError {
 public:
  UnexpectedStatus(int status, const std::string& detail);
  /** Qué revisar para corregirlo. */
  std::string hint() const override { return "respuesta no prevista; revisa la versión de la API"; }
};

/** No se pudo hablar con el servidor. */
class TransportError : public Error {
 public:
  explicit TransportError(const std::string& detail);
  /** Cierto: no se llegó al servidor y puede ser pasajero. */
  bool retryable() const override { return true; }
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "revisa la conexión y que la URL del backend sea alcanzable";
  }
};

}  // namespace harmoniq
