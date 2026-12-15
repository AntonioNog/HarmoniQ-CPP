#pragma once

#include <string>

#include "harmoniq/circuit.hpp"

namespace harmoniq {

/** Exporta a OpenQASM 2.0. Lanza UnsupportedInQASM si algo no tiene equivalente. */
std::string toOpenQASM(const QuantumCircuit& circuit, const std::string& qreg = "q",
                       const std::string& creg = "c");

}  // namespace harmoniq
