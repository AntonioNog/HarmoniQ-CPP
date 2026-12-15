#include <memory>

#include "harmoniq/harmoniq.hpp"
#include "harness.hpp"

using namespace harmoniq;

namespace {

/** Transporte de prueba: responde lo que se le diga, sin red. */
class FakeTransport : public Transport {
 public:
  FakeTransport(int status, std::string body) : status_(status), body_(std::move(body)) {}

  HttpResponse send(const HttpRequest& request) override {
    ++calls;
    lastRequest = request;
    HttpResponse response;
    response.status = status_;
    response.body = body_;
    if (retryAfter) response.headers["retry-after"] = *retryAfter;
    return response;
  }

  std::size_t calls = 0;
  HttpRequest lastRequest;
  std::optional<std::string> retryAfter;

 private:
  int status_;
  std::string body_;
};

HarmoniQClient makeClient(std::shared_ptr<Transport> transport,
                          std::shared_ptr<Logger> logger,
                          Credential credential = Credential::apiKey("qk_test_abc123456789")) {
  HarmoniQClient::Options options;
  options.credential = std::move(credential);
  options.logger = std::move(logger);
  options.transport = std::move(transport);
  options.maxRetries = 0;
  return HarmoniQClient(std::move(options));
}

}  // namespace

TEST("errores: saldo insuficiente es su propio caso") {
  CHECK_THROWS(throwForStatus(400, R"({"detail": "Insufficient credit balance"})",
                              std::nullopt),
               InsufficientCredits);
}

TEST("errores: 400 común es solicitud inválida") {
  CHECK_THROWS(throwForStatus(400, R"({"detail": "bad shots"})", std::nullopt),
               InvalidRequest);
}

TEST("errores: 401 es API key inválida") {
  CHECK_THROWS(throwForStatus(401, "", std::nullopt), InvalidAPIKey);
}

TEST("errores: 5xx es reintentable") {
  try {
    throwForStatus(503, "", std::nullopt);
    CHECK(false);
  } catch (const Error& error) {
    CHECK(error.retryable());
    CHECK_EQ(*error.statusCode(), 503);
  }
}

TEST("errores: aplana el detalle de validación") {
  try {
    throwForStatus(422, R"({"detail": [{"msg": "campo"}, {"msg": "falta"}]})",
                   std::nullopt);
    CHECK(false);
  } catch (const Error& error) {
    CHECK(std::string(error.what()).find("campo; falta") != std::string::npos);
  }
}

TEST("errores: cada error tiene sugerencia") {
  const std::vector<std::shared_ptr<Error>> errors = {
      std::make_shared<InvalidAPIKey>(),
      std::make_shared<InsufficientCredits>(""),
      std::make_shared<Forbidden>(""),
      std::make_shared<NotFound>(""),
      std::make_shared<InvalidRequest>(""),
      std::make_shared<RateLimited>(std::nullopt),
      std::make_shared<ServerError>(500, ""),
      std::make_shared<TransportError>("x"),
      std::make_shared<MissingCredential>(),
      std::make_shared<TooManyQubits>(30, 22),
  };
  for (const auto& error : errors) CHECK(!error->hint().empty());
}

TEST("cliente: la API key va en X-API-Key") {
  auto transport = std::make_shared<FakeTransport>(200, R"({"credits": 3})");
  auto client = makeClient(transport, std::make_shared<SilentLogger>());
  client.estimate(QuantumCircuit::bell(), 128);
  CHECK_EQ(transport->lastRequest.headers.at("X-API-Key"),
           std::string("qk_test_abc123456789"));
  CHECK_EQ(transport->lastRequest.url,
           std::string("https://api-planq.dev.com.pro/api-keys/calculate-credits"));
}

TEST("cliente: la API key ejecuta en /api-keys/backends") {
  auto transport = std::make_shared<FakeTransport>(
      200, R"({"counts": {"00": 4, "11": 4}, "status": "completed", "jobId": 7})");
  auto client = makeClient(transport, std::make_shared<SilentLogger>());
  const auto run = client.run(QuantumCircuit::bell(), 8);
  CHECK_EQ(transport->lastRequest.url,
           std::string("https://api-planq.dev.com.pro/api-keys/backends"));
  CHECK_EQ(run.counts.total(), 8u);
  CHECK_EQ(*run.jobId, std::string("7"));
  CHECK_EQ(run.status, std::string("completed"));
}

TEST("cliente: la sesión ejecuta en /backends/simulate") {
  auto transport = std::make_shared<FakeTransport>(
      200, R"({"counts": {"00": 8}, "status": "completed"})");
  auto client = makeClient(transport, std::make_shared<SilentLogger>(),
                           Credential::bearer("token"));
  client.run(QuantumCircuit::bell(), 8);
  CHECK_EQ(transport->lastRequest.url,
           std::string("https://api-planq.dev.com.pro/backends/simulate"));
  CHECK_EQ(transport->lastRequest.headers.at("Authorization"),
           std::string("Bearer token"));
}

TEST("cliente: sin credencial no hay ejecución") {
  auto transport = std::make_shared<FakeTransport>(200, "{}");
  auto client = makeClient(transport, std::make_shared<SilentLogger>(), Credential());
  CHECK_THROWS(client.run(QuantumCircuit::bell(), 8), MissingCredential);
  CHECK_EQ(transport->calls, 0u);
}

TEST("cliente: un circuito inválido no toca la red") {
  auto transport = std::make_shared<FakeTransport>(200, "{}");
  auto logger = std::make_shared<MemoryLogger>();
  auto client = makeClient(transport, logger);
  QuantumCircuit circuit(1);
  circuit.apply(Gate(gate::kRx, {0}));
  CHECK_THROWS(client.run(circuit, 8), CircuitError);
  CHECK_EQ(transport->calls, 0u);
  bool logged = false;
  for (const auto& event : logger->events()) {
    if (event.category == "circuito" && event.outcome == Outcome::Failure) logged = true;
  }
  CHECK(logged);
}

TEST("cliente: el circuito sin medir se mide solo") {
  auto transport = std::make_shared<FakeTransport>(
      200, R"({"counts": {"00": 8}, "status": "completed"})");
  auto client = makeClient(transport, std::make_shared<SilentLogger>());
  QuantumCircuit circuit(2);
  circuit.h(0).cx(0, 1);
  client.run(circuit, 8);
  const Json body = Json::parse(transport->lastRequest.body);
  CHECK(body["measurements"].isArray());
  CHECK_EQ(body["measurements"][0]["qubits"].items().size(), 2u);
}

TEST("cliente: 401 se traduce a InvalidAPIKey") {
  auto transport = std::make_shared<FakeTransport>(401, R"({"detail": "Invalid API Key"})");
  auto client = makeClient(transport, std::make_shared<SilentLogger>());
  CHECK_THROWS(client.validateCredential(), InvalidAPIKey);
  CHECK(!client.isCredentialValid());
}

TEST("cliente: validar no cuesta créditos") {
  auto transport = std::make_shared<FakeTransport>(200, R"({"credits": 0})");
  auto client = makeClient(transport, std::make_shared<SilentLogger>());
  client.validateCredential();
  CHECK_EQ(transport->lastRequest.url,
           std::string("https://api-planq.dev.com.pro/api-keys/calculate-credits"));
  CHECK_EQ(transport->lastRequest.method, std::string("POST"));
}

TEST("cliente: el viaje redondo vuelve como circuito") {
  auto transport = std::make_shared<FakeTransport>(200, R"({
    "id": "c1", "name": "Bell", "num_qubits": 2, "num_classical_bits": 2,
    "gates": [
      {"type": "h", "column": 0, "row": 0, "qubits": {"targets": [0]}},
      {"type": "cx", "column": 1, "row": 0, "qubits": {"targets": [1], "controls": [0]}},
      {"type": "measure", "column": 2, "row": 0, "qubits": {"targets": [0]}},
      {"type": "measure", "column": 2, "row": 1, "qubits": {"targets": [1]}}
    ]})");
  auto client = makeClient(transport, std::make_shared<SilentLogger>());
  const QuantumCircuit circuit = client.circuitsLoad("c1");
  CHECK_EQ(circuit.qubitCount(), 2u);
  CHECK_EQ(circuit.gates().size(), 2u);
  CHECK(circuit.hasMeasurements());
  CHECK_EQ(circuit.name(), std::string("Bell"));
}

TEST("registro: respeta el nivel") {
  MemoryLogger logger(LogLevel::Warning);
  logger.log(LogEvent{LogLevel::Error, Outcome::Failure, "red", "x", {}});
  logger.log(LogEvent{LogLevel::Info, Outcome::Success, "red", "y", {}});
  CHECK_EQ(logger.events().size(), 1u);
}

TEST("registro: las credenciales nunca se imprimen") {
  const auto credential = Credential::apiKey("qk_live_SECRETO_REAL");
  CHECK(credential.redacted().find("SECRETO_REAL") == std::string::npos);
  CHECK(credential.redacted().rfind("apiKey(qk_live_", 0) == 0);
  CHECK_EQ(Credential::bearer("token_secreto").redacted(), std::string("bearer(…)"));
}

TEST("registro: el cuerpo enviado solo aparece en trace") {
  auto transport = std::make_shared<FakeTransport>(200, R"({"credits": 1})");
  auto logger = std::make_shared<MemoryLogger>(LogLevel::Debug);
  auto client = makeClient(transport, logger);
  client.estimate(QuantumCircuit::bell(), 8);
  for (const auto& event : logger->events()) CHECK(event.level <= LogLevel::Debug);
}

TEST("diagnóstico: el reporte muestra los fallos") {
  const Diagnostics diagnostics(
      "PlanQ", "apiKey(qk_test_…)",
      {Check{"Configuración", true, "ok", 0.01, true, false},
       Check{"Orden de bits", false, "DESACUERDO: local da 10 y el servidor da 01", 0, true,
             false}});
  CHECK(!diagnostics.allPassed());
  CHECK_EQ(diagnostics.criticalFailures().size(), 1u);
  CHECK(diagnostics.report().find("DESACUERDO") != std::string::npos);
}

TEST("diagnóstico: el resultado esperado pone el cúbit 0 a la izquierda") {
  QuantumCircuit circuit(3);
  circuit.x(0).measureAll();
  CHECK_EQ(*expectedOutcome(circuit), std::string("100"));
}

TEST("diagnóstico: sin credencial falla sin reventar") {
  auto transport = std::make_shared<FakeTransport>(200, "{}");
  auto client = makeClient(transport, std::make_shared<SilentLogger>(), Credential());
  const Diagnostics diagnostics = diagnose(client, std::nullopt, false);
  CHECK(!diagnostics.allPassed());
  CHECK(!diagnostics.criticalFailures().empty());
}

TEST("diagnóstico: detecta el orden de bits invertido") {
  auto transport = std::make_shared<FakeTransport>(
      200, R"({"counts": {"01": 8}, "status": "completed"})");
  auto client = makeClient(transport, std::make_shared<SilentLogger>());
  const Diagnostics diagnostics = diagnose(client, std::nullopt, true);
  bool found = false;
  for (const auto& check : diagnostics.checks()) {
    if (check.name == "Orden de bits" && !check.passed) found = true;
  }
  CHECK(found);
}

TEST("cliente: una API key vacía se rechaza sin red") {
  CHECK_THROWS(connect("   ", planq(), LogLevel::Silent), InvalidAPIKey);
}
