#pragma once

#include <cstddef>
#include <numbers>
#include <string>
#include <vector>

namespace harmoniq {

/** π, para no depender de M_PI, que no es estándar. */
inline constexpr double kPi = std::numbers::pi;

using Qubit = std::size_t;
using Clbit = std::size_t;

/**
 * Compuertas que el motor acepta. El valor viaja al servidor tal cual,
 * así que estos nombres son el contrato con la plataforma.
 */
namespace gate {
inline constexpr const char* kI = "id";
inline constexpr const char* kX = "x";
inline constexpr const char* kY = "y";
inline constexpr const char* kZ = "z";
inline constexpr const char* kH = "h";
inline constexpr const char* kS = "s";
inline constexpr const char* kT = "t";
inline constexpr const char* kSdg = "sdg";
inline constexpr const char* kTdg = "tdg";
inline constexpr const char* kSx = "sx";
inline constexpr const char* kSxdg = "sxdg";
inline constexpr const char* kRx = "rx";
inline constexpr const char* kRy = "ry";
inline constexpr const char* kRz = "rz";
inline constexpr const char* kP = "p";
inline constexpr const char* kU = "u";
inline constexpr const char* kCx = "cx";
inline constexpr const char* kSwap = "swap";
inline constexpr const char* kRxx = "rxx";
inline constexpr const char* kRyy = "ryy";
inline constexpr const char* kRzz = "rzz";
inline constexpr const char* kRzx = "rzx";
inline constexpr const char* kIswap = "iswap";
inline constexpr const char* kEcr = "ecr";
inline constexpr const char* kCcx = "cxx";
inline constexpr const char* kRccx = "rccx";
inline constexpr const char* kRc3x = "rc3x";
inline constexpr const char* kCmult = "cmult";
inline constexpr const char* kBarrier = "barrier";
inline constexpr const char* kReset = "reset";
inline constexpr const char* kMeasure = "measure";
inline constexpr const char* kControl = "control";
inline constexpr const char* kConditional = "if";
inline constexpr const char* kPhaseDisk = "phase_disk";
inline constexpr const char* kQ = "q";
}  // namespace gate

/** Cúbits objetivo que exige; 0 significa variable. */
std::size_t targetCount(const std::string& kind);

/** Cuántos ángulos consume la compuerta. */
std::size_t angleCount(const std::string& kind);

/** No es una operación física: no altera el estado. */
bool isStructural(const std::string& kind);

/** Si el motor conoce la compuerta. */
bool isKnownGate(const std::string& kind);

/**
 * La compuerta que corresponde a un nombre del compositor. Las controladas se
 * guardan con nombre propio y aquí son la base más sus controles: `cz` es `z`.
 */
std::string kindFromName(const std::string& name);

/** Una compuerta aplicada a cúbits concretos. */
struct Gate {
  /** Qué compuerta es. */
  std::string kind;
  /** Los cúbits sobre los que actúa. */
  std::vector<Qubit> targets;
  /** Los cúbits que la controlan, si los hay. */
  std::vector<Qubit> controls;
  /** Los ángulos que lleva, si los lleva. */
  std::vector<double> angles;

  Gate() = default;
  Gate(std::string kind_, std::vector<Qubit> targets_,
       std::vector<Qubit> controls_ = {}, std::vector<double> angles_ = {})
      /** Qué compuerta es. */
      : kind(std::move(kind_)), targets(std::move(targets_)),
        /** Los cúbits que la controlan, si los hay. */
        controls(std::move(controls_)), angles(std::move(angles_)) {}

  /** Objetivos primero, luego controles: el mismo orden en los cuatro lenguajes. */
  std::vector<Qubit> qubits() const;
  /** Todos los cúbits que toca: objetivos y controles. */
  std::size_t span() const { return targets.size() + controls.size(); }

  /** Nombre con el que el compositor dibuja la compuerta. */
  std::string platformName() const;
};

/** Dónde vive la compuerta en la rejilla del compositor. */
struct PlacedGate {
  /** La compuerta. */
  Gate gate;
  /** Su columna en la rejilla del compositor. */
  std::size_t column = 0;
  /** Su renglón en la rejilla del compositor. */
  std::size_t row = 0;
};

/** Medición de cúbits hacia bits clásicos. */
struct QubitMeasurement {
  /** Los cúbits que se miden. */
  std::vector<Qubit> qubits;
  /** Los bits clásicos donde cae cada uno. */
  std::vector<Clbit> classicalBits;
};

}  // namespace harmoniq
