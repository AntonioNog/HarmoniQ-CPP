#include "harmoniq/diagnostics.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <functional>

#include "harmoniq/errors.hpp"
#include "harmoniq/simulator.hpp"

namespace harmoniq {

bool Diagnostics::allPassed() const {
  return std::all_of(checks_.begin(), checks_.end(),
                     [](const Check& check) { return check.passed || check.skipped; });
}

std::vector<Check> Diagnostics::failures() const {
  std::vector<Check> out;
  for (const auto& check : checks_) {
    if (!check.passed && !check.skipped) out.push_back(check);
  }
  return out;
}

std::vector<Check> Diagnostics::criticalFailures() const {
  std::vector<Check> out;
  for (const auto& check : failures()) {
    if (check.critical) out.push_back(check);
  }
  return out;
}

std::string Diagnostics::report() const {
  std::vector<std::string> lines = {
      "┌─ Diagnóstico de HarmoniQ " + version_,
      "│  backend      " + backend_,
      "│  credencial   " + credential_,
      "├─",
  };
  std::size_t width = 0;
  for (const auto& check : checks_) width = std::max(width, check.name.size());
  for (const auto& check : checks_) {
    std::string name = check.name;
    name.append(width > name.size() ? width - name.size() : 0, ' ');
    std::string time;
    if (!check.skipped) {
      char buffer[32];
      std::snprintf(buffer, sizeof(buffer), "  (%d ms)",
                    static_cast<int>(std::lround(check.duration * 1000)));
      time = buffer;
    }
    lines.push_back("│  " + check.symbol() + " " + name + "  " + check.detail + time);
  }
  lines.push_back("├─");
  if (allPassed()) {
    lines.push_back("│  Todo en orden: la librería habla bien con el backend");
  } else {
    lines.push_back("│  " + std::to_string(failures().size()) + " revisión(es) fallaron, " +
                    std::to_string(criticalFailures().size()) + " crítica(s)");
    for (const auto& check : failures()) {
      lines.push_back("│  → " + check.name + ": " + check.detail);
    }
  }
  lines.push_back("└─");

  std::string out;
  for (std::size_t i = 0; i < lines.size(); ++i) {
    if (i) out.push_back('\n');
    out += lines[i];
  }
  return out;
}

std::optional<std::string> expectedOutcome(const QuantumCircuit& circuit) {
  try {
    const auto probabilities = LocalSimulator().statevector(circuit).probabilities();
    std::size_t best = 0;
    for (std::size_t i = 1; i < probabilities.size(); ++i) {
      if (probabilities[i] > probabilities[best]) best = i;
    }
    return label(best, circuit.qubitCount());
  } catch (const std::exception&) {
    return std::nullopt;
  }
}

Diagnostics diagnose(HarmoniQClient& client, const std::optional<std::string>& service,
                     bool runLiveCircuit) {
  std::vector<Check> checks;

  const auto measure = [&](const std::string& name, bool critical,
                           const std::function<std::string()>& work) {
    const auto started = std::chrono::steady_clock::now();
    const auto elapsed = [&] {
      return std::chrono::duration<double>(std::chrono::steady_clock::now() - started)
          .count();
    };
    try {
      const std::string detail = work();
      checks.push_back(Check{name, true, detail, elapsed(), critical, false});
    } catch (const std::exception& error) {
      checks.push_back(Check{name, false, error.what(), elapsed(), critical, false});
    }
  };
  const auto skip = [&](const std::string& name, const std::string& detail) {
    checks.push_back(Check{name, true, detail, 0, false, true});
  };

  const bool isApiKey = client.credential().kind() == Credential::Kind::ApiKey;

  measure("Configuración", true, [&] {
    if (client.credential().kind() == Credential::Kind::None) throw MissingCredential();
    return client.backend().name + " · " + client.backend().baseURL;
  });

  measure("Credencial", true, [&] {
    client.validateCredential();
    return isApiKey ? "API key aceptada" : "sesión iniciada";
  });

  if (isApiKey) {
    measure("Estimación de costo", false, [&] {
      const CreditQuote quote = client.estimate(QuantumCircuit::bell(), 128, service);
      if (!quote.credits()) {
        return std::string("el servidor respondió sin un campo de créditos reconocible");
      }
      char buffer[96];
      std::snprintf(buffer, sizeof(buffer), "≈ %g créditos por 128 disparos",
                    *quote.credits());
      return std::string(buffer);
    });
    skip("Saldo", "el endpoint de saldo requiere sesión");
  } else {
    skip("Estimación de costo", "solo disponible con API key");
    measure("Saldo", false, [&] {
      return client.creditsBalance()["balance"].asLoose() + " créditos";
    });
  }

  if (runLiveCircuit) {
    QuantumCircuit probe(2, 0, "diagnóstico");
    probe.x(0).measureAll();
    std::optional<std::string> observed;

    measure("Ejecución real", true, [&] {
      const RunResult result = client.run(probe, 8, service);
      const auto dominant = result.counts.mostLikely();
      if (!dominant) throw InvalidRequest("el servidor no devolvió conteos");
      observed = dominant;
      return std::to_string(result.counts.total()) + " disparos · resultado " + *dominant;
    });

    if (observed) {
      const std::string local = expectedOutcome(probe).value_or("10");
      const bool matches = *observed == local;
      checks.push_back(Check{
          "Orden de bits", matches,
          matches ? "coincide con el simulador local (cúbit 0 a la izquierda: " + local + ")"
                  : "DESACUERDO: local da " + local + " y el servidor da " + *observed +
                        "; los resultados asimétricos salen invertidos",
          0, true, false});
    } else {
      skip("Orden de bits", "no se pudo ejecutar el circuito de prueba");
    }
  } else {
    skip("Ejecución real", "desactivada por el llamador");
    skip("Orden de bits", "requiere ejecutar un circuito");
  }

  Diagnostics diagnostics(client.backend().toString(), client.credential().redacted(),
                          std::move(checks));
  if (diagnostics.allPassed()) {
    success(client.logger(), "diagnóstico", "todas las revisiones pasaron",
            {{"backend", client.backend().name}});
  } else {
    Details details;
    for (const auto& check : diagnostics.failures()) {
      details.emplace_back(check.name, check.detail);
    }
    failure(client.logger(), "diagnóstico",
            std::to_string(diagnostics.failures().size()) + " revisión(es) fallaron",
            details);
  }
  return diagnostics;
}

}  // namespace harmoniq
