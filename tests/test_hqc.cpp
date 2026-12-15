#include <limits>
#include "harmoniq/harmoniq.hpp"
#include "harness.hpp"

using namespace harmoniq;

namespace {

QuantumCircuit richCircuit() {
  QuantumCircuit c(3, 0, "Rico");
  c.h(0).cx(0, 1).ry(2, kPi / 3).u(0, 0.2, 0.4, 0.6);
  c.ccx(0, 1, 2).swap(0, 1).rzz(0, 1, 0.75).barrier().measureAll();
  return c;
}

void assertSameCircuit(const QuantumCircuit& back, const QuantumCircuit& original) {
  CHECK_EQ(back.qubitCount(), original.qubitCount());
  CHECK_EQ(back.clbitCount(), original.clbitCount());
  CHECK_EQ(back.name(), original.name());
  const auto actual = back.placedGates();
  const auto expected = original.placedGates();
  CHECK_EQ(actual.size(), expected.size());
  for (std::size_t i = 0; i < expected.size(); ++i) {
    CHECK_EQ(actual[i].gate.kind, expected[i].gate.kind);
    CHECK(actual[i].gate.targets == expected[i].gate.targets);
    CHECK(actual[i].gate.controls == expected[i].gate.controls);
    CHECK(actual[i].gate.angles == expected[i].gate.angles);
    CHECK_EQ(actual[i].column, expected[i].column);
    CHECK_EQ(actual[i].row, expected[i].row);
  }
  CHECK_EQ(back.measurements().size(), original.measurements().size());
  for (std::size_t i = 0; i < original.measurements().size(); ++i) {
    CHECK(back.measurements()[i].qubits == original.measurements()[i].qubits);
    CHECK(back.measurements()[i].classicalBits ==
          original.measurements()[i].classicalBits);
  }
}

/** Generador propio: la misma secuencia en cualquier máquina. */
double nextAngle(std::uint32_t& state) {
  state = state * 1103515245u + 12345u;
  return ((state % 2147483648u) / 2147483648.0 - 0.5) * 4 * kPi;
}

}  // namespace

TEST("HQC: notación de pi para múltiplos exactos") {
  CHECK_EQ(formatAngle(kPi), std::string("pi"));
  CHECK_EQ(formatAngle(-kPi), std::string("-pi"));
  CHECK_EQ(formatAngle(kPi / 2), std::string("pi/2"));
  CHECK_EQ(formatAngle(kPi / 3), std::string("pi/3"));
  CHECK_EQ(formatAngle(kPi / 4), std::string("pi/4"));
  CHECK_EQ(formatAngle((3 * kPi) / 4), std::string("3*pi/4"));
  CHECK_EQ(formatAngle(0.0), std::string("0"));
}

TEST("HQC: los ángulos de pi vuelven exactos") {
  for (int denominator : {1, 2, 3, 4, 6, 8, 12, 16}) {
    for (int numerator = -8; numerator <= 8; ++numerator) {
      if (numerator == 0) continue;
      const double value = (numerator * kPi) / denominator;
      CHECK(parseAngle(formatAngle(value)) == value);
    }
  }
}

TEST("HQC: cualquier doble vuelve exacto") {
  std::vector<double> values = {0.1, 1.0 / 3, 2.718281828459045, 1e-300, 1e300,
                                5e-324, 2.2250738585072014e-308,
                                1270087915027275.2, 123456789.123456789};
  std::uint32_t state = 20261214;
  for (int i = 0; i < 500; ++i) values.push_back(nextAngle(state));
  for (double value : values) {
    CHECK(parseAngle(formatAngle(value)) == value);
  }
}

TEST("HQC: el ángulo del circuito sobrevive bit a bit") {
  std::uint32_t state = 7;
  for (int i = 0; i < 200; ++i) {
    const double angle = nextAngle(state);
    QuantumCircuit c(1);
    c.ry(0, angle).measureAll();
    const auto back = fromHqc(toHqc(c)).circuit;
    CHECK(back.placedGates()[0].gate.angles[0] == angle);
  }
}

TEST("HQC: rechaza ángulos inválidos") {
  CHECK_THROWS(parseAngle("tau"), HqcError);
  CHECK_THROWS(parseAngle("pi/0"), HqcError);
  CHECK_THROWS(parseAngle(""), HqcError);
  CHECK_THROWS(parseAngle("1.2.3"), HqcError);
}

TEST("HQC: rechaza lo que el formato no puede representar") {
  CHECK_THROWS(formatAngle(std::numeric_limits<double>::infinity()), HqcError);
  CHECK_THROWS(formatAngle(std::numeric_limits<double>::quiet_NaN()), HqcError);
}

TEST("HQC: cabecera y circuito") {
  const std::string text = toHqc(QuantumCircuit::bell());
  CHECK(text.rfind("harmoniq 1\n", 0) == 0);
  CHECK(text.find("circuit \"Bell\" qubits 2 clbits 2") != std::string::npos);
  CHECK(text.back() == '\n');
}

TEST("HQC: round-trip de texto es exacto") {
  const auto original = richCircuit();
  const std::string text = toHqc(original);
  const auto back = fromHqc(text).circuit;
  assertSameCircuit(back, original);
  CHECK_EQ(toHqc(back), text);
}

TEST("HQC: conserva la rejilla") {
  const auto original = QuantumCircuit::ghz(4);
  const auto back = fromHqc(toHqc(original)).circuit;
  for (std::size_t i = 0; i < original.placedGates().size(); ++i) {
    CHECK_EQ(back.placedGates()[i].column, original.placedGates()[i].column);
    CHECK_EQ(back.placedGates()[i].row, original.placedGates()[i].row);
  }
  CHECK_EQ(back.depth(), original.depth());
}

TEST("HQC: el circuito leído se ejecuta igual") {
  const auto original = QuantumCircuit::ghz(3);
  const auto back = fromHqc(toHqc(original)).circuit;
  const auto a = LocalSimulator(5).run(original, 1024);
  const auto b = LocalSimulator(5).run(back, 1024);
  CHECK(a.counts.values() == b.counts.values());
}

TEST("HQC: el circuito leído se puede extender") {
  auto back = fromHqc(toHqc(QuantumCircuit::bell())).circuit;
  const std::size_t previous = back.depth();
  back.x(0);
  CHECK_EQ(back.placedGates().back().column, previous);
  CHECK_EQ(back.depth(), previous + 1);
}

TEST("HQC: run y noise sobreviven") {
  RunOptions options;
  options.shots = 512;
  options.basis = "X";
  options.service = "Curiosity";
  options.seed = 11;
  const NoiseModel noise(0, 0.01, 0.002, 0, 0);
  const auto document = fromHqc(toHqc(richCircuit(), options, noise));
  CHECK(document.run.has_value());
  CHECK_EQ(document.run->shots, 512u);
  CHECK_EQ(document.run->basis, std::string("X"));
  CHECK_EQ(*document.run->service, std::string("Curiosity"));
  CHECK_EQ(*document.run->seed, 11);
  CHECK(document.noise->depolarizingTwo() == 0.01);
  CHECK(document.noise->dephasing() == 0.002);
  CHECK(document.noise->depolarizingSingle() == 0);
}

TEST("HQC: meta sobrevive") {
  const auto document = fromHqc(toHqc(richCircuit(), std::nullopt, std::nullopt,
                                      {{"author", "Antonio"}}));
  CHECK_EQ(document.meta.size(), 1u);
  CHECK_EQ(document.meta.at("author"), std::string("Antonio"));
}

TEST("HQC: sin run ni noise no los inventa") {
  const auto document = fromHqc(toHqc(QuantumCircuit::bell()));
  CHECK(!document.run.has_value());
  CHECK(!document.noise.has_value());
  CHECK(document.meta.empty());
}

TEST("HQC: la posición es opcional al leer") {
  const auto circuit = fromHqc("harmoniq 1\ncircuit qubits 2\nh q0\ncx q0 -> q1\n").circuit;
  CHECK_EQ(circuit.placedGates()[0].column, 0u);
  CHECK_EQ(circuit.placedGates()[1].column, 1u);
}

TEST("HQC: ignora comentarios y líneas vacías") {
  const std::string text =
      "harmoniq 1  # cabecera\n\ncircuit qubits 2\n\nh q0  # primera\n"
      "# toda la línea\ncx q0 -> q1\n";
  CHECK_EQ(fromHqc(text).circuit.placedGates().size(), 2u);
}

TEST("HQC: el numeral dentro de comillas no es comentario") {
  const auto circuit = fromHqc("harmoniq 1\ncircuit \"a # b\" qubits 1\nh q0\n").circuit;
  CHECK_EQ(circuit.name(), std::string("a # b"));
}

TEST("HQC: cubre el vocabulario que QASM rechaza") {
  QuantumCircuit c(2);
  c.apply(Gate(gate::kPhaseDisk, {0}));
  c.apply(Gate(gate::kCmult, {0, 1}));
  const auto back = fromHqc(toHqc(c)).circuit;
  CHECK_EQ(back.placedGates()[0].gate.kind, std::string(gate::kPhaseDisk));
  CHECK_EQ(back.placedGates()[1].gate.kind, std::string(gate::kCmult));
  CHECK_THROWS(toOpenQASM(c), UnsupportedInQASM);
}

TEST("HQC: exige la cabecera") {
  CHECK_THROWS(fromHqc("circuit qubits 2\nh q0\n"), HqcError);
}

TEST("HQC: rechaza otra versión") {
  CHECK_THROWS(fromHqc("harmoniq 2\ncircuit qubits 2\n"), HqcError);
}

TEST("HQC: el error trae línea") {
  try {
    fromHqc("harmoniq 1\ncircuit qubits 2\nh q0\nnoexiste q0\n");
    CHECK(false);
  } catch (const HqcError& error) {
    CHECK_EQ(error.line(), 4u);
    CHECK(std::string(error.what()).find("noexiste") != std::string::npos);
  }
}

TEST("HQC: rechaza clave desconocida") {
  try {
    fromHqc("harmoniq 1\ncircuit qubits 1\nrun shots=8 turbo=1\n");
    CHECK(false);
  } catch (const HqcError& error) {
    CHECK(std::string(error.what()).find("turbo") != std::string::npos);
  }
}

TEST("HQC: rechaza medición descuadrada") {
  CHECK_THROWS(fromHqc("harmoniq 1\ncircuit qubits 2\nmeasure q0 q1 -> c0\n"), HqcError);
}

TEST("HQC: rechaza ángulos faltantes") {
  CHECK_THROWS(fromHqc("harmoniq 1\ncircuit qubits 1\nry q0\n"), HqcError);
}

TEST("HQC: rechaza archivo vacío") {
  CHECK_THROWS(fromHqc("\n\n# nada\n"), HqcError);
}

TEST("HQC: rechaza circuito sin cúbits") {
  CHECK_THROWS(fromHqc("harmoniq 1\ncircuit clbits 2\nh q0\n"), HqcError);
}

TEST("HQC: rechaza registro mal escrito") {
  CHECK_THROWS(fromHqc("harmoniq 1\ncircuit qubits 2\nh 0\n"), HqcError);
}

TEST("HQC: nunca devuelve un circuito a medias") {
  CHECK_THROWS(fromHqc("harmoniq 1\ncircuit qubits 2\nh q0\ncx q0 -> q1\nmal q0\n"),
               HqcError);
}

TEST("HQC: round-trip de JSON es exacto") {
  const auto original = richCircuit();
  const std::string text = toHqcJson(original);
  const auto back = fromHqcJson(text).circuit;
  assertSameCircuit(back, original);
  CHECK_EQ(toHqcJson(back), text);
}

TEST("HQC: el JSON usa camelCase y versión") {
  const Json document = Json::parse(toHqcJson(QuantumCircuit::bell()));
  CHECK_EQ(document["harmoniq"].asInt(), 1);
  CHECK_EQ(document["circuit"]["qubits"].asInt(), 2);
  CHECK_EQ(document["circuit"]["clbits"].asInt(), 2);
  CHECK_EQ(document["circuit"]["gates"][1]["kind"].asString(), std::string("cx"));
  CHECK_EQ(document["circuit"]["gates"][1]["controls"][0].asInt(), 0);
  CHECK_EQ(document["circuit"]["measurements"][0]["clbits"][1].asInt(), 1);
}

TEST("HQC: el JSON omite lo vacío") {
  QuantumCircuit c(1);
  c.h(0);
  const Json document = Json::parse(toHqcJson(c));
  CHECK(!document["circuit"]["gates"][0].contains("controls"));
  CHECK(!document["circuit"]["gates"][0].contains("angles"));
  CHECK(!document["circuit"].contains("measurements"));
  CHECK(!document.contains("run"));
  CHECK(!document.contains("noise"));
}

TEST("HQC: las dos superficies dan el mismo circuito") {
  const auto original = richCircuit();
  assertSameCircuit(fromHqcJson(toHqcJson(original)).circuit,
                    fromHqc(toHqc(original)).circuit);
}

TEST("HQC: el JSON rechaza versión ajena") {
  CHECK_THROWS(fromHqcJson(R"({"harmoniq": 2, "circuit": {"qubits": 1, "gates": []}})"),
               HqcError);
}

TEST("HQC: el JSON rechaza documento roto") {
  CHECK_THROWS(fromHqcJson("{no es json"), HqcError);
  CHECK_THROWS(fromHqcJson(R"({"harmoniq": 1})"), HqcError);
}

TEST("HQC: el JSON rechaza compuerta desconocida") {
  CHECK_THROWS(fromHqcJson(
                   R"({"harmoniq": 1, "circuit": {"qubits": 1, "gates": [{"kind": "turbo", "targets": [0]}]}})"),
               HqcError);
}

// Regresión: el lector confundía "clbits ausente" con "clbits 0".
TEST("HQC: clbits cero es cero y ausente vale qubits") {
  for (std::size_t clbits : {std::size_t{0}, std::size_t{1}, std::size_t{3}}) {
    QuantumCircuit circuit(3, clbits, "T");
    circuit.x(0);
    const std::string text = toHqc(circuit);
    CHECK_EQ(fromHqc(text).circuit.clbitCount(), clbits);
    CHECK_EQ(toHqc(fromHqc(text).circuit), text);
    const std::string data = toHqcJson(circuit);
    CHECK_EQ(fromHqcJson(data).circuit.clbitCount(), clbits);
    CHECK_EQ(toHqcJson(fromHqcJson(data).circuit), data);
  }
  CHECK_EQ(fromHqc("harmoniq 1\ncircuit qubits 3\n\nx       q0 @0,0\n").circuit.clbitCount(),
           std::size_t{3});
  CHECK_EQ(QuantumCircuit(3).clbitCount(), std::size_t{3});
}
