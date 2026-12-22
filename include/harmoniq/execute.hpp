#pragma once

#include <cstddef>
#include <optional>
#include <string>

#include "harmoniq/client.hpp"

namespace harmoniq {

/** De aquí sale la API key cuando no se llamó a `configure`. */
inline constexpr const char* kApiKeyVariable = "HARMONIQ_API_KEY";

/** Deja lista la credencial que usa `execute`. No llama a la red. */
void configure(const std::string& apiKey, const Backend& backend = planq(),
               LogLevel logLevel = LogLevel::Info);

/** Usa un cliente ya construido, por ejemplo con transporte propio. */
void configure(HarmoniQClient client);

/**
 * Ejecución directa, como la escribe el compositor de PlanQ:
 *
 *     harmoniq::configure("qk_live_…");
 *     harmoniq::Circuit circuit(2, 2);
 *     circuit.h(0);
 *     circuit.cx(0, 1);
 *     auto result = harmoniq::execute::circuit(circuit, {
 *         .shots = 1024,
 *         .computer = "Hopper",
 *     });
 */
namespace execute {

struct Options {
  std::size_t shots = 1024;
  std::optional<std::string> computer = std::nullopt;
  std::optional<long long> seed = std::nullopt;
  std::optional<double> temperature = std::nullopt;
  std::optional<double> magneticFieldStability = std::nullopt;
  std::optional<double> laserIntensityNoise = std::nullopt;
  std::optional<std::string> workspaceId = std::nullopt;
};

/** Lo que `circuit` le pide al cliente. */
RunOptions toRunOptions(const Options& options);

/** Ejecuta el circuito en una computadora de PlanQ y devuelve los conteos. */
RunResult circuit(const QuantumCircuit& circuit, const Options& options = {});

}  // namespace execute
}  // namespace harmoniq
