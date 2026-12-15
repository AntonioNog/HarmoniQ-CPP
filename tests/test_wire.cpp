#include "harmoniq/harmoniq.hpp"
#include "harness.hpp"

using namespace harmoniq;

namespace {
QuantumCircuit roundTrip(const QuantumCircuit& circuit) {
  Json body = circuitCreateBody(circuit, circuit.name().empty() ? "x" : circuit.name());
  body["id"] = Json("circuito-1");
  return circuitFromStored(Json::parse(body.dump()));
}
}  // namespace

TEST("contrato: usa camelCase") {
  RunOptions options;
  options.shots = 2048;
  const Json body = simulationBody(QuantumCircuit::bell(), options);
  CHECK_EQ(body["numQubits"].asInt(), 2);
  CHECK_EQ(body["shots"].asInt(), 2048);
  CHECK_EQ(body["basis"].asString(), std::string("Z"));
  CHECK_EQ(body["simulationMethod"].asString(), std::string("auto"));
  CHECK_EQ(body["priority"].asString(), std::string("normal"));
  CHECK(body["gates"].isArray());
  CHECK(body["measurements"].isArray());
}

TEST("contrato: los nombres de compuerta coinciden") {
  const Json body = simulationBody(QuantumCircuit::bell(), RunOptions());
  const auto& gates = body["gates"].items();
  CHECK_EQ(gates[0]["name"].asString(), std::string("h"));
  CHECK_EQ(gates[0]["targets"][0].asInt(), 0);
  CHECK(!gates[0].contains("controls"));
  CHECK_EQ(gates[1]["name"].asString(), std::string("cx"));
  CHECK_EQ(gates[1]["targets"][0].asInt(), 1);
  CHECK_EQ(gates[1]["controls"][0].asInt(), 0);
}

TEST("contrato: el ángulo viaja") {
  QuantumCircuit c(1);
  c.ry(0, 1.25).measureAll();
  const Json body = simulationBody(c, RunOptions());
  CHECK_EQ(body["gates"][0]["name"].asString(), std::string("ry"));
  CHECK_NEAR(body["gates"][0]["angle"].asNumber(), 1.25, 1e-12);
}

TEST("contrato: los tres ángulos de u viajan en params") {
  QuantumCircuit c(1);
  c.u(0, 0.2, 0.4, 0.6).measureAll();
  const Json body = simulationBody(c, RunOptions());
  CHECK_EQ(body["gates"][0]["params"].items().size(), 3u);
  CHECK_NEAR(body["gates"][0]["params"][2].asNumber(), 0.6, 1e-12);
}

TEST("contrato: el servicio viaja como servicio") {
  RunOptions options;
  options.shots = 10;
  options.service = service::kCuriosity;
  const Json body = simulationBody(QuantumCircuit::bell(), options);
  CHECK_EQ(body["servicio"].asString(), std::string("Curiosity"));
}

TEST("contrato: forma de las mediciones") {
  const Json body = simulationBody(QuantumCircuit::bell(), RunOptions());
  const Json& measurement = body["measurements"][0];
  CHECK_EQ(measurement["qubits"].items().size(), 2u);
  CHECK_EQ(measurement["classicalBits"][1].asInt(), 1);
}

TEST("contrato: el ruido nunca llega al servidor") {
  RunOptions options;
  options.noise = NoiseModel(0, 0, 0.1, 0, 0);
  const Json body = simulationBody(QuantumCircuit::bell(), options);
  CHECK(!body.contains("noise"));
  CHECK(!body.contains("dephasing"));
}

TEST("viaje redondo: usa snake_case") {
  const Json body = circuitCreateBody(QuantumCircuit::bell(), "Bell");
  CHECK_EQ(body["num_qubits"].asInt(), 2);
  CHECK_EQ(body["num_classical_bits"].asInt(), 2);
  CHECK(body["is_private"].asBool());
}

TEST("viaje redondo: las mediciones sí se guardan") {
  const Json body = circuitCreateBody(QuantumCircuit::bell(), "Bell");
  std::size_t measures = 0;
  for (const auto& entry : body["gates"].items()) {
    if (entry["type"].asString() == gate::kMeasure) ++measures;
  }
  CHECK_EQ(measures, 2u);
}

TEST("viaje redondo: las compuertas sobreviven") {
  QuantumCircuit original(3, 0, "Rico");
  original.h(0).rx(1, 0.37).cx(0, 1).u(2, 0.2, 0.4, 0.6).ccx(0, 1, 2).measureAll();
  const QuantumCircuit back = roundTrip(original);
  const auto expected = original.gates();
  const auto actual = back.gates();
  CHECK_EQ(actual.size(), expected.size());
  for (std::size_t i = 0; i < expected.size(); ++i) {
    CHECK_EQ(actual[i].kind, expected[i].kind);
    CHECK(actual[i].targets == expected[i].targets);
    CHECK(actual[i].controls == expected[i].controls);
    CHECK_EQ(actual[i].angles.size(), expected[i].angles.size());
    for (std::size_t j = 0; j < expected[i].angles.size(); ++j) {
      CHECK_NEAR(actual[i].angles[j], expected[i].angles[j], 1e-12);
    }
  }
}

TEST("viaje redondo: conserva la rejilla") {
  const QuantumCircuit original = QuantumCircuit::ghz(3);
  const QuantumCircuit back = roundTrip(original);
  CHECK_EQ(back.placedGates().size(), original.placedGates().size());
  for (std::size_t i = 0; i < original.placedGates().size(); ++i) {
    CHECK_EQ(back.placedGates()[i].column, original.placedGates()[i].column);
    CHECK_EQ(back.placedGates()[i].row, original.placedGates()[i].row);
  }
  CHECK_EQ(back.depth(), original.depth());
}

TEST("viaje redondo: las mediciones sobreviven") {
  const QuantumCircuit back = roundTrip(QuantumCircuit::bell());
  CHECK(back.hasMeasurements());
  CHECK_EQ(back.measurements()[0].qubits.size(), 2u);
  CHECK_EQ(back.measurements()[0].qubits[1], 1u);
}

TEST("viaje redondo: el circuito recuperado se ejecuta") {
  const QuantumCircuit back = roundTrip(QuantumCircuit::ghz(3));
  const auto run = LocalSimulator(5).run(back, 1024);
  const double correlated =
      run.counts.probability("000") + run.counts.probability("111");
  CHECK_NEAR(correlated, 1.0, 1e-12);
}

TEST("viaje redondo: el circuito recuperado se puede extender") {
  QuantumCircuit back = roundTrip(QuantumCircuit::bell());
  const std::size_t previous = back.depth();
  back.x(0);
  CHECK_EQ(back.placedGates().back().column, previous);
  CHECK_EQ(back.depth(), previous + 1);
}

TEST("viaje redondo: sin compuertas lanza") {
  Json payload;
  payload["id"] = Json("x");
  payload["num_qubits"] = Json(2);
  CHECK_THROWS(circuitFromStored(payload), MissingCircuitData);
}

TEST("viaje redondo: tolera compuertas sin controles ni parámetros") {
  const Json payload = Json::parse(R"({
    "id": "x", "num_qubits": 2, "num_classical_bits": 2,
    "gates": [{"type": "h", "column": 0, "row": 0, "qubits": {"targets": [0]}}]
  })");
  const QuantumCircuit circuit = circuitFromStored(payload);
  CHECK_EQ(circuit.gates()[0].kind, std::string(gate::kH));
  CHECK(circuit.gates()[0].controls.empty());
}
