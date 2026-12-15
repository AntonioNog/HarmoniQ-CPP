#pragma once

#include <string>

#include "harmoniq/circuit.hpp"

namespace harmoniq {

/**
 * Puente de interoperabilidad: exporta a OpenQASM 2.0.
 *
 * El formato nativo de HarmoniQ es HQC (ver hqc.hpp y HQC.md), que no pierde
 * nada: rejilla, ruido, configuración de ejecución y el vocabulario completo
 * de la plataforma. OpenQASM 2.0 no puede cargar nada de eso y rechaza varias
 * compuertas, pero lo lee todo el ecosistema, así que este puente se mantiene
 * para llevar circuitos a Qiskit, Cirq o tket. Es solo de salida.
 *
 * Lanza UnsupportedInQASM si algo no tiene equivalente.
 */
std::string toOpenQASM(const QuantumCircuit& circuit, const std::string& qreg = "q",
                       const std::string& creg = "c");

}  // namespace harmoniq
