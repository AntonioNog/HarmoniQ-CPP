#pragma once

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "harmoniq/circuit.hpp"
#include "harmoniq/counts.hpp"
#include "harmoniq/noise.hpp"
#include "harmoniq/results.hpp"

namespace harmoniq {

/** Generador reproducible: misma semilla, mismos resultados. */
class Mulberry32 {
 public:
  explicit Mulberry32(std::uint32_t seed) : state_(seed) {}
  double operator()();

 private:
  std::uint32_t state_;
};

/** Etiqueta binaria de un índice, con el cúbit 0 a la izquierda. */
std::string label(std::size_t index, std::size_t width);

struct BlochVector {
  double x = 0;
  double y = 0;
  double z = 0;
};

struct Amplitude {
  double re = 0;
  double im = 0;
};

/** Estado puro. El cúbit 0 es el carácter de más a la izquierda. */
class Statevector {
 public:
  Statevector(std::vector<double> re, std::vector<double> im, std::size_t qubitCount)
      : re_(std::move(re)), im_(std::move(im)), qubitCount_(qubitCount) {}

  std::size_t qubitCount() const { return qubitCount_; }
  const std::vector<double>& re() const { return re_; }
  const std::vector<double>& im() const { return im_; }

  std::vector<double> probabilities() const;
  std::optional<Amplitude> amplitude(const std::string& basisState) const;
  double probability(const std::string& basisState) const;
  double probabilityOfOne(Qubit qubit) const;
  /** Vector de Bloch; su longitud menor que 1 señala entrelazamiento. */
  BlochVector bloch(Qubit qubit) const;
  double norm() const;
  std::string toString() const;

 private:
  std::vector<double> re_;
  std::vector<double> im_;
  std::size_t qubitCount_;
};

/** Estado posiblemente mezclado. */
class DensityMatrix {
 public:
  DensityMatrix(std::vector<double> re, std::vector<double> im, std::size_t qubitCount)
      : re_(std::move(re)), im_(std::move(im)), qubitCount_(qubitCount),
        dimension_(std::size_t{1} << qubitCount) {}

  std::size_t qubitCount() const { return qubitCount_; }
  std::size_t dimension() const { return dimension_; }

  Amplitude at(std::size_t row, std::size_t column) const;
  std::vector<double> probabilities() const;
  double probability(const std::string& basisState) const;
  double trace() const;
  /** tr(ρ²): 1 en un estado puro, menos con ruido. */
  double purity() const;
  bool isPure(double tolerance = 1e-9) const;
  BlochVector bloch(Qubit qubit) const;
  std::string toString() const;

 private:
  std::vector<double> re_;
  std::vector<double> im_;
  std::size_t qubitCount_;
  std::size_t dimension_;
};

/**
 * Simulador en el dispositivo: sin red, sin credenciales y sin costo.
 *
 * Sin ruido evoluciona un vector de estado (hasta 22 cúbits). Con ruido
 * evoluciona una matriz de densidad, exacta pero limitada a 10 cúbits.
 */
class LocalSimulator {
 public:
  static constexpr std::size_t kMaxQubits = 22;
  static constexpr std::size_t kMaxNoisyQubits = 10;

  explicit LocalSimulator(std::optional<long long> seed = std::nullopt) : seed_(seed) {}

  Statevector statevector(const QuantumCircuit& circuit) const;
  DensityMatrix densityMatrix(const QuantumCircuit& circuit,
                              const NoiseModel& noise = NoiseModel::ideal()) const;

  RunResult run(const QuantumCircuit& circuit, const RunOptions& options) const;
  RunResult run(const QuantumCircuit& circuit, std::size_t shots = 1024) const;

  Counts sample(const std::vector<double>& probabilities, const QuantumCircuit& circuit,
                std::size_t shots, double readoutError = 0) const;

 private:
  std::optional<long long> seed_;
};

}  // namespace harmoniq
