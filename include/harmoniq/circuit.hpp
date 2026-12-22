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

  /** Par de Bell: 50% 00, 50% 11. */
  static QuantumCircuit bell();
  /** Estado GHZ: todos los cúbits salen en 0, o todos en 1, nunca mezclados. */
  static QuantumCircuit ghz(std::size_t qubits);
  /** Superposición pareja: los 2^n estados base con la misma probabilidad. */
  static QuantumCircuit uniform(std::size_t qubits);
  /** Transformada cuántica de Fourier; `swaps` deja el resultado en orden natural. */
  static QuantumCircuit qft(std::size_t qubits, bool swaps = true);
  /** Un cúbit girado theta en Y: el circuito más chico con probabilidad ajustable. */
  static QuantumCircuit rotation(double theta);

  /** Cuántos cúbits reserva el circuito. */
  std::size_t qubitCount() const { return qubits_; }
  /** Cuántos bits clásicos reserva. */
  std::size_t clbitCount() const { return clbits_; }
  /** El nombre del circuito, si se le dio uno. */
  const std::string& name() const { return name_; }
  /** Le pone nombre al circuito. */
  void setName(std::string name) { name_ = std::move(name); }

  /** Las compuertas con su posición en la rejilla. */
  const std::vector<PlacedGate>& placedGates() const { return placed_; }
  /** Las mediciones declaradas, cúbit a bit clásico. */
  const std::vector<QubitMeasurement>& measurements() const { return measurements_; }
  /** Las compuertas en el orden en que se aplicaron, sin su posición en la rejilla. */
  std::vector<Gate> gates() const;

  /** Profundidad: columnas que ocupa el circuito, no cuántas compuertas tiene. */
  std::size_t depth() const;
  /** Cierto si el circuito mide algo. Si no, `run` medirá todos los cúbits por ti. */
  bool hasMeasurements() const { return !measurements_.empty(); }
  /** Compuertas de un cúbit y de varios, para el registro. */
  std::pair<std::size_t, std::size_t> gateCounts() const;

  /** Aplica una compuerta ya construida. Toda la API pasa por aquí. */
  QuantumCircuit& apply(Gate gate);

  /** Identidad: no cambia el estado. Sirve para reservar un lugar en la rejilla. */
  QuantumCircuit& i(Qubit q);
  /** Identidad, con el nombre que usa el compositor. */
  QuantumCircuit& id(Qubit q);
  /** Intercambia |0> y |1>: la NOT cuántica. */
  QuantumCircuit& x(Qubit q);
  /** Media vuelta alrededor de Y: invierte el cúbit y le suma una fase de i. */
  QuantumCircuit& y(Qubit q);
  /** Cambia el signo de |1> y deja |0> intacto. */
  QuantumCircuit& z(Qubit q);
  /** Hadamard: abre la superposición pareja entre |0> y |1>. */
  QuantumCircuit& h(Qubit q);
  /** Cuarto de vuelta de fase: multiplica |1> por i. */
  QuantumCircuit& s(Qubit q);
  /** La inversa de `s`: multiplica |1> por -i. */
  QuantumCircuit& sdg(Qubit q);
  /** Octavo de vuelta de fase: multiplica |1> por exp(i pi/4). */
  QuantumCircuit& t(Qubit q);
  /** La inversa de `t`. */
  QuantumCircuit& tdg(Qubit q);
  /** Raíz cuadrada de `x`: aplicarla dos veces equivale a una `x`. */
  QuantumCircuit& sx(Qubit q);
  /** La inversa de `sx`. */
  QuantumCircuit& sxdg(Qubit q);
  /** Devuelve el cúbit a |0> a media ejecución. */
  QuantumCircuit& reset(Qubit q);

  /** Gira theta radianes alrededor del eje X. */
  QuantumCircuit& rx(Qubit q, double theta);
  /** Gira theta radianes alrededor del eje Y: mueve probabilidad sin fases complejas. */
  QuantumCircuit& ry(Qubit q, double theta);
  /** Gira theta radianes alrededor del eje Z: solo cambia la fase. */
  QuantumCircuit& rz(Qubit q, double theta);
  /** Suma la fase lam a |1> y deja |0> intacto. */
  QuantumCircuit& phase(Qubit q, double lambda);
  /** Nombre corto de `phase`. */
  QuantumCircuit& p(Qubit q, double lambda);
  /** La compuerta general de un cúbit: cualquier rotación, en tres ángulos. */
  QuantumCircuit& u(Qubit q, double theta, double phi, double lambda);

  /** Una Hadamard sobre todos los cúbits. */
  QuantumCircuit& hAll();

  /** NOT controlada: invierte `target` solo si `control` vale 1. */
  QuantumCircuit& cx(Qubit control, Qubit target);
  /** Cambia el signo solo cuando los dos cúbits valen 1. */
  QuantumCircuit& cz(Qubit control, Qubit target);
  /** Aplica la fase lam solo cuando los dos cúbits valen 1. */
  QuantumCircuit& cphase(Qubit control, Qubit target, double lambda);
  /** Toffoli: invierte `target` solo si los dos controles valen 1. */
  QuantumCircuit& ccx(Qubit first, Qubit second, Qubit target);
  /** Intercambia el estado de dos cúbits. */
  QuantumCircuit& swap(Qubit a, Qubit b);
  /** Rotación conjunta XX: la interacción nativa entre dos iones atrapados. */
  QuantumCircuit& rxx(Qubit a, Qubit b, double theta);
  /** Rotación conjunta ZZ: acumula fase según la paridad de los dos cúbits. */
  QuantumCircuit& rzz(Qubit a, Qubit b, double theta);

  /** Nombre corto de `cphase`. */
  QuantumCircuit& cp(Qubit control, Qubit target, double lambda);
  /** Aplica `y` a `target` solo si `control` vale 1. */
  QuantumCircuit& cy(Qubit control, Qubit target);
  /** Pone `target` en superposición solo si `control` vale 1. */
  QuantumCircuit& ch(Qubit control, Qubit target);
  /** Media inversión controlada: dos seguidas equivalen a una `cx`. */
  QuantumCircuit& csx(Qubit control, Qubit target);
  /** Gira `target` alrededor de X solo si `control` vale 1. */
  QuantumCircuit& crx(Qubit control, Qubit target, double theta);
  /** Gira `target` alrededor de Y solo si `control` vale 1. */
  QuantumCircuit& cry(Qubit control, Qubit target, double theta);
  /** Gira `target` alrededor de Z solo si `control` vale 1. */
  QuantumCircuit& crz(Qubit control, Qubit target, double theta);
  /** Cambia el signo solo cuando los tres cúbits valen 1. */
  QuantumCircuit& ccz(Qubit first, Qubit second, Qubit target);
  /** Fredkin: intercambia `a` y `b` solo si `control` vale 1. */
  QuantumCircuit& cswap(Qubit control, Qubit a, Qubit b);
  /** Rotación conjunta YY: con `rxx` y `rzz` arma la interacción de Heisenberg. */
  QuantumCircuit& ryy(Qubit a, Qubit b, double theta);
  /** Gira `b` alrededor de X en un sentido u otro según el valor de `a`. */
  QuantumCircuit& rzx(Qubit a, Qubit b, double theta);
  /** Intercambia dos cúbits y suma una fase i cuando son distintos. */
  QuantumCircuit& iswap(Qubit a, Qubit b);
  /** Resonancia cruzada con eco: una `cx` salvo giros de un cúbit. */
  QuantumCircuit& ecr(Qubit a, Qubit b);
  /** Toffoli con fases relativas: usa menos compuertas de dos cúbits. */
  QuantumCircuit& rccx(Qubit first, Qubit second, Qubit target);
  /** La versión de `rccx` con tres controles. */
  QuantumCircuit& rc3x(Qubit first, Qubit second, Qubit third, Qubit target);
  /** Separador: no cambia el estado, impide reordenar y se dibuja en el diagrama. */
  QuantumCircuit& barrier();

  /** Cualquier compuerta con controles arbitrarios. */
  QuantumCircuit& controlled(const std::string& kind, std::vector<Qubit> controls,
                             Qubit target, std::vector<double> angles = {});

  /** Mide un cúbit hacia un bit clásico concreto. */
  QuantumCircuit& measure(Qubit qubit, std::optional<Clbit> into = std::nullopt);
  /** Mide todos los cúbits en el bit clásico del mismo índice. */
  QuantumCircuit& measureAll();

  /** Inserta otro circuito remapeando sus cúbits. */
  QuantumCircuit& append(const QuantumCircuit& other, std::vector<Qubit> mapping = {});

  /** Copia independiente: modificarla no toca el original. */
  QuantumCircuit clone() const;

  /** Lanza si algo está mal; se llama antes de cada ejecución. */
  void validate() const;

  /** Dibujo ASCII del circuito. */
  std::string diagram() const;
  /** El diagrama ASCII del circuito. */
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

/** El nombre que escribe el compositor de PlanQ: `Circuit circuit(2, 2);`. */
using Circuit = QuantumCircuit;

}  // namespace harmoniq
