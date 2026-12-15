#pragma once

#include <optional>
#include <string>
#include <vector>

#include "harmoniq/client.hpp"

namespace harmoniq {

/** El resultado de una revisión del diagnóstico. */
struct Check {
  /** Qué se revisó. */
  std::string name;
  /** Si la revisión pasó. */
  bool passed = false;
  /** Qué encontró. */
  std::string detail;
  /** Lo que tardó, en segundos. */
  double duration = 0;
  /** Si fallar aquí invalida usar la librería contra ese backend. */
  bool critical = false;
  /** Si la revisión se omitió. */
  bool skipped = false;

  /** El signo con que aparece en el reporte: ✓, ✗ o –. */
  std::string symbol() const { return skipped ? "–" : (passed ? "✓" : "✗"); }
};

/** El informe completo: backend, credencial y todas las revisiones. */
class Diagnostics {
 public:
  Diagnostics(std::string backend, std::string credential, std::vector<Check> checks,
              std::string version = "1.0.0")
      : backend_(std::move(backend)), credential_(std::move(credential)),
        checks_(std::move(checks)), version_(std::move(version)) {}

  /** Cada revisión con su resultado. */
  const std::vector<Check>& checks() const { return checks_; }
  /** Cierto si ninguna revisión falló; las omitidas no cuentan. */
  bool allPassed() const;
  /** Las revisiones que fallaron, sin contar las omitidas. */
  std::vector<Check> failures() const;
  /** Las fallas que invalidan usar la librería contra ese backend. */
  std::vector<Check> criticalFailures() const;
  /** El informe completo, ya formateado para imprimirlo. */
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
