#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "harmoniq/gates.hpp"

namespace harmoniq {

/**
 * Un circuito cuántico.
 *
 * Los métodos devuelven referencia a sí mismo, así que se encadenan:
 *
 *     QuantumCircuit c(2);
 *     c.h(0).cx(0, 1).measureAll();
 *
 * El cúbit 0 es el carácter de más a la izquierda en los resultados.
 */
class QuantumCircuit {
 public:
  // clbits ausente vale lo mismo que qubits; 0 es cero de verdad.
  explicit QuantumCircuit(std::size_t qubits,
                          std::optional<std::size_t> clbits = std::nullopt,
                          std::string name = {});

  /** Reconstruye un circuito conservando su rejilla; lo usa el viaje redondo. */
  static QuantumCircuit restoring(std::size_t qubits, std::size_t clbits,
                                  std::vector<PlacedGate> placed,
                                  std::vector<QubitMeasurement> measurements,
                                  std::string name = {});

  static QuantumCircuit bell();
  static QuantumCircuit ghz(std::size_t qubits);
  static QuantumCircuit uniform(std::size_t qubits);
  static QuantumCircuit qft(std::size_t qubits, bool swaps = true);
  static QuantumCircuit rotation(double theta);

  std::size_t qubitCount() const { return qubits_; }
  std::size_t clbitCount() const { return clbits_; }
  const std::string& name() const { return name_; }
  void setName(std::string name) { name_ = std::move(name); }

  const std::vector<PlacedGate>& placedGates() const { return placed_; }
  const std::vector<QubitMeasurement>& measurements() const { return measurements_; }
  std::vector<Gate> gates() const;

  std::size_t depth() const;
  bool hasMeasurements() const { return !measurements_.empty(); }
  /** Compuertas de un cúbit y de varios, para el registro. */
  std::pair<std::size_t, std::size_t> gateCounts() const;

  QuantumCircuit& apply(Gate gate);

  QuantumCircuit& i(Qubit q);
  QuantumCircuit& x(Qubit q);
  QuantumCircuit& y(Qubit q);
  QuantumCircuit& z(Qubit q);
  QuantumCircuit& h(Qubit q);
  QuantumCircuit& s(Qubit q);
  QuantumCircuit& sdg(Qubit q);
  QuantumCircuit& t(Qubit q);
  QuantumCircuit& tdg(Qubit q);
  QuantumCircuit& sx(Qubit q);
  QuantumCircuit& sxdg(Qubit q);
  QuantumCircuit& reset(Qubit q);

  QuantumCircuit& rx(Qubit q, double theta);
  QuantumCircuit& ry(Qubit q, double theta);
  QuantumCircuit& rz(Qubit q, double theta);
  QuantumCircuit& phase(Qubit q, double lambda);
  QuantumCircuit& u(Qubit q, double theta, double phi, double lambda);

  QuantumCircuit& hAll();

  QuantumCircuit& cx(Qubit control, Qubit target);
  QuantumCircuit& cz(Qubit control, Qubit target);
  QuantumCircuit& cphase(Qubit control, Qubit target, double lambda);
  QuantumCircuit& ccx(Qubit first, Qubit second, Qubit target);
  QuantumCircuit& swap(Qubit a, Qubit b);
  QuantumCircuit& rxx(Qubit a, Qubit b, double theta);
  QuantumCircuit& rzz(Qubit a, Qubit b, double theta);
  QuantumCircuit& barrier();

  /** Cualquier compuerta con controles arbitrarios. */
  QuantumCircuit& controlled(const std::string& kind, std::vector<Qubit> controls,
                             Qubit target, std::vector<double> angles = {});

  QuantumCircuit& measure(Qubit qubit, std::optional<Clbit> into = std::nullopt);
  QuantumCircuit& measureAll();

  /** Inserta otro circuito remapeando sus cúbits. */
  QuantumCircuit& append(const QuantumCircuit& other, std::vector<Qubit> mapping = {});

  QuantumCircuit clone() const;

  /** Lanza si algo está mal; se llama antes de cada ejecución. */
  void validate() const;

  std::string diagram() const;
  std::string toString() const { return diagram(); }

 private:
  QuantumCircuit() = default;
  void requireQubit(Qubit qubit) const;

  std::size_t qubits_ = 0;
  std::size_t clbits_ = 0;
  std::string name_;
  std::vector<PlacedGate> placed_;
  std::vector<QubitMeasurement> measurements_;
  std::vector<std::size_t> nextColumn_;
};

}  // namespace harmoniq
