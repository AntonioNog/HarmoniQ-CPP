#pragma once

#include <optional>
#include <string>
#include <vector>

#include "harmoniq/client.hpp"

namespace harmoniq {

struct Check {
  std::string name;
  bool passed = false;
  std::string detail;
  double duration = 0;
  bool critical = false;
  bool skipped = false;

  std::string symbol() const { return skipped ? "–" : (passed ? "✓" : "✗"); }
};

class Diagnostics {
 public:
  Diagnostics(std::string backend, std::string credential, std::vector<Check> checks,
              std::string version = "1.0.0")
      : backend_(std::move(backend)), credential_(std::move(credential)),
        checks_(std::move(checks)), version_(std::move(version)) {}

  const std::vector<Check>& checks() const { return checks_; }
  bool allPassed() const;
  std::vector<Check> failures() const;
  std::vector<Check> criticalFailures() const;
  std::string report() const;

 private:
  std::string backend_;
  std::string credential_;
  std::vector<Check> checks_;
  std::string version_;
};

/** Estado base más probable según el simulador local, sin muestrear. */
std::optional<std::string> expectedOutcome(const QuantumCircuit& circuit);

/**
 * Revisa de punta a punta que la librería funcione contra el backend.
 *
 * La revisión de orden de bits es la que más importa: un desacuerdo ahí
 * invierte en silencio todos los resultados asimétricos.
 */
Diagnostics diagnose(HarmoniQClient& client,
                     const std::optional<std::string>& service = std::nullopt,
                     bool runLiveCircuit = true);

}  // namespace harmoniq
