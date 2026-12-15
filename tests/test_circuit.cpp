#include "harmoniq/harmoniq.hpp"
#include "harness.hpp"

using namespace harmoniq;

TEST("circuito: estructura de Bell") {
  const auto bell = QuantumCircuit::bell();
  CHECK_EQ(bell.qubitCount(), 2u);
  const auto gates = bell.gates();
  CHECK_EQ(gates.size(), 2u);
  CHECK_EQ(gates[0].kind, std::string(gate::kH));
  CHECK_EQ(gates[1].kind, std::string(gate::kCx));
  CHECK_EQ(gates[1].controls[0], 0u);
  CHECK(bell.hasMeasurements());
}

TEST("circuito: empaqueta columnas") {
  QuantumCircuit c(2);
  c.h(0).h(1).cx(0, 1);
  const auto& placed = c.placedGates();
  CHECK_EQ(placed[0].column, 0u);
  CHECK_EQ(placed[1].column, 0u);
  CHECK_EQ(placed[2].column, 1u);
  CHECK_EQ(c.depth(), 2u);
}

TEST("circuito: cuenta compuertas") {
  const auto [single, multi] = QuantumCircuit::ghz(3).gateCounts();
  CHECK_EQ(single, 1u);
  CHECK_EQ(multi, 2u);
}

TEST("circuito: measure amplía los bits clásicos") {
  QuantumCircuit c(1, 1);
  c.measure(0, 4);
  CHECK_EQ(c.clbitCount(), 5u);
}

TEST("circuito: validate rechaza ángulos faltantes") {
  QuantumCircuit c(1);
  c.apply(Gate(gate::kRx, {0}));
  CHECK_THROWS(c.validate(), WrongAngleCount);
}

TEST("circuito: validate rechaza cúbits repetidos") {
  QuantumCircuit c(2);
  c.apply(Gate(gate::kCx, {0}, {0}));
  CHECK_THROWS(c.validate(), RepeatedQubit);
}

TEST("circuito: acepta circuitos válidos") {
  QuantumCircuit::bell().validate();
  QuantumCircuit::qft(4).validate();
  QuantumCircuit::ghz(5).validate();
}

TEST("circuito: append remapea cúbits") {
  QuantumCircuit host(4);
  host.append(QuantumCircuit::bell(), {2, 3});
  const auto gates = host.gates();
  CHECK_EQ(gates[0].targets[0], 2u);
  CHECK_EQ(gates[1].controls[0], 2u);
  CHECK_EQ(gates[1].targets[0], 3u);
}

TEST("circuito: forma de la QFT") {
  const auto qft = QuantumCircuit::qft(3, false);
  std::size_t hadamards = 0;
  std::size_t phases = 0;
  for (const auto& g : qft.gates()) {
    if (g.kind == gate::kH) ++hadamards;
    if (g.kind == gate::kP) ++phases;
  }
  CHECK_EQ(hadamards, 3u);
  CHECK_EQ(phases, 3u);
}

TEST("circuito: dibuja el diagrama") {
  const std::string diagram = QuantumCircuit::bell().diagram();
  CHECK(diagram.find("H") != std::string::npos);
  CHECK(diagram.find("●") != std::string::npos);
  CHECK(diagram.find("q0") != std::string::npos);
  CHECK(diagram.find("meas: 0,1") != std::string::npos);
}

TEST("circuito: rechaza cúbits fuera de rango") {
  QuantumCircuit c(2);
  CHECK_THROWS(c.h(5), QubitOutOfRange);
}

TEST("circuito: clone no comparte estado") {
  QuantumCircuit original(2);
  original.h(0);
  QuantumCircuit copy = original.clone();
  copy.x(1);
  CHECK_EQ(original.gates().size(), 1u);
  CHECK_EQ(copy.gates().size(), 2u);
}

TEST("qasm: exporta Bell") {
  const std::string qasm = toOpenQASM(QuantumCircuit::bell());
  CHECK(qasm.rfind("OPENQASM 2.0;", 0) == 0);
  CHECK(qasm.find("qreg q[2];") != std::string::npos);
  CHECK(qasm.find("cx q[0],q[1];") != std::string::npos);
  CHECK(qasm.find("measure q[1] -> c[1];") != std::string::npos);
}

TEST("qasm: usa notación de pi") {
  QuantumCircuit c(1);
  c.rx(0, kPi / 2);
  CHECK(toOpenQASM(c).find("rx(pi/2) q[0];") != std::string::npos);
}

TEST("qasm: z controlada se vuelve cz") {
  QuantumCircuit c(2);
  c.cz(0, 1);
  CHECK(toOpenQASM(c).find("cz q[0],q[1];") != std::string::npos);
}

TEST("qasm: lanza en compuertas sin equivalente") {
  QuantumCircuit c(1);
  c.apply(Gate(gate::kPhaseDisk, {0}));
  CHECK_THROWS(toOpenQASM(c), UnsupportedInQASM);
}

TEST("conteos: totales y probabilidades") {
  const Counts bell({{"00", 512}, {"11", 512}});
  CHECK_EQ(bell.total(), 1024u);
  CHECK_NEAR(bell.probability("00"), 0.5, 1e-12);
  CHECK_NEAR(bell.probability("01"), 0.0, 1e-12);
}

TEST("conteos: más probable y ranking") {
  const Counts counts({{"00", 10}, {"11", 90}});
  CHECK_EQ(*counts.mostLikely(), std::string("11"));
  CHECK_NEAR(counts.ranked()[0].probability, 0.9, 1e-12);
}

TEST("conteos: acceso a bits") {
  const Counts bell({{"00", 512}, {"11", 512}});
  CHECK_EQ(*bell.bit(0, "01"), 0);
  CHECK_EQ(*bell.bit(1, "01"), 1);
  CHECK(!bell.bit(5, "01").has_value());
}

TEST("conteos: marginal") {
  const Counts counts({{"000", 50}, {"011", 30}, {"101", 20}});
  const Counts marginal = counts.marginal({0});
  CHECK_EQ(marginal.count("0"), 80u);
  CHECK_EQ(marginal.count("1"), 20u);
}

TEST("conteos: valor esperado de Z") {
  const Counts counts({{"00", 80}, {"10", 20}});
  CHECK_NEAR(counts.expectationZ(0), 0.6, 1e-12);
  CHECK_NEAR(counts.expectationZ(1), 1.0, 1e-12);
}

TEST("conteos: paridad") {
  CHECK_NEAR(Counts({{"00", 512}, {"11", 512}}).parity(), 1.0, 1e-12);
  CHECK_NEAR(Counts({{"01", 100}}).parity(), -1.0, 1e-12);
}

TEST("conteos: entropía") {
  CHECK_NEAR(Counts({{"00", 512}, {"11", 512}}).entropy(), 1.0, 1e-12);
  CHECK_NEAR(Counts({{"00", 1000}}).entropy(), 0.0, 1e-12);
}

TEST("conteos: vacío es seguro") {
  const Counts empty;
  CHECK_EQ(empty.total(), 0u);
  CHECK(!empty.mostLikely().has_value());
  CHECK_NEAR(empty.entropy(), 0.0, 1e-12);
  CHECK_NEAR(empty.parity(), 0.0, 1e-12);
}

TEST("json: ida y vuelta") {
  const std::string text = R"({"a":[1,2,{"b":"x\n"}],"c":true,"d":null})";
  const Json parsed = Json::parse(text);
  CHECK_EQ(parsed["a"].items().size(), 3u);
  CHECK_EQ(parsed["a"][2]["b"].asString(), std::string("x\n"));
  CHECK(parsed["c"].asBool());
  CHECK(parsed["d"].isNull());
  CHECK_EQ(Json::parse(parsed.dump()).dump(), parsed.dump());
}

TEST("json: rechaza texto inválido") {
  CHECK_THROWS(Json::parse("{\"a\":}"), std::runtime_error);
  CHECK_THROWS(Json::parse("[1,2"), std::runtime_error);
}

TEST("json: escapa unicode") {
  const Json parsed = Json::parse(R"({"k":"éñ"})");
  CHECK_EQ(parsed["k"].asString(), std::string("éñ"));
}

TEST("json: id numérico o de texto") {
  CHECK_EQ(Json::parse(R"({"id":4821})")["id"].asLoose(), std::string("4821"));
  CHECK_EQ(Json::parse(R"({"id":"4821"})")["id"].asLoose(), std::string("4821"));
}
