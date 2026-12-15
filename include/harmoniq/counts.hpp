#pragma once

#include <map>
#include <optional>
#include <string>
#include <vector>

#include "harmoniq/gates.hpp"

namespace harmoniq {

/** Un resultado con su probabilidad, para el ranking. */
struct RankedOutcome {
  /** La cadena de bits. */
  std::string outcome;
  /** Cuántas veces salió. */
  std::size_t count = 0;
  /** Su frecuencia relativa. */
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

  /** El mapa crudo de resultado a número de veces. */
  const std::map<std::string, std::size_t>& values() const { return values_; }
  /** Disparos contados en total. */
  std::size_t total() const;
  /** Cierto si no se contó ni un disparo. */
  bool empty() const { return values_.empty(); }
  /** Las veces que salió ese resultado; 0 si no salió nunca. */
  std::size_t count(const std::string& outcome) const;
  /** Frecuencia relativa de un resultado; 0 si no salió nunca. */
  double probability(const std::string& outcome) const;
  /** Frecuencia relativa de cada resultado. */
  std::map<std::string, double> probabilities() const;

  /** El resultado más frecuente; None si no hubo ninguno. */
  std::optional<std::string> mostLikely() const;
  /** Resultados ordenados de mayor a menor frecuencia. */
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

  /** Histograma de barras en texto, de mayor a menor frecuencia. */
  std::string histogram(std::size_t width = 32) const;
  /** El histograma de barras en texto. */
  std::string toString() const;

 private:
  std::map<std::string, std::size_t> values_;
};

}  // namespace harmoniq
