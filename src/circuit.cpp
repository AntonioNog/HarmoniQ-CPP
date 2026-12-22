#include "harmoniq/circuit.hpp"

#include <algorithm>
#include <cmath>
#include <set>

#include "harmoniq/errors.hpp"

namespace harmoniq {

QuantumCircuit::QuantumCircuit(std::size_t qubits, std::optional<std::size_t> clbits,
                               std::string name)
    : qubits_(qubits), clbits_(clbits.value_or(qubits)), name_(std::move(name)),
      nextColumn_(qubits, 0) {}

QuantumCircuit QuantumCircuit::restoring(std::size_t qubits, std::size_t clbits,
                                         std::vector<PlacedGate> placed,
                                         std::vector<QubitMeasurement> measurements,
                                         std::string name) {
  QuantumCircuit circuit;
  circuit.qubits_ = qubits;
  circuit.clbits_ = clbits;  // restoring siempre recibe el valor explícito
  circuit.name_ = std::move(name);
  circuit.placed_ = std::move(placed);
  circuit.measurements_ = std::move(measurements);
  circuit.nextColumn_.assign(qubits, 0);
  // La rejilla se conserva: lo siguiente se encola después de lo que ya había.
  for (const auto& placed_gate : circuit.placed_) {
    for (Qubit qubit : placed_gate.gate.qubits()) {
      if (qubit < qubits) {
        circuit.nextColumn_[qubit] =
            std::max(circuit.nextColumn_[qubit], placed_gate.column + 1);
      }
    }
  }
  return circuit;
}

QuantumCircuit QuantumCircuit::bell() {
  QuantumCircuit circuit(2, std::nullopt, "Bell");
  circuit.h(0).cx(0, 1).measureAll();
  return circuit;
}

QuantumCircuit QuantumCircuit::ghz(std::size_t qubits) {
  if (qubits < 2) throw QubitOutOfRange(qubits, 2);
  QuantumCircuit circuit(qubits, std::nullopt, "GHZ-" + std::to_string(qubits));
  circuit.h(0);
  for (Qubit q = 1; q < qubits; ++q) circuit.cx(q - 1, q);
  return circuit.measureAll();
}

QuantumCircuit QuantumCircuit::uniform(std::size_t qubits) {
  QuantumCircuit circuit(qubits, std::nullopt, "Uniforme-" + std::to_string(qubits));
  return circuit.hAll().measureAll();
}

QuantumCircuit QuantumCircuit::qft(std::size_t qubits, bool swaps) {
  QuantumCircuit circuit(qubits, std::nullopt, "QFT-" + std::to_string(qubits));
  for (Qubit j = 0; j < qubits; ++j) {
    circuit.h(j);
    for (Qubit k = j + 1; k < qubits; ++k) {
      circuit.cphase(k, j, kPi / std::pow(2.0, static_cast<double>(k - j)));
    }
  }
  if (swaps) {
    for (Qubit j = 0; j < qubits / 2; ++j) circuit.swap(j, qubits - 1 - j);
  }
  return circuit;
}

QuantumCircuit QuantumCircuit::rotation(double theta) {
  QuantumCircuit circuit(1, std::nullopt, "RY");
  return circuit.ry(0, theta).measureAll();
}

std::vector<Gate> QuantumCircuit::gates() const {
  std::vector<Gate> all;
  all.reserve(placed_.size());
  for (const auto& placed : placed_) all.push_back(placed.gate);
  return all;
}

std::size_t QuantumCircuit::depth() const {
  return nextColumn_.empty() ? 0
                             : *std::max_element(nextColumn_.begin(), nextColumn_.end());
}

std::pair<std::size_t, std::size_t> QuantumCircuit::gateCounts() const {
  std::size_t single = 0;
  std::size_t multi = 0;
  for (const auto& placed : placed_) {
    if (isStructural(placed.gate.kind)) continue;
    (placed.gate.span() > 1 ? multi : single) += 1;
  }
  return {single, multi};
}

void QuantumCircuit::requireQubit(Qubit qubit) const {
  if (qubit >= qubits_) throw QubitOutOfRange(qubit, qubits_);
}

QuantumCircuit& QuantumCircuit::apply(Gate gate) {
  auto involved = gate.qubits();
  for (Qubit qubit : involved) requireQubit(qubit);
  if (involved.empty()) {
    involved.resize(qubits_);
    for (Qubit q = 0; q < qubits_; ++q) involved[q] = q;
  }
  std::size_t column = 0;
  for (Qubit qubit : involved) column = std::max(column, nextColumn_[qubit]);
  for (Qubit qubit : involved) nextColumn_[qubit] = column + 1;
  const std::size_t row = *std::min_element(involved.begin(), involved.end());
  placed_.push_back(PlacedGate{std::move(gate), column, row});
  return *this;
}

#define HARMONIQ_SINGLE(method, kind) \
  QuantumCircuit& QuantumCircuit::method(Qubit q) { return apply(Gate(kind, {q})); }

HARMONIQ_SINGLE(i, gate::kI)
HARMONIQ_SINGLE(id, gate::kI)
HARMONIQ_SINGLE(x, gate::kX)
HARMONIQ_SINGLE(y, gate::kY)
HARMONIQ_SINGLE(z, gate::kZ)
HARMONIQ_SINGLE(h, gate::kH)
HARMONIQ_SINGLE(s, gate::kS)
HARMONIQ_SINGLE(sdg, gate::kSdg)
HARMONIQ_SINGLE(t, gate::kT)
HARMONIQ_SINGLE(tdg, gate::kTdg)
HARMONIQ_SINGLE(sx, gate::kSx)
HARMONIQ_SINGLE(sxdg, gate::kSxdg)
HARMONIQ_SINGLE(reset, gate::kReset)
#undef HARMONIQ_SINGLE

QuantumCircuit& QuantumCircuit::rx(Qubit q, double theta) {
  return apply(Gate(gate::kRx, {q}, {}, {theta}));
}
QuantumCircuit& QuantumCircuit::ry(Qubit q, double theta) {
  return apply(Gate(gate::kRy, {q}, {}, {theta}));
}
QuantumCircuit& QuantumCircuit::rz(Qubit q, double theta) {
  return apply(Gate(gate::kRz, {q}, {}, {theta}));
}
QuantumCircuit& QuantumCircuit::phase(Qubit q, double lambda) {
  return apply(Gate(gate::kP, {q}, {}, {lambda}));
}
QuantumCircuit& QuantumCircuit::p(Qubit q, double lambda) { return phase(q, lambda); }
QuantumCircuit& QuantumCircuit::u(Qubit q, double theta, double phi, double lambda) {
  return apply(Gate(gate::kU, {q}, {}, {theta, phi, lambda}));
}

QuantumCircuit& QuantumCircuit::hAll() {
  for (Qubit q = 0; q < qubits_; ++q) h(q);
  return *this;
}

QuantumCircuit& QuantumCircuit::cx(Qubit control, Qubit target) {
  return apply(Gate(gate::kCx, {target}, {control}));
}
QuantumCircuit& QuantumCircuit::cz(Qubit control, Qubit target) {
  return apply(Gate(gate::kZ, {target}, {control}));
}
QuantumCircuit& QuantumCircuit::cphase(Qubit control, Qubit target, double lambda) {
  return apply(Gate(gate::kP, {target}, {control}, {lambda}));
}
QuantumCircuit& QuantumCircuit::ccx(Qubit first, Qubit second, Qubit target) {
  return apply(Gate(gate::kCcx, {target}, {first, second}));
}
QuantumCircuit& QuantumCircuit::swap(Qubit a, Qubit b) {
  return apply(Gate(gate::kSwap, {a, b}));
}
QuantumCircuit& QuantumCircuit::rxx(Qubit a, Qubit b, double theta) {
  return apply(Gate(gate::kRxx, {a, b}, {}, {theta}));
}
QuantumCircuit& QuantumCircuit::rzz(Qubit a, Qubit b, double theta) {
  return apply(Gate(gate::kRzz, {a, b}, {}, {theta}));
}
QuantumCircuit& QuantumCircuit::cy(Qubit control, Qubit target) {
  return apply(Gate(gate::kY, {target}, {control}));
}
QuantumCircuit& QuantumCircuit::ch(Qubit control, Qubit target) {
  return apply(Gate(gate::kH, {target}, {control}));
}
QuantumCircuit& QuantumCircuit::csx(Qubit control, Qubit target) {
  return apply(Gate(gate::kSx, {target}, {control}));
}
QuantumCircuit& QuantumCircuit::crx(Qubit control, Qubit target, double theta) {
  return apply(Gate(gate::kRx, {target}, {control}, {theta}));
}
QuantumCircuit& QuantumCircuit::cry(Qubit control, Qubit target, double theta) {
  return apply(Gate(gate::kRy, {target}, {control}, {theta}));
}
QuantumCircuit& QuantumCircuit::crz(Qubit control, Qubit target, double theta) {
  return apply(Gate(gate::kRz, {target}, {control}, {theta}));
}
QuantumCircuit& QuantumCircuit::ryy(Qubit a, Qubit b, double theta) {
  return apply(Gate(gate::kRyy, {a, b}, {}, {theta}));
}
QuantumCircuit& QuantumCircuit::rzx(Qubit a, Qubit b, double theta) {
  return apply(Gate(gate::kRzx, {a, b}, {}, {theta}));
}
QuantumCircuit& QuantumCircuit::iswap(Qubit a, Qubit b) {
  return apply(Gate(gate::kIswap, {a, b}));
}
QuantumCircuit& QuantumCircuit::ecr(Qubit a, Qubit b) {
  return apply(Gate(gate::kEcr, {a, b}));
}
QuantumCircuit& QuantumCircuit::cp(Qubit control, Qubit target, double lambda) {
  return cphase(control, target, lambda);
}
QuantumCircuit& QuantumCircuit::ccz(Qubit first, Qubit second, Qubit target) {
  return apply(Gate(gate::kZ, {target}, {first, second}));
}
QuantumCircuit& QuantumCircuit::cswap(Qubit control, Qubit a, Qubit b) {
  return apply(Gate(gate::kSwap, {a, b}, {control}));
}
QuantumCircuit& QuantumCircuit::rccx(Qubit first, Qubit second, Qubit target) {
  return apply(Gate(gate::kRccx, {target}, {first, second}));
}
QuantumCircuit& QuantumCircuit::rc3x(Qubit first, Qubit second, Qubit third, Qubit target) {
  return apply(Gate(gate::kRc3x, {target}, {first, second, third}));
}
QuantumCircuit& QuantumCircuit::barrier() { return apply(Gate(gate::kBarrier, {})); }

QuantumCircuit& QuantumCircuit::controlled(const std::string& kind,
                                           std::vector<Qubit> controls, Qubit target,
                                           std::vector<double> angles) {
  return apply(Gate(kind, {target}, std::move(controls), std::move(angles)));
}

QuantumCircuit& QuantumCircuit::measure(Qubit qubit, std::optional<Clbit> into) {
  requireQubit(qubit);
  const Clbit clbit = into.value_or(qubit);
  clbits_ = std::max(clbits_, clbit + 1);
  measurements_.push_back(QubitMeasurement{{qubit}, {clbit}});
  return *this;
}

QuantumCircuit& QuantumCircuit::measureAll() {
  std::vector<Qubit> qubits(qubits_);
  for (Qubit q = 0; q < qubits_; ++q) qubits[q] = q;
  const std::vector<Clbit> clbits(qubits.begin(), qubits.end());
  clbits_ = std::max(clbits_, qubits_);
  measurements_.clear();
  measurements_.push_back(QubitMeasurement{std::move(qubits), clbits});
  return *this;
}

QuantumCircuit& QuantumCircuit::append(const QuantumCircuit& other,
                                       std::vector<Qubit> mapping) {
  if (mapping.empty()) {
    mapping.resize(other.qubits_);
    for (Qubit q = 0; q < other.qubits_; ++q) mapping[q] = q;
  }
  if (mapping.size() != other.qubits_) {
    throw WrongTargetCount("append", other.qubits_, mapping.size());
  }
  const auto remap = [&](const std::vector<Qubit>& qubits) {
    std::vector<Qubit> out;
    out.reserve(qubits.size());
    for (Qubit q : qubits) out.push_back(mapping[q]);
    return out;
  };
  for (const auto& placed : other.placed_) {
    apply(Gate(placed.gate.kind, remap(placed.gate.targets),
               remap(placed.gate.controls), placed.gate.angles));
  }
  return *this;
}

QuantumCircuit QuantumCircuit::clone() const { return *this; }

void QuantumCircuit::validate() const {
  if (placed_.empty()) throw EmptyCircuit();
  for (const auto& placed : placed_) {
    const Gate& g = placed.gate;
    const std::size_t targets = targetCount(g.kind);
    if (targets != 0 && g.targets.size() != targets) {
      throw WrongTargetCount(g.kind, targets, g.targets.size());
    }
    const std::size_t angles = angleCount(g.kind);
    if (g.angles.size() != angles) {
      throw WrongAngleCount(g.kind, angles, g.angles.size());
    }
    std::set<Qubit> seen;
    for (Qubit qubit : g.qubits()) {
      requireQubit(qubit);
      if (!seen.insert(qubit).second) throw RepeatedQubit(g.kind, qubit);
    }
  }
  for (const auto& measurement : measurements_) {
    for (Qubit qubit : measurement.qubits) requireQubit(qubit);
  }
}

namespace {

void writeSymbol(const std::string& text, std::vector<std::string>& row,
                 std::size_t start, std::size_t cell) {
  // El texto se centra en la celda, igual que en los otros lenguajes.
  std::vector<std::string> glyphs;
  for (std::size_t i = 0; i < text.size();) {
    std::size_t length = 1;
    const unsigned char ch = static_cast<unsigned char>(text[i]);
    if ((ch & 0xF8) == 0xF0) length = 4;
    else if ((ch & 0xF0) == 0xE0) length = 3;
    else if ((ch & 0xE0) == 0xC0) length = 2;
    glyphs.push_back(text.substr(i, length));
    i += length;
  }
  if (glyphs.size() > cell - 1) glyphs.resize(cell - 1);
  const std::size_t offset = glyphs.size() < cell ? (cell - glyphs.size()) / 2 : 0;
  for (std::size_t i = 0; i < glyphs.size(); ++i) {
    const std::size_t at = start + offset + i;
    if (at < row.size()) row[at] = glyphs[i];
  }
}

std::string symbolFor(const Gate& gate) {
  if (gate.kind == gate::kCx || gate.kind == gate::kCcx) return "X";
  if (gate.kind == gate::kSwap) return "x";
  if (gate.kind == gate::kI) return "I";
  std::string upper = gate.kind;
  std::transform(upper.begin(), upper.end(), upper.begin(),
                 [](unsigned char ch) { return std::toupper(ch); });
  return upper;
}

}  // namespace

std::string QuantumCircuit::diagram() const {
  const std::size_t columns = std::max<std::size_t>(depth(), 1);
  const std::size_t cell = 5;
  std::vector<std::vector<std::string>> rows(
      qubits_, std::vector<std::string>(columns * cell, "─"));

  for (const auto& placed : placed_) {
    const Gate& g = placed.gate;
    if (isStructural(g.kind) && g.kind != gate::kBarrier) continue;
    const std::size_t start = placed.column * cell;
    std::vector<Qubit> involved = g.qubits();
    if (involved.empty()) {
      involved.resize(qubits_);
      for (Qubit q = 0; q < qubits_; ++q) involved[q] = q;
    }
    if (g.kind == gate::kBarrier) {
      for (Qubit row : involved) rows[row][start + 2] = "┊";
      continue;
    }
    for (Qubit control : g.controls) writeSymbol("●", rows[control], start, cell);
    for (Qubit target : g.targets) writeSymbol(symbolFor(g), rows[target], start, cell);
    const Qubit low = *std::min_element(involved.begin(), involved.end());
    const Qubit high = *std::max_element(involved.begin(), involved.end());
    for (Qubit row = low + 1; row < high; ++row) {
      if (std::find(involved.begin(), involved.end(), row) == involved.end()) {
        rows[row][start + 2] = "│";
      }
    }
  }

  const std::size_t width = std::to_string(qubits_ == 0 ? 0 : qubits_ - 1).size();
  std::string out;
  for (Qubit q = 0; q < qubits_; ++q) {
    std::string label = std::to_string(q);
    label.append(width > label.size() ? width - label.size() : 0, ' ');
    out += "q" + label + " ├";
    for (const auto& glyph : rows[q]) out += glyph;
    out += "┤";
    if (q + 1 < qubits_ || hasMeasurements()) out.push_back('\n');
  }
  if (hasMeasurements()) {
    std::set<Qubit> measured;
    for (const auto& measurement : measurements_) {
      measured.insert(measurement.qubits.begin(), measurement.qubits.end());
    }
    out += "meas: ";
    bool first = true;
    for (Qubit qubit : measured) {
      if (!first) out.push_back(',');
      first = false;
      out += std::to_string(qubit);
    }
  }
  return out;
}

}  // namespace harmoniq
