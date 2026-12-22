#pragma once

/**
 * HarmoniQ: programación cuántica en C++.
 *
 *     #include <harmoniq/harmoniq.hpp>
 *
 *     auto q = harmoniq::connect("qk_live_…");
 *     auto run = q.run(harmoniq::QuantumCircuit::bell(), 1024);
 *     std::cout << run.toString();
 *
 * HarmoniQ es independiente del proveedor: el lenguaje de circuitos no
 * necesita red ni credenciales. Para ejecutar en remoto se elige un Backend;
 * el que viene listo es PlanQ.
 */

#include "harmoniq/circuit.hpp"
#include "harmoniq/client.hpp"
#include "harmoniq/counts.hpp"
#include "harmoniq/diagnostics.hpp"
#include "harmoniq/errors.hpp"
#include "harmoniq/execute.hpp"
#include "harmoniq/expansion.hpp"
#include "harmoniq/gates.hpp"
#include "harmoniq/hqc.hpp"
#include "harmoniq/json.hpp"
#include "harmoniq/logging.hpp"
#include "harmoniq/noise.hpp"
#include "harmoniq/qasm.hpp"
#include "harmoniq/results.hpp"
#include "harmoniq/simulator.hpp"
#include "harmoniq/transport.hpp"

namespace harmoniq {

inline constexpr const char* kVersion = "1.1.0";

/** Simulador en el dispositivo: sin red, sin credenciales y sin costo. */
inline LocalSimulator local(std::optional<long long> seed = std::nullopt) {
  return LocalSimulator(seed);
}

}  // namespace harmoniq
