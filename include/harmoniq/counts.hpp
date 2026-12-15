#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "harmoniq/gates.hpp"

namespace harmoniq {

/** Un resultado con su probabilidad, para el ranking. */
struct RankedOutcome {
  std::string outcome;
  std::size_t count = 0;
  double probability = 0;
};

/**
 * Conteos de medición con el análisis encima.
 *
 * El cúbit 0 es el carácter de más a la izquierda de cada resultado.
 */
class Counts {
 public:
  Counts() = default;
  explicit Counts(std::map<std::string, std::size_t> values)
      : values_(std::move(values)) {}

  const std::map<std::string, std::size_t>& values() const { return values_; }
  std::size_t total() const;
  bool empty() const { return values_.empty(); }
  std::size_t count(const std::string& outcome) const;
  double probability(const std::string& outcome) const;
  std::map<std::string, double> probabilities() const;

  std::optional<std::string> mostLikely() const;
  std::vector<RankedOutcome> ranked() const;

  /** El bit del cúbit q en un resultado, o nulo si no cabe. */
  std::optional<int> bit(Qubit qubit, const std::string& outcome) const;

  /** Traza fuera los cúbits que no se piden. */
  Counts marginal(const std::vector<Qubit>& qubits) const;

  /** ⟨Z⟩ del cúbit: +1 si siempre sale 0, -1 si siempre sale 1. */
  double expectationZ(Qubit qubit) const;
  /** ⟨Z⊗Z⊗…⟩ sobre todos los cúbits medidos. */
  double parity() const;
  /** Entropía de Shannon en bits. */
  double entropy() const;

  std::string histogram(std::size_t width = 32) const;
  std::string toString() const;

 private:
  std::map<std::string, std::size_t> values_;
};

}  // namespace harmoniq
