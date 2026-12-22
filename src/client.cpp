#include "harmoniq/client.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <random>
#include <set>
#include <thread>

#include "harmoniq/errors.hpp"

namespace harmoniq {
namespace {

std::string truncate(const std::string& text, std::size_t limit = 600) {
  if (text.size() <= limit) return text;
  return text.substr(0, limit) + "… (" + std::to_string(text.size()) + " caracteres)";
}

/** El detalle que manda el servidor, venga como texto o como lista. */
std::string detailFrom(const std::string& body) {
  try {
    const Json payload = Json::parse(body);
    const Json& detail = payload["detail"];
    if (detail.isString()) return detail.asString();
    if (detail.isArray()) {
      std::string out;
      for (const auto& entry : detail.items()) {
        if (!out.empty()) out += "; ";
        out += entry["msg"].isString() ? entry["msg"].asString() : entry.dump();
      }
      return out;
    }
    return body;
  } catch (const std::exception&) {
    return body;
  }
}

std::string lowered(std::string text) {
  std::transform(text.begin(), text.end(), text.begin(),
                 [](unsigned char ch) { return std::tolower(ch); });
  return text;
}

Json wireGate(const Gate& g) {
  Json payload;
  payload["name"] = Json(g.kind);
  Json targets = Json::array({});
  for (Qubit qubit : g.targets) targets.push(Json(qubit));
  payload["targets"] = targets;
  if (!g.controls.empty()) {
    Json controls;
    for (Qubit qubit : g.controls) controls.push(Json(qubit));
    payload["controls"] = controls;
  }
  if (!g.angles.empty()) {
    payload["angle"] = Json(g.angles[0]);
    if (g.angles.size() > 1) {
      Json params;
      for (double angle : g.angles) params.push(Json(angle));
      payload["params"] = params;
    }
  }
  return payload;
}

}  // namespace

Backend planq() { return Backend{"PlanQ", kDefaultBaseURL}; }

Credential Credential::apiKey(std::string value) {
  return Credential(Kind::ApiKey, std::move(value));
}

Credential Credential::bearer(std::string value) {
  return Credential(Kind::Bearer, std::move(value));
}

std::string Credential::redacted() const {
  switch (kind_) {
    case Kind::None: return "none";
    case Kind::ApiKey: return "apiKey(" + value_.substr(0, std::min<std::size_t>(11, value_.size())) + "…)";
    case Kind::Bearer: return "bearer(…)";
  }
  return "none";
}

std::string Credential::description() const {
  switch (kind_) {
    case Kind::None: return "ninguna";
    case Kind::ApiKey: return "API key";
    case Kind::Bearer: return "sesión";
  }
  return "ninguna";
}

Json simulationBody(const QuantumCircuit& circuit, const RunOptions& options) {
  Json body;
  Json gates = Json::array({});
  for (const auto& placed : circuit.placedGates()) gates.push(wireGate(placed.gate));
  body["gates"] = gates;
  body["numQubits"] = Json(circuit.qubitCount());
  body["shots"] = Json(options.shots);
  body["basis"] = Json(options.basis);
  body["simulationMethod"] = Json(options.method);
  body["priority"] = Json(options.priority);

  if (!circuit.measurements().empty()) {
    Json measurements;
    for (const auto& measurement : circuit.measurements()) {
      Json entry;
      Json qubits;
      for (Qubit qubit : measurement.qubits) qubits.push(Json(qubit));
      Json classical;
      for (Clbit bit : measurement.classicalBits) classical.push(Json(bit));
      entry["qubits"] = qubits;
      entry["classicalBits"] = classical;
      measurements.push(entry);
    }
    body["measurements"] = measurements;
  }

  if (options.seed) body["seed"] = Json(*options.seed);
  if (options.temperature) body["temperature"] = Json(*options.temperature);
  if (options.magneticFieldStability) {
    body["magneticFieldStability"] = Json(*options.magneticFieldStability);
  }
  if (options.laserIntensityNoise) {
    body["laserIntensityNoise"] = Json(*options.laserIntensityNoise);
  }
  if (options.service) body["servicio"] = Json(*options.service);
  if (options.workspaceId) body["workspaceId"] = Json(*options.workspaceId);
  return body;
}

namespace {

/** Identificador aleatorio en formato UUID v4. */
std::string uuid() {
  static thread_local std::mt19937_64 engine{std::random_device{}()};
  static constexpr char digits[] = "0123456789abcdef";
  std::string out = "xxxxxxxx-xxxx-4xxx-yxxx-xxxxxxxxxxxx";
  for (char& c : out) {
    if (c == 'x') c = digits[engine() % 16];
    if (c == 'y') c = digits[8 + engine() % 4];
  }
  return out;
}

/** La API exige identificar cada compuerta colocada. */
void identify(Json& entry) {
  entry["id"] = Json(uuid());
  entry["gate_id"] = Json(uuid());
}

}  // namespace

Json circuitCreateBody(const QuantumCircuit& circuit, const std::string& name,
                       const std::optional<std::string>& description, bool isPrivate) {
  Json gates = Json::array({});
  for (const auto& placed : circuit.placedGates()) {
    Json entry;
    identify(entry);
    entry["type"] = Json(placed.gate.platformName());
    entry["column"] = Json(placed.column);
    entry["row"] = Json(placed.row);
    Json qubits;
    Json targets = Json::array({});
    for (Qubit qubit : placed.gate.targets) targets.push(Json(qubit));
    qubits["targets"] = targets;
    if (!placed.gate.controls.empty()) {
      Json controls;
      for (Qubit qubit : placed.gate.controls) controls.push(Json(qubit));
      qubits["controls"] = controls;
    }
    entry["qubits"] = qubits;
    if (!placed.gate.angles.empty()) {
      Json parameters;
      parameters["theta"] = Json(placed.gate.angles[0]);
      parameters["phi"] = placed.gate.angles.size() > 1 ? Json(placed.gate.angles[1]) : Json();
      parameters["lam"] = placed.gate.angles.size() > 2 ? Json(placed.gate.angles[2]) : Json();
      entry["parameters"] = parameters;
    }
    gates.push(entry);
  }

  // Las mediciones también se persisten, o el compositor las perdería.
  const std::size_t column = circuit.depth();
  for (const auto& measurement : circuit.measurements()) {
    for (Qubit qubit : measurement.qubits) {
      Json entry;
      identify(entry);
      entry["type"] = Json(gate::kMeasure);
      entry["column"] = Json(column);
      entry["row"] = Json(qubit);
      Json qubits;
      Json targets = Json::array({});
      targets.push(Json(qubit));
      qubits["targets"] = targets;
      entry["qubits"] = qubits;
      gates.push(entry);
    }
  }

  Json body;
  body["name"] = Json(name);
  body["num_qubits"] = Json(circuit.qubitCount());
  body["num_classical_bits"] = Json(circuit.clbitCount());
  body["num_columns"] = Json(std::max<std::size_t>(
      circuit.depth() + (circuit.measurements().empty() ? 0 : 1), 1));
  body["gates"] = gates;
  body["description"] = description ? Json(*description) : Json();
  body["is_private"] = Json(isPrivate);
  return body;
}

QuantumCircuit circuitFromStored(const Json& payload) {
  const Json& gates = payload["gates"];
  const Json& qubits = payload["num_qubits"];
  if (!gates.isArray() || !qubits.isNumber()) throw MissingCircuitData();

  std::vector<PlacedGate> placed;
  std::vector<Qubit> measured;
  for (const auto& entry : gates.items()) {
    const std::string kind = kindFromName(entry["type"].asString());
    std::vector<Qubit> targets;
    for (const auto& value : entry["qubits"]["targets"].items()) {
      targets.push_back(static_cast<Qubit>(value.asNumber()));
    }
    if (kind == gate::kMeasure) {
      measured.insert(measured.end(), targets.begin(), targets.end());
      continue;
    }
    std::vector<Qubit> controls;
    for (const auto& value : entry["qubits"]["controls"].items()) {
      controls.push_back(static_cast<Qubit>(value.asNumber()));
    }
    const Json& parameters = entry["parameters"];
    std::vector<double> angles;
    const std::size_t expected = angleCount(kind);
    if (expected == 1) {
      angles = {parameters["theta"].asNumber()};
    } else if (expected == 3) {
      angles = {parameters["theta"].asNumber(), parameters["phi"].asNumber(),
                parameters["lam"].asNumber()};
    }
    placed.push_back(PlacedGate{Gate(kind, targets, controls, angles),
                                static_cast<std::size_t>(entry["column"].asNumber()),
                                static_cast<std::size_t>(entry["row"].asNumber())});
  }

  std::vector<QubitMeasurement> measurements;
  if (!measured.empty()) {
    std::set<Qubit> unique(measured.begin(), measured.end());
    const std::vector<Qubit> ordered(unique.begin(), unique.end());
    const std::vector<Clbit> classical(ordered.begin(), ordered.end());
    measurements.push_back(QubitMeasurement{ordered, classical});
  }

  const Json& clbits = payload["num_classical_bits"];
  return QuantumCircuit::restoring(
      static_cast<std::size_t>(qubits.asNumber()),
      clbits.isNumber() ? static_cast<std::size_t>(clbits.asNumber())
                        : static_cast<std::size_t>(qubits.asNumber()),
      std::move(placed), std::move(measurements),
      payload["name"].isString() ? payload["name"].asString() : std::string{});
}

void throwForStatus(int status, const std::string& body,
                    const std::optional<std::string>& retryAfter) {
  const std::string detail = detailFrom(body);
  if (status == 400) {
    if (lowered(detail).find("insufficient") != std::string::npos) {
      throw InsufficientCredits(detail);
    }
    throw InvalidRequest(detail);
  }
  if (status == 401) throw InvalidAPIKey();
  if (status == 403) throw Forbidden(detail);
  if (status == 404) throw NotFound(detail);
  if (status == 422) throw InvalidRequest(detail);
  if (status == 429) {
    std::optional<double> seconds;
    if (retryAfter) {
      try {
        seconds = std::stod(*retryAfter);
      } catch (const std::exception&) {
      }
    }
    throw RateLimited(seconds);
  }
  if (status >= 500 && status < 600) throw ServerError(status, detail);
  throw UnexpectedStatus(status, detail);
}

HarmoniQClient::HarmoniQClient(Options options) : options_(std::move(options)) {
  if (!options_.logger) options_.logger = std::make_shared<ConsoleLogger>();
  if (!options_.transport) options_.transport = defaultTransport();
}

Json HarmoniQClient::request(const std::string& method, const std::string& path,
                             const std::optional<Json>& body,
                             const std::optional<std::string>& form,
                             const std::string& query) {
  std::string base = options_.backend.baseURL;
  while (!base.empty() && base.back() == '/') base.pop_back();

  HttpRequest http;
  http.method = method;
  http.url = base + path + (query.empty() ? "" : "?" + query);
  http.timeoutSeconds = options_.timeoutSeconds;
  http.headers["Accept"] = "application/json";

  if (form) {
    http.body = *form;
    http.headers["Content-Type"] = "application/x-www-form-urlencoded";
  } else if (body) {
    http.body = body->dump();
    http.headers["Content-Type"] = "application/json";
  }
  if (options_.credential.kind() == Credential::Kind::ApiKey) {
    http.headers["X-API-Key"] = options_.credential.value();
  } else if (options_.credential.kind() == Credential::Kind::Bearer) {
    http.headers["Authorization"] = "Bearer " + options_.credential.value();
  }

  const std::string route = method + " " + path;
  note(logger(), "red", "enviando " + route,
       {{"destino", options_.backend.name},
        {"autenticación", options_.credential.description()},
        {"cuerpo", http.body.empty() ? "vacío" : formatBytes(http.body.size())}});
  if (!http.body.empty()) {
    note(logger(), "red", "cuerpo enviado", {{"json", truncate(http.body)}},
         LogLevel::Trace);
  }

  for (std::size_t attempt = 0;; ++attempt) {
    const auto started = std::chrono::steady_clock::now();
    try {
      const HttpResponse response = options_.transport->send(http);
      const double elapsed =
          std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

      if (response.status >= 200 && response.status < 300) {
        success(logger(), "red", route + " → " + std::to_string(response.status),
                {{"duración", formatDuration(elapsed)},
                 {"respuesta", formatBytes(response.body.size())}},
                LogLevel::Debug);
        if (!response.body.empty()) {
          note(logger(), "red", "cuerpo recibido", {{"json", truncate(response.body)}},
               LogLevel::Trace);
        }
        if (response.body.empty()) return Json(Json::Object{});
        return Json::parse(response.body);
      }

      std::optional<std::string> retryAfter;
      const auto header = response.headers.find("retry-after");
      if (header != response.headers.end()) retryAfter = header->second;

      try {
        throwForStatus(response.status, response.body, retryAfter);
      } catch (const Error& error) {
        if (error.retryable() && attempt < options_.maxRetries) {
          warn(logger(), "red",
               route + " → " + std::to_string(response.status) + ", reintento " +
                   std::to_string(attempt + 1) + " de " + std::to_string(options_.maxRetries),
               {{"motivo", error.what()}});
          std::this_thread::sleep_for(std::chrono::duration<double>(
              options_.retryBaseDelay * std::pow(2.0, static_cast<double>(attempt))));
          continue;
        }
        failure(logger(), "red", route + " → " + std::to_string(response.status),
                {{"duración", formatDuration(elapsed)},
                 {"causa", error.what()},
                 {"reintentable", error.retryable() ? "sí" : "no"}});
        throw;
      }
    } catch (const TransportError& error) {
      if (attempt < options_.maxRetries) {
        warn(logger(), "red",
             "fallo de red en " + route + ", reintento " + std::to_string(attempt + 1) +
                 " de " + std::to_string(options_.maxRetries),
             {{"motivo", error.what()}});
        std::this_thread::sleep_for(std::chrono::duration<double>(
            options_.retryBaseDelay * std::pow(2.0, static_cast<double>(attempt))));
        continue;
      }
      failure(logger(), "red", "no se pudo conectar con " + route,
              {{"destino", options_.backend.baseURL}, {"causa", error.what()}});
      throw;
    }
  }
}

QuantumCircuit HarmoniQClient::prepare(const QuantumCircuit& circuit,
                                       const RunOptions& options) {
  try {
    circuit.validate();
  } catch (const Error& error) {
    failure(logger(), "circuito", "el circuito no pasó la validación local",
            {{"causa", error.what()},
             {"nota", "no se gastó ninguna llamada ni crédito"}});
    throw;
  }
  if (options.autoMeasure && !circuit.hasMeasurements()) {
    note(logger(), "circuito", "el circuito no medía nada; se miden todos los cúbits",
         {{"cúbits", std::to_string(circuit.qubitCount())}}, LogLevel::Info);
    QuantumCircuit copy = circuit;
    copy.measureAll();
    return copy;
  }
  return circuit;
}

std::string HarmoniQClient::executionPath() const {
  switch (options_.credential.kind()) {
    case Credential::Kind::ApiKey: return "/api-keys/backends";
    case Credential::Kind::Bearer: return "/backends/simulate";
    case Credential::Kind::None: throw MissingCredential();
  }
  throw MissingCredential();
}

RunResult HarmoniQClient::run(const QuantumCircuit& circuit, std::size_t shots,
                              const std::optional<std::string>& service) {
  RunOptions options;
  options.shots = shots;
  options.service = service;
  return run(circuit, options);
}

RunResult HarmoniQClient::run(const QuantumCircuit& circuit, const RunOptions& options) {
  const QuantumCircuit prepared = prepare(circuit, options);
  const std::string path = executionPath();
  const auto [single, multi] = prepared.gateCounts();

  note(logger(), "ejecución",
       "enviando circuito a " + options.service.value_or("el servicio por omisión"),
       {{"cúbits", std::to_string(prepared.qubitCount())},
        {"compuertas", std::to_string(prepared.placedGates().size()) + " (" +
                           std::to_string(single) + " de 1 cúbit, " +
                           std::to_string(multi) + " de varios)"},
        {"profundidad", std::to_string(prepared.depth())},
        {"disparos", std::to_string(options.shots)},
        {"base", options.basis},
        {"ruta", path}},
       LogLevel::Info);

  const auto started = std::chrono::steady_clock::now();
  Json payload;
  try {
    payload = request("POST", path, simulationBody(prepared, options));
  } catch (const Error& error) {
    failure(logger(), "ejecución", "no se pudo ejecutar el circuito",
            {{"causa", error.what()}, {"sugerencia", error.hint()}});
    throw;
  }

  RunResult result;
  std::map<std::string, std::size_t> counts;
  for (const auto& [outcome, value] : payload["counts"].fields()) {
    counts[outcome] = static_cast<std::size_t>(value.asNumber());
  }
  result.counts = Counts(std::move(counts));
  result.status = payload["status"].isString() ? payload["status"].asString() : "unknown";
  if (!payload["jobId"].isNull()) result.jobId = payload["jobId"].asLoose();
  if (payload["measurementBasis"].isString()) {
    result.measurementBasis = payload["measurementBasis"].asString();
  }
  if (payload["timestamp"].isString()) result.timestamp = payload["timestamp"].asString();
  for (const auto& [key, value] : payload["systemInfo"].fields()) {
    result.systemInfo.emplace(key, value);
  }
  for (const auto& [key, value] : payload["hardwareStats"].fields()) {
    result.hardwareStats.emplace(key, value);
  }
  result.elapsed =
      std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

  std::string top;
  const auto ranked = result.counts.ranked();
  for (std::size_t i = 0; i < ranked.size() && i < 3; ++i) {
    if (!top.empty()) top += " · ";
    top += ranked[i].outcome + " " +
           std::to_string(static_cast<int>(std::lround(ranked[i].probability * 100))) + "%";
  }
  success(logger(), "ejecución", "circuito ejecutado",
          {{"estado", result.status},
           {"duración", formatDuration(result.elapsed)},
           {"resultados", top.empty() ? "ninguno" : top},
           {"trabajo", result.jobId.value_or("sin id")}});
  if (result.counts.total() == 0) {
    warn(logger(), "ejecución", "el servidor no devolvió conteos",
         {{"posible causa",
           "el circuito no trae mediciones o el servicio las descartó"}});
  }
  return result;
}

CreditQuote HarmoniQClient::estimate(const QuantumCircuit& circuit, std::size_t shots,
                                     const std::optional<std::string>& service) {
  Json body;
  body["servicio"] = service ? Json(*service) : Json();
  body["shots"] = Json(shots);
  body["numQubits"] = Json(circuit.qubitCount());
  const CreditQuote quote(request("POST", "/api-keys/calculate-credits", body));
  success(logger(), "costo", "estimación obtenida",
          {{"cúbits", std::to_string(circuit.qubitCount())},
           {"disparos", std::to_string(shots)},
           {"servicio", service.value_or("por omisión")},
           {"créditos", quote.credits() ? std::to_string(*quote.credits())
                                        : "no reportado por el servidor"}});
  return quote;
}

void HarmoniQClient::validateCredential() {
  try {
    if (options_.credential.kind() == Credential::Kind::None) throw MissingCredential();
    if (options_.credential.kind() == Credential::Kind::ApiKey) {
      Json body;
      body["servicio"] = Json();
      body["shots"] = Json(1);
      body["numQubits"] = Json(1);
      request("POST", "/api-keys/calculate-credits", body);
      success(logger(), "credencial", "API key válida",
              {{"backend", options_.backend.name},
               {"clave", options_.credential.redacted()},
               {"costo de validar", "ninguno"}});
    } else {
      const Json user = accountMe();
      success(logger(), "credencial", "sesión válida",
              {{"usuario", user["first_name"].asString(user["email"].asString())},
               {"correo", user["email"].asString()}});
    }
  } catch (const Error& error) {
    failure(logger(), "credencial", "la credencial no sirve",
            {{"causa", error.what()}, {"sugerencia", error.hint()}});
    throw;
  }
}

bool HarmoniQClient::isCredentialValid() {
  try {
    validateCredential();
    return true;
  } catch (const Error&) {
    return false;
  }
}

Json HarmoniQClient::accountMe() { return request("GET", "/auth/me"); }
Json HarmoniQClient::creditsBalance() { return request("GET", "/payments/credit-balance"); }
Json HarmoniQClient::workspaceUsage(const std::string& id) {
  return request("GET", "/workspaces/" + id + "/usage");
}
Json HarmoniQClient::apiKeysList() { return request("GET", "/api-keys"); }

std::vector<Json> HarmoniQClient::workspacesList() {
  const Json payload = request("GET", "/workspaces/");
  if (payload.isArray()) return payload.items();
  for (const char* key : {"items", "results", "data", "workspaces"}) {
    if (payload[key].isArray()) return payload[key].items();
  }
  return {};
}

Json HarmoniQClient::apiKeysCreate(const std::string& name,
                                   const std::optional<std::string>& description,
                                   const std::optional<std::string>& workspaceId) {
  Json body;
  body["name"] = Json(name);
  body["description"] = description ? Json(*description) : Json();
  body["workspace_id"] = workspaceId ? Json(*workspaceId) : Json();
  return request("POST", "/api-keys", body);
}

Json HarmoniQClient::circuitsSave(const QuantumCircuit& circuit, const std::string& name,
                                  const std::optional<std::string>& description,
                                  bool isPrivate) {
  return request("POST", "/backends/circuits",
                 circuitCreateBody(circuit, name, description, isPrivate));
}

Json HarmoniQClient::circuitsGet(const std::string& id) {
  return request("GET", "/backends/circuits/" + id);
}

QuantumCircuit HarmoniQClient::circuitsLoad(const std::string& id) {
  return circuitFromStored(circuitsGet(id));
}

Json HarmoniQClient::jobsSubmit(const std::string& circuitId, const std::string& simulator,
                                const RunOptions& options) {
  Json body;
  body["circuit_id"] = Json(circuitId);
  body["simulator_name"] = Json(simulator);
  body["shots"] = Json(options.shots);
  body["priority"] = Json(options.priority);
  body["basis"] = Json(options.basis);
  body["simulation_method"] = Json(options.method);
  body["seed"] = options.seed ? Json(*options.seed) : Json();
  return request("POST", "/backends/job", body);
}

HarmoniQClient connect(const std::string& apiKey, const Backend& backend,
                       LogLevel logLevel, bool validate) {
  std::string key = apiKey;
  const auto first = key.find_first_not_of(" \t\r\n");
  const auto last = key.find_last_not_of(" \t\r\n");
  key = first == std::string::npos ? std::string{} : key.substr(first, last - first + 1);

  auto logger = std::make_shared<ConsoleLogger>(logLevel);
  if (key.empty()) {
    failure(*logger, "credencial", "la API key viene vacía",
            {{"sugerencia", "pega la clave completa, empieza con qk_live_ o qk_test_"}});
    throw InvalidAPIKey();
  }
  HarmoniQClient::Options options;
  options.credential = Credential::apiKey(key);
  options.backend = backend;
  options.logger = logger;
  HarmoniQClient instance(std::move(options));
  if (validate) instance.validateCredential();
  return instance;
}

HarmoniQClient signIn(const std::string& email, const std::string& password,
                      const Backend& backend, LogLevel logLevel) {
  auto logger = std::make_shared<ConsoleLogger>(logLevel);
  HarmoniQClient::Options anonymous;
  anonymous.backend = backend;
  anonymous.logger = logger;
  HarmoniQClient door(anonymous);
  const Json token =
      door.request("POST", "/auth/login", std::nullopt,
                   "username=" + email + "&password=" + password);

  HarmoniQClient::Options options;
  options.credential = Credential::bearer(token["access_token"].asString());
  options.backend = backend;
  options.logger = logger;
  return HarmoniQClient(std::move(options));
}

HarmoniQClient client(Credential credential, const Backend& backend, LogLevel logLevel) {
  HarmoniQClient::Options options;
  options.credential = std::move(credential);
  options.backend = backend;
  options.logger = std::make_shared<ConsoleLogger>(logLevel);
  return HarmoniQClient(std::move(options));
}

}  // namespace harmoniq
