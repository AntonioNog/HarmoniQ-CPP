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

/** Las tres coordenadas del vector de Bloch de un cúbit. */
struct BlochVector {
  /** La componente en X. */
  double x = 0;
  /** La componente en Y. */
  double y = 0;
  /** La componente en Z. */
  double z = 0;
};

/** Una amplitud compleja, con su parte real y su imaginaria. */
struct Amplitude {
  /** La parte real. */
  double re = 0;
  /** La parte imaginaria. */
  double im = 0;
};

/** Estado puro. El cúbit 0 es el carácter de más a la izquierda. */
class Statevector {
 public:
  Statevector(std::vector<double> re, std::vector<double> im, std::size_t qubitCount)
      : re_(std::move(re)), im_(std::move(im)), qubitCount_(qubitCount) {}

  /** Cuántos cúbits describe el vector. */
  std::size_t qubitCount() const { return qubitCount_; }
  /** Las partes reales de las amplitudes. */
  const std::vector<double>& re() const { return re_; }
  /** Las partes imaginarias de las amplitudes. */
  const std::vector<double>& im() const { return im_; }

  /** Probabilidad de cada estado base, en el orden del índice. */
  std::vector<double> probabilities() const;
  /** Amplitud compleja de un estado base; None si la cadena no mide lo que el circuito. */
  std::optional<Amplitude> amplitude(const std::string& basisState) const;
  /** Probabilidad de leer exactamente esa cadena de bits. */
  double probability(const std::string& basisState) const;
  /** Probabilidad de que ese cúbit salga 1, sin importar los demás. */
  double probabilityOfOne(Qubit qubit) const;
  /** Vector de Bloch; su longitud menor que 1 señala entrelazamiento. */
  BlochVector bloch(Qubit qubit) const;
  /** Suma de todas las probabilidades: vale 1 salvo error numérico. */
  double norm() const;
  /** Las amplitudes con peso, una por renglón. */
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

  /** Cuántos cúbits describe la matriz. */
  std::size_t qubitCount() const { return qubitCount_; }
  /** Lado de la matriz: 2 elevado al número de cúbits. */
  std::size_t dimension() const { return dimension_; }

  /** El elemento (fila, columna) de la matriz. */
  Amplitude at(std::size_t row, std::size_t column) const;
  /** La diagonal: la probabilidad de cada estado base. */
  std::vector<double> probabilities() const;
  /** Probabilidad de leer esa cadena de bits. */
  double probability(const std::string& basisState) const;
  /** Traza de la matriz: vale 1 si el estado está bien normalizado. */
  double trace() const;
  /** tr(ρ²): 1 en un estado puro, menos con ruido. */
  double purity() const;
  /** Cierto si no hay mezcla: la pureza vale 1 dentro de la tolerancia. */
  bool isPure(double tolerance = 1e-9) const;
  /** Vector de Bloch del cúbit; se acorta con el ruido y con el entrelazamiento. */
  BlochVector bloch(Qubit qubit) const;
  /** Pureza, traza y las probabilidades con peso. */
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
  /** Tope de cúbits sin ruido, por la memoria que pide. */
  static constexpr std::size_t kMaxQubits = 22;
  /** Tope de cúbits con ruido, que cuesta el cuadrado. */
  static constexpr std::size_t kMaxNoisyQubits = 10;

  explicit LocalSimulator(std::optional<long long> seed = std::nullopt) : seed_(seed) {}

  /** Evoluciona el circuito sin ruido y devuelve el estado puro. */
  Statevector statevector(const QuantumCircuit& circuit) const;
  /** Evoluciona con ruido: exacto, pero la memoria crece al cuadrado. */
  DensityMatrix densityMatrix(const QuantumCircuit& circuit,
                              const NoiseModel& noise = NoiseModel::ideal()) const;

  /** Ejecuta el circuito en el dispositivo y devuelve conteos. */
  RunResult run(const QuantumCircuit& circuit, const RunOptions& options) const;
  /** Ejecuta el circuito en el dispositivo y devuelve conteos. */
  RunResult run(const QuantumCircuit& circuit, std::size_t shots = 1024) const;

  /** Sortea los disparos a partir de las probabilidades, con error de lectura opcional. */
  Counts sample(const std::vector<double>& probabilities, const QuantumCircuit& circuit,
                std::size_t shots, double readoutError = 0) const;

 private:
  std::optional<long long> seed_;
};

}  // namespace harmoniq
