#include "harmoniq/harmoniq.hpp"
#include "harness.hpp"

using namespace harmoniq;

namespace {
const LocalSimulator& sim() {
  static const LocalSimulator instance(20261214);
  return instance;
}
QuantumCircuit oneQubit() { return QuantumCircuit(1); }
}  // namespace

TEST("simulador: estado inicial es |0…0>") {
  const auto state = sim().statevector(QuantumCircuit(2).i(0));
  CHECK_NEAR(state.probability("00"), 1.0, 1e-12);
  CHECK_NEAR(state.norm(), 1.0, 1e-12);
}

TEST("simulador: X voltea a |1>") {
  CHECK_NEAR(sim().statevector(oneQubit().x(0)).probability("1"), 1.0, 1e-12);
}

TEST("simulador: el cúbit 0 es el carácter de más a la izquierda") {
  CHECK_NEAR(sim().statevector(QuantumCircuit(3).x(0)).probability("100"), 1.0, 1e-12);
}

TEST("simulador: vector de estado de Bell") {
  const auto state = sim().statevector(QuantumCircuit::bell());
  CHECK_NEAR(state.probability("00"), 0.5, 1e-12);
  CHECK_NEAR(state.probability("11"), 0.5, 1e-12);
  CHECK_NEAR(state.probability("01"), 0.0, 1e-12);
}

TEST("simulador: el entrelazamiento encoge el vector de Bloch") {
  const auto state = sim().statevector(QuantumCircuit::bell());
  for (Qubit q : {0u, 1u}) {
    const auto bloch = state.bloch(q);
    CHECK_NEAR(std::sqrt(bloch.x * bloch.x + bloch.y * bloch.y + bloch.z * bloch.z), 0.0,
               1e-12);
  }
}

TEST("simulador: Bloch de estados puros") {
  CHECK_NEAR(sim().statevector(oneQubit().i(0)).bloch(0).z, 1.0, 1e-12);
  CHECK_NEAR(sim().statevector(oneQubit().h(0)).bloch(0).x, 1.0, 1e-12);
  CHECK_NEAR(sim().statevector(oneQubit().h(0).s(0)).bloch(0).y, 1.0, 1e-12);
}

TEST("simulador: RX(pi) equivale a X") {
  CHECK_NEAR(sim().statevector(oneQubit().rx(0, kPi)).probability("1"), 1.0, 1e-12);
}

TEST("simulador: RY sigue sin²(θ/2)") {
  for (int step = 0; step <= 8; ++step) {
    const double theta = (step / 8.0) * kPi;
    const auto state = sim().statevector(oneQubit().ry(0, theta));
    CHECK_NEAR(state.probability("1"), std::pow(std::sin(theta / 2), 2), 1e-12);
  }
}

TEST("simulador: RZ solo cambia la fase") {
  CHECK_NEAR(sim().statevector(oneQubit().h(0).rz(0, 1.234)).probability("0"), 0.5, 1e-12);
}

TEST("simulador: tabla de verdad de Toffoli") {
  CHECK_NEAR(sim().statevector(QuantumCircuit(3).x(0).x(1).ccx(0, 1, 2)).probability("111"),
             1.0, 1e-12);
  CHECK_NEAR(sim().statevector(QuantumCircuit(3).x(0).ccx(0, 1, 2)).probability("100"), 1.0,
             1e-12);
}

TEST("simulador: swap") {
  CHECK_NEAR(sim().statevector(QuantumCircuit(2).x(0).swap(0, 1)).probability("01"), 1.0,
             1e-12);
}

TEST("simulador: cz aplica fase solo a |11>") {
  const auto state = sim().statevector(QuantumCircuit(2).x(0).x(1).cz(0, 1));
  CHECK_NEAR(state.amplitude("11")->re, -1.0, 1e-12);
}

TEST("simulador: rzz es diagonal") {
  const auto state = sim().statevector(QuantumCircuit(2).h(0).h(1).rzz(0, 1, 0.7));
  for (const char* base : {"00", "01", "10", "11"}) {
    CHECK_NEAR(state.probability(base), 0.25, 1e-12);
  }
}

TEST("simulador: rxx conserva la norma") {
  CHECK_NEAR(sim().statevector(QuantumCircuit(2).h(0).rxx(0, 1, 0.9)).norm(), 1.0, 1e-12);
}

TEST("simulador: QFT sobre |0…0> es uniforme") {
  const auto state = sim().statevector(QuantumCircuit::qft(3));
  const auto probabilities = state.probabilities();
  for (std::size_t i = 0; i < 8; ++i) CHECK_NEAR(probabilities[i], 1.0 / 8, 1e-12);
}

TEST("simulador: reset vuelve a |0>") {
  CHECK_NEAR(sim().statevector(oneQubit().x(0).reset(0)).probability("0"), 1.0, 1e-12);
}

TEST("simulador: la norma se conserva") {
  QuantumCircuit c(4);
  c.hAll().cx(0, 1).ry(2, 0.9).ccx(0, 1, 3).rzz(1, 2, 0.4).swap(0, 3);
  CHECK_NEAR(sim().statevector(c).norm(), 1.0, 1e-10);
}

TEST("simulador: el muestreo es reproducible con semilla") {
  const auto a = LocalSimulator(7).run(QuantumCircuit::bell(), 512);
  const auto b = LocalSimulator(7).run(QuantumCircuit::bell(), 512);
  CHECK(a.counts.values() == b.counts.values());
}

TEST("simulador: el muestreo sigue la distribución") {
  const auto run = sim().run(QuantumCircuit::bell(), 8192);
  CHECK_EQ(run.counts.total(), 8192u);
  CHECK_NEAR(run.counts.probability("00"), 0.5, 0.03);
  CHECK_NEAR(run.counts.probability("01"), 0.0, 1e-12);
}

TEST("simulador: medición parcial") {
  QuantumCircuit c(3);
  c.x(0).measure(0, 0);
  const auto run = sim().run(c, 64);
  CHECK_EQ(run.counts.count("1"), 64u);
  CHECK_EQ(run.counts.values().size(), 1u);
}

TEST("simulador: medición en base X") {
  QuantumCircuit c(1);
  c.h(0).measureAll();
  RunOptions options;
  options.shots = 256;
  options.basis = "X";
  const auto run = sim().run(c, options);
  CHECK_EQ(run.counts.count("0"), 256u);
}

TEST("simulador: tope de cúbits") {
  CHECK_THROWS(sim().statevector(QuantumCircuit(LocalSimulator::kMaxQubits + 1).x(0)),
               TooManyQubits);
}

TEST("simulador: reporta el método usado") {
  CHECK_EQ(sim().run(QuantumCircuit::bell(), 16).hardwareStats.at("method").asString(),
           std::string("statevector"));
}

TEST("ruido: despolarizante con p=3/4 es máximamente mezclado") {
  const auto rho = sim().densityMatrix(oneQubit().i(0), NoiseModel(0.75, 0, 0, 0, 0));
  CHECK_NEAR(rho.probability("0"), 0.5, 1e-12);
  CHECK_NEAR(rho.purity(), 0.5, 1e-12);
  CHECK_NEAR(rho.trace(), 1.0, 1e-12);
}

TEST("ruido: despolarizante deja P(1) = 2p/3") {
  for (double p : {0.0, 0.1, 0.3, 0.6}) {
    const auto rho = sim().densityMatrix(oneQubit().i(0), NoiseModel(p, 0, 0, 0, 0));
    CHECK_NEAR(rho.probability("1"), (2 * p) / 3, 1e-12);
    CHECK_NEAR(rho.trace(), 1.0, 1e-12);
  }
}

TEST("ruido: desfase deja <X> = 1 - 2p sin mover poblaciones") {
  for (double p : {0.0, 0.2, 0.5}) {
    const auto rho = sim().densityMatrix(oneQubit().h(0), NoiseModel(0, 0, p, 0, 0));
    CHECK_NEAR(rho.bloch(0).x, 1 - 2 * p, 1e-12);
    CHECK_NEAR(rho.probability("0"), 0.5, 1e-12);
  }
}

TEST("ruido: amortiguamiento deja P(1) = 1 - gamma") {
  for (double gamma : {0.0, 0.25, 0.5, 0.9, 1.0}) {
    const auto rho = sim().densityMatrix(oneQubit().x(0), NoiseModel(0, 0, 0, gamma, 0));
    CHECK_NEAR(rho.probability("1"), 1 - gamma, 1e-12);
    CHECK_NEAR(rho.trace(), 1.0, 1e-12);
  }
}

TEST("ruido: sin ruido la matriz de densidad reproduce el vector de estado") {
  const std::vector<QuantumCircuit> circuits = {
      QuantumCircuit::bell(), QuantumCircuit::ghz(3), QuantumCircuit::qft(3)};
  for (const auto& circuit : circuits) {
    const auto state = sim().statevector(circuit);
    const auto rho = sim().densityMatrix(circuit, NoiseModel::ideal());
    CHECK(rho.isPure());
    const auto stateProbabilities = state.probabilities();
    const auto rhoProbabilities = rho.probabilities();
    for (std::size_t i = 0; i < rhoProbabilities.size(); ++i) {
      CHECK_NEAR(rhoProbabilities[i], stateProbabilities[i], 1e-10);
    }
  }
}

TEST("ruido: el ruido reduce la pureza") {
  double previous = 1;
  for (double p : {0.0, 0.05, 0.15, 0.4}) {
    const auto rho = sim().densityMatrix(QuantumCircuit::bell(), NoiseModel(0, p, 0, 0, 0));
    CHECK(rho.purity() <= previous + 1e-12);
    CHECK_NEAR(rho.trace(), 1.0, 1e-10);
    previous = rho.purity();
  }
  CHECK(previous < 1);
}

TEST("ruido: un Bell con ruido fuga hacia 01 y 10") {
  const auto rho = sim().densityMatrix(QuantumCircuit::bell(), NoiseModel(0, 0.2, 0, 0, 0));
  const double correlated = rho.probability("00") + rho.probability("11");
  const double leak = rho.probability("01") + rho.probability("10");
  CHECK(correlated > leak);
  CHECK(leak > 0);
  CHECK_NEAR(correlated + leak, 1.0, 1e-10);
}

TEST("ruido: error de lectura al 100% siempre voltea") {
  QuantumCircuit c(1);
  c.x(0).measureAll();
  RunOptions options;
  options.shots = 128;
  options.noise = NoiseModel(0, 0, 0, 0, 1);
  CHECK_EQ(sim().run(c, options).counts.count("0"), 128u);
}

TEST("ruido: error de lectura es estadístico") {
  QuantumCircuit c(1);
  c.x(0).measureAll();
  RunOptions options;
  options.shots = 4096;
  options.noise = NoiseModel(0, 0, 0, 0, 0.25);
  CHECK_NEAR(sim().run(c, options).counts.probability("0"), 0.25, 0.03);
}

TEST("ruido: solo error de lectura conserva el camino rápido") {
  RunOptions options;
  options.shots = 64;
  options.noise = NoiseModel(0, 0, 0, 0, 0.1);
  CHECK_EQ(sim().run(QuantumCircuit::bell(), options).hardwareStats.at("method").asString(),
           std::string("statevector"));
}

TEST("ruido: los parámetros físicos ya no se ignoran") {
  RunOptions options;
  options.magneticFieldStability = 0.5;
  const auto model = options.resolvedNoise();
  CHECK(!model.isIdeal());
  CHECK(model.dephasing() > 0);
}

TEST("ruido: parámetros perfectos no producen ruido") {
  RunOptions options;
  options.magneticFieldStability = 1;
  options.temperature = 0;
  options.laserIntensityNoise = 0;
  CHECK(options.resolvedNoise().isIdeal());
}

TEST("ruido: el modelo explícito gana") {
  RunOptions options;
  options.magneticFieldStability = 0.1;
  options.noise = NoiseModel(0.02, 0, 0, 0, 0);
  const auto model = options.resolvedNoise();
  CHECK_NEAR(model.depolarizingSingle(), 0.02, 1e-12);
  CHECK_NEAR(model.dephasing(), 0.0, 1e-12);
}

TEST("ruido: sin opciones es ideal") {
  CHECK(RunOptions().resolvedNoise().isIdeal());
}

TEST("ruido: la calibración es ajustable") {
  const auto soft = NoiseModel::trappedIon(5);
  TrappedIonCalibration strongCalibration;
  strongCalibration.twoQubitErrorPerMilliKelvin = 0.01;
  const auto strong = NoiseModel::trappedIon(5, 1, 0, strongCalibration);
  CHECK(strong.depolarizingTwo() > soft.depolarizingTwo());
}

TEST("ruido: con ruido reporta matriz de densidad") {
  RunOptions options;
  options.shots = 256;
  options.noise = NoiseModel(0, 0.05, 0, 0, 0);
  const auto run = sim().run(QuantumCircuit::bell(), options);
  CHECK_EQ(run.hardwareStats.at("method").asString(), std::string("density-matrix"));
  CHECK(run.hardwareStats.count("purity") == 1);
}

TEST("ruido: con ruido el techo de cúbits baja") {
  RunOptions options;
  options.shots = 8;
  options.noise = NoiseModel(0, 0, 0.01, 0, 0);
  CHECK_THROWS(sim().run(QuantumCircuit::ghz(LocalSimulator::kMaxNoisyQubits + 1), options),
               TooManyQubits);
}

TEST("ruido: sin ruido el techo alto sigue disponible") {
  const auto run = sim().run(QuantumCircuit::ghz(LocalSimulator::kMaxNoisyQubits + 1), 16);
  CHECK_EQ(run.counts.total(), 16u);
}
