#include <cstdlib>
#include <memory>
#include <set>
#include <sstream>

#include "harmoniq/harmoniq.hpp"
#include "harness.hpp"

using namespace harmoniq;

namespace {

/** Amplitudes verificadas en HarmoniQ-Python contra la definición algebraica. */
struct Reference {
  std::string name;
  std::size_t qubits;
  std::string kind;
  std::vector<Qubit> targets;
  std::vector<Qubit> controls;
  std::size_t qasmLines;
  std::function<void(QuantumCircuit&)> place;
  std::vector<double> re;
  std::vector<double> im;
};

const std::vector<Reference>& references() {
  static const std::vector<Reference> all = {
    {"cz", 2, "z", {1}, {0}, 1,
     [](QuantumCircuit& c) { c.cz(0, 1); },
     {0.166490053, 0.497072504, 0.348800338, -0.539908803},
     {-0.163063181, -0.062459713, 0.043828554, -0.528795837}},
    {"cy", 2, "y", {1}, {0}, 1,
     [](QuantumCircuit& c) { c.cy(0, 1); },
     {0.166490053, 0.497072504, 0.528795837, -0.043828554},
     {-0.163063181, -0.062459713, -0.539908803, 0.348800338}},
    {"ch", 2, "h", {1}, {0}, 1,
     [](QuantumCircuit& c) { c.ch(0, 1); },
     {0.166490053, 0.497072504, 0.62841226, -0.135134092},
     {-0.163063181, -0.062459713, 0.40490659, -0.342923655}},
    {"csx", 2, "sx", {1}, {0}, 3,
     [](QuantumCircuit& c) { c.csx(0, 1); },
     {0.166490053, 0.497072504, 0.686838212, 0.201870929},
     {-0.163063181, -0.062459713, 0.190757963, 0.381866428}},
    {"cp", 2, "p", {1}, {0}, 1,
     [](QuantumCircuit& c) { c.cp(0, 1, 0.7); },
     {0.166490053, 0.497072504, 0.348800338, 0.072285399},
     {-0.163063181, -0.062459713, 0.043828554, 0.752264165}},
    {"crx", 2, "rx", {1}, {0}, 3,
     [](QuantumCircuit& c) { c.crx(0, 1, 0.7); },
     {0.166490053, 0.497072504, 0.508976453, 0.522204312},
     {-0.163063181, -0.062459713, -0.143962197, 0.377133509}},
    {"cry", 2, "ry", {1}, {0}, 4,
     [](QuantumCircuit& c) { c.cry(0, 1, 0.7); },
     {0.166490053, 0.497072504, 0.142519975, 0.626778468},
     {-0.163063181, -0.062459713, -0.140151585, 0.511765095}},
    {"crz", 2, "rz", {1}, {0}, 1,
     [](QuantumCircuit& c) { c.crz(0, 1, 0.7); },
     {0.166490053, 0.497072504, 0.342682235, 0.325852664},
     {-0.163063181, -0.062459713, -0.078431523, 0.681869925}},
    {"ccz", 3, "z", {2}, {0, 1}, 3,
     [](QuantumCircuit& c) { c.ccz(0, 1, 2); },
     {0.036818525, 0.187656232, 0.13366239, 0.479365066, 0.098695074, 0.319664521, 0.178552959, -0.406936418},
     {-0.054305946, -0.121609776, -0.045037242, 0.036019943, -0.007416041, 0.107710243, 0.11571044, -0.600215995}},
    {"cswap", 3, "swap", {1, 2}, {0}, 3,
     [](QuantumCircuit& c) { c.cswap(0, 1, 2); },
     {0.036818525, 0.187656232, 0.13366239, 0.479365066, 0.098695074, 0.178552959, 0.319664521, 0.406936418},
     {-0.054305946, -0.121609776, -0.045037242, 0.036019943, -0.007416041, 0.11571044, 0.107710243, 0.600215995}},
    {"rxx", 2, "rxx", {0, 1}, {}, 1,
     [](QuantumCircuit& c) { c.rxx(0, 1, 0.7); },
     {0.337719146, 0.481965062, 0.306236221, 0.45126159},
     {-0.338310647, -0.178275822, -0.129273724, 0.439647306}},
    {"ryy", 2, "ryy", {0, 1}, {}, 5,
     [](QuantumCircuit& c) { c.ryy(0, 1, 0.7); },
     {-0.024926721, 0.481965062, 0.306236221, 0.563089604},
     {0.031956442, -0.178275822, -0.129273724, 0.553825454}},
    {"rzz", 2, "rzz", {0, 1}, {}, 1,
     [](QuantumCircuit& c) { c.rzz(0, 1, 0.7); },
     {0.100482205, 0.488353646, 0.312624804, 0.68849853},
     {-0.210266177, 0.111772121, 0.160774219, 0.311602835}},
    {"rzx", 2, "rzx", {0, 1}, {}, 3,
     [](QuantumCircuit& c) { c.rzx(0, 1, 0.7); },
     {0.134978914, 0.41102234, 0.146330586, 0.492146882},
     {-0.323622174, -0.115762024, 0.226304893, 0.616339251}},
    {"iswap", 2, "iswap", {0, 1}, {}, 6,
     [](QuantumCircuit& c) { c.iswap(0, 1); },
     {0.166490053, -0.043828554, 0.062459713, 0.539908803},
     {-0.163063181, 0.348800338, 0.497072504, 0.528795837}},
    {"ecr", 2, "ecr", {0, 1}, {}, 7,
     [](QuantumCircuit& c) { c.ecr(0, 1); },
     {-0.127276038, 0.350781708, 0.073560558, 0.236180258},
     {0.412764644, 0.620554207, -0.466786419, -0.161891932}},
    {"rccx", 3, "rccx", {2}, {0, 1}, 9,
     [](QuantumCircuit& c) { c.rccx(0, 1, 2); },
     {0.036818525, 0.187656232, 0.13366239, 0.479365066, 0.098695074, -0.319664521, 0.600215995, -0.11571044},
     {-0.054305946, -0.121609776, -0.045037242, 0.036019943, -0.007416041, -0.107710243, -0.406936418, 0.178552959}},
    {"rc3x", 4, "rc3x", {3}, {0, 1, 2}, 18,
     [](QuantumCircuit& c) { c.rc3x(0, 1, 2, 3); },
     {0.004406701, 0.040410879, 0.02402953, 0.194444819, 0.017536152, 0.135410498, 0.064889433, 0.470968245, 0.013209879, 0.098067469, 0.044117984, 0.307851602, -0.013769296, 0.127585586, 0.357516105, -0.060846638},
     {-0.007682269, -0.050924102, -0.018267355, -0.106225689, -0.007414166, -0.034575977, 0.0, 0.071179888, -0.001996478, 0.0, 0.011265171, 0.13015757, 0.025204527, -0.167830634, 0.6232633, -0.076676391}},
  };
  return all;
}

QuantumCircuit prepared(const Reference& ref) {
  QuantumCircuit c(ref.qubits);
  c.hAll();
  for (Qubit q = 0; q < ref.qubits; ++q) {
    c.ry(q, 0.4 + 0.3 * static_cast<double>(q)).rz(q, 0.9 - 0.25 * static_cast<double>(q));
  }
  ref.place(c);
  return c;
}

QuantumCircuit alone(const Reference& ref) {
  QuantumCircuit c(ref.qubits);
  ref.place(c);
  return c;
}

void checkGate(const Gate& gate, const Reference& ref) {
  CHECK_EQ(gate.kind, ref.kind);
  CHECK(gate.targets == ref.targets);
  CHECK(gate.controls == ref.controls);
}

class Recorder : public Transport {
 public:
  HttpResponse send(const HttpRequest& request) override {
    last = request;
    HttpResponse response;
    response.status = 200;
    response.body = R"({"counts": {"00": 512, "11": 512}, "status": "done"})";
    return response;
  }
  HttpRequest last;
};

}  // namespace

TEST("compuertas múltiples: el estado coincide con la referencia") {
  for (const auto& ref : references()) {
    const auto state = local().statevector(prepared(ref));
    for (std::size_t i = 0; i < ref.re.size(); ++i) {
      if (std::fabs(state.re()[i] - ref.re[i]) > 1e-8 ||
          std::fabs(state.im()[i] - ref.im[i]) > 1e-8) {
        harness::fail(ref.name + " en " + std::to_string(i), __FILE__, __LINE__);
      }
    }
  }
}

TEST("compuertas múltiples: la densidad coincide con el estado") {
  for (const auto& ref : references()) {
    const auto circuit = prepared(ref);
    const auto psi = local().statevector(circuit);
    const auto rho = local().densityMatrix(circuit, NoiseModel::ideal());
    const std::size_t dim = ref.re.size();
    for (std::size_t r = 0; r < dim; ++r) {
      for (std::size_t c = 0; c < dim; ++c) {
        const double re = psi.re()[r] * psi.re()[c] + psi.im()[r] * psi.im()[c];
        const double im = psi.im()[r] * psi.re()[c] - psi.re()[r] * psi.im()[c];
        if (std::fabs(rho.at(r, c).re - re) > 1e-9 || std::fabs(rho.at(r, c).im - im) > 1e-9) {
          harness::fail(ref.name, __FILE__, __LINE__);
        }
      }
    }
  }
}

TEST("compuertas múltiples: guardar, HQC y volver") {
  for (const auto& ref : references()) {
    const auto circuit = alone(ref);
    checkGate(circuit.gates()[0], ref);
    checkGate(fromHqc(toHqc(circuit)).circuit.gates()[0], ref);

    const Json stored = Json::parse(circuitCreateBody(circuit, "x").dump());
    const Json& entry = stored["gates"][0];
    CHECK_EQ(entry["type"].asString(), ref.name);
    CHECK_EQ(entry["id"].asString().size(), std::size_t{36});
    CHECK(entry["id"].asString() != entry["gate_id"].asString());
    checkGate(circuitFromStored(stored).gates()[0], ref);
  }
}

TEST("compuertas múltiples: OpenQASM solo usa qelib1") {
  const std::set<std::string> qelib = {"h",  "x",  "s",  "sdg", "t",   "tdg", "ry",  "cx",
                                       "cy", "cz", "ch", "crz", "cu1", "ccx", "rxx", "rzz"};
  for (const auto& ref : references()) {
    std::istringstream text(toOpenQASM(alone(ref)));
    std::string line;
    std::size_t count = 0;
    while (std::getline(text, line)) {
      if (++count <= 4) continue;
      if (!qelib.count(line.substr(0, line.find_first_of("( ")))) {
        harness::fail(line, __FILE__, __LINE__);
      }
    }
    CHECK_EQ(count - 4, ref.qasmLines);
  }
}

TEST("compuertas múltiples: el ruido cuenta una vez por compuerta") {
  const NoiseModel noise(0, 0.1, 0, 0, 0);
  QuantumCircuit a(2);
  QuantumCircuit b(2);
  a.h(0).iswap(0, 1);
  b.h(0).cz(0, 1);
  CHECK(std::fabs(local().densityMatrix(a, noise).purity() -
                  local().densityMatrix(b, noise).purity()) < 1e-12);
}

TEST("execute: corre el código que escribe el compositor") {
  auto transport = std::make_shared<Recorder>();
  HarmoniQClient::Options options;
  options.credential = Credential::apiKey("qk_test_abc123456789");
  options.logger = std::make_shared<SilentLogger>();
  options.transport = transport;
  harmoniq::configure(HarmoniQClient(std::move(options)));

  harmoniq::Circuit circuit(2, 2);
  circuit.h(0);
  circuit.p(0, kPi / 2);
  circuit.id(1);
  circuit.cx(0, 1);
  circuit.measure(0, 0);
  circuit.measure(1, 1);
  auto result = harmoniq::execute::circuit(circuit, {
      .shots = 1024,
      .computer = "Hopper",
  });

  CHECK_EQ(result.counts.total(), std::size_t{1024});
  const Json body = Json::parse(transport->last.body);
  CHECK_EQ(body["servicio"].asString(), std::string("Hopper"));
  CHECK_EQ(body["shots"].asInt(), 1024);
  CHECK(transport->last.url.find("/api-keys/backends") != std::string::npos);
}

TEST("execute: pide una credencial") {
  CHECK_THROWS(harmoniq::configure("  "), MissingCredential);
}

TEST("contrato: la barrera viaja con una lista vacía, no con null") {
  QuantumCircuit c(2);
  c.h(0).barrier();
  CHECK(simulationBody(c, RunOptions())["gates"][1]["targets"].isArray());
  CHECK(circuitCreateBody(c, "x")["gates"][1]["qubits"]["targets"].isArray());
}
