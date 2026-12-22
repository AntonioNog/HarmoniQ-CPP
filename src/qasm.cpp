#include "harmoniq/qasm.hpp"

#include <cmath>
#include <cstdio>
#include <map>

#include "harmoniq/errors.hpp"
#include "harmoniq/expansion.hpp"

namespace harmoniq {
namespace {

/** Ángulos en notación de pi, para que el archivo se lea bien. */
std::string formatAngle(double value) {
  if (value == 0) return "0";
  const double ratio = value / kPi;
  for (int denominator : {1, 2, 4, 8, 16}) {
    const double scaled = ratio * denominator;
    if (std::fabs(std::round(scaled) - scaled) < 1e-9) {
      const long numerator = std::lround(scaled);
      if (numerator == 0) return "0";
      std::string head;
      if (numerator == 1) head = "pi";
      else if (numerator == -1) head = "-pi";
      else head = std::to_string(numerator) + "*pi";
      return denominator == 1 ? head : head + "/" + std::to_string(denominator);
    }
  }
  char buffer[32];
  std::snprintf(buffer, sizeof(buffer), "%.10g", value);
  return buffer;
}

std::string reference(const std::string& qreg, Qubit qubit) {
  return qreg + "[" + std::to_string(qubit) + "]";
}

std::string joined(const std::string& qreg, const std::vector<Qubit>& qubits) {
  std::string out;
  for (std::size_t i = 0; i < qubits.size(); ++i) {
    if (i) out.push_back(',');
    out += reference(qreg, qubits[i]);
  }
  return out;
}

std::string arguments(const std::vector<double>& angles) {
  if (angles.empty()) return {};
  std::string out = "(";
  for (std::size_t i = 0; i < angles.size(); ++i) {
    if (i) out.push_back(',');
    out += formatAngle(angles[i]);
  }
  return out + ")";
}

std::string line(const Gate& g, const std::string& qreg) {
  if (g.kind == gate::kBarrier) {
    return g.targets.empty() ? "barrier " + qreg + ";"
                             : "barrier " + joined(qreg, g.targets) + ";";
  }
  if (g.kind == gate::kReset && !g.targets.empty()) {
    return "reset " + reference(qreg, g.targets[0]) + ";";
  }
  if (isStructural(g.kind)) throw UnsupportedInQASM(g.kind);

  const std::string targets = joined(qreg, g.targets);

  if (g.controls.empty()) {
    return g.kind + arguments(g.angles) + " " + targets + ";";
  }
  if (g.controls.size() == 1) {
    const std::string control = reference(qreg, g.controls[0]);
    static const std::map<std::string, std::string> simple = {
        {gate::kX, "cx"}, {gate::kCx, "cx"}, {gate::kZ, "cz"},
        {gate::kY, "cy"}, {gate::kH, "ch"},
    };
    const auto found = simple.find(g.kind);
    if (found != simple.end()) return found->second + " " + control + "," + targets + ";";
    if (g.kind == gate::kP) {
      return "cu1" + arguments(g.angles) + " " + control + "," + targets + ";";
    }
    if (g.kind == gate::kRz) {
      return "crz" + arguments(g.angles) + " " + control + "," + targets + ";";
    }
    throw UnsupportedInQASM(g.kind);
  }
  if (g.controls.size() == 2 && (g.kind == gate::kX || g.kind == gate::kCcx)) {
    return "ccx " + joined(qreg, g.controls) + "," + targets + ";";
  }
  throw UnsupportedInQASM(g.kind);
}

void appendLines(std::vector<std::string>& lines, const Gate& g, const std::string& qreg) {
  const auto parts = expandForQASM(g);
  if (parts.size() == 1) {
    lines.push_back(line(g, qreg));
    return;
  }
  for (const auto& part : parts) appendLines(lines, part, qreg);
}

}  // namespace

std::string toOpenQASM(const QuantumCircuit& circuit, const std::string& qreg,
                       const std::string& creg) {
  std::vector<std::string> lines = {"OPENQASM 2.0;", "include \"qelib1.inc\";",
                                    "qreg " + qreg + "[" +
                                        std::to_string(circuit.qubitCount()) + "];"};
  if (circuit.clbitCount() > 0) {
    lines.push_back("creg " + creg + "[" + std::to_string(circuit.clbitCount()) + "];");
  }
  for (const auto& placed : circuit.placedGates()) appendLines(lines, placed.gate, qreg);
  for (const auto& measurement : circuit.measurements()) {
    for (std::size_t i = 0; i < measurement.qubits.size(); ++i) {
      lines.push_back("measure " + reference(qreg, measurement.qubits[i]) + " -> " +
                      reference(creg, measurement.classicalBits[i]) + ";");
    }
  }
  std::string out;
  for (const auto& text : lines) out += text + "\n";
  return out;
}

}  // namespace harmoniq
