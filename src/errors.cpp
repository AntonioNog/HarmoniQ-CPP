#include "harmoniq/errors.hpp"

namespace harmoniq {
namespace {
std::string withDetail(const std::string& base, const std::string& detail) {
  return detail.empty() ? base : base + ": " + detail;
}
}  // namespace

WrongTargetCount::WrongTargetCount(const std::string& kind, std::size_t expected,
                                   std::size_t got)
    : CircuitError("la compuerta " + kind + " necesita " + std::to_string(expected) +
                   " cúbit(s) objetivo, recibió " + std::to_string(got)) {}

WrongAngleCount::WrongAngleCount(const std::string& kind, std::size_t expected,
                                 std::size_t got)
    : CircuitError("la compuerta " + kind + " necesita " + std::to_string(expected) +
                   " ángulo(s), recibió " + std::to_string(got)) {}

RepeatedQubit::RepeatedQubit(const std::string& kind, std::size_t qubit)
    : CircuitError("la compuerta " + kind + " repite el cúbit " + std::to_string(qubit)) {}

QubitOutOfRange::QubitOutOfRange(std::size_t qubit, std::size_t count)
    : CircuitError("el cúbit " + std::to_string(qubit) + " está fuera del circuito de " +
                   std::to_string(count) + " cúbits") {}

TooManyQubits::TooManyQubits(std::size_t requested, std::size_t limit)
    : CircuitError("el simulador local admite hasta " + std::to_string(limit) +
                   " cúbits, se pidieron " + std::to_string(requested)) {}

UnsupportedInQASM::UnsupportedInQASM(const std::string& kind)
    : CircuitError("la compuerta " + kind +
                   " no tiene equivalente en OpenQASM 2.0; usa HQC, el formato "
                   "nativo, que no pierde nada") {}

UnsupportedInSimulator::UnsupportedInSimulator(const std::string& kind)
    : CircuitError("el simulador local no implementa la compuerta " + kind) {}

InsufficientCredits::InsufficientCredits(const std::string& detail)
    : ApiError(withDetail("créditos insuficientes", detail), 400) {}

Forbidden::Forbidden(const std::string& detail)
    : ApiError(withDetail("acceso denegado", detail), 403) {}

NotFound::NotFound(const std::string& detail)
    : ApiError(withDetail("no encontrado", detail), 404) {}

InvalidRequest::InvalidRequest(const std::string& detail)
    : ApiError(withDetail("solicitud inválida", detail), 400) {}

RateLimited::RateLimited(std::optional<double> retryAfter)
    : ApiError("demasiadas solicitudes", 429), retryAfter_(retryAfter) {}

ServerError::ServerError(int status, const std::string& detail)
    : ApiError(withDetail("error del servidor (" + std::to_string(status) + ")", detail),
               status) {}

UnexpectedStatus::UnexpectedStatus(int status, const std::string& detail)
    : ApiError(withDetail("estado inesperado (" + std::to_string(status) + ")", detail),
               status) {}

TransportError::TransportError(const std::string& detail)
    : Error("no se pudo conectar: " + detail) {}

}  // namespace harmoniq
