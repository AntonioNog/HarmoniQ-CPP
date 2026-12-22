#include "harmoniq/execute.hpp"

#include <cstdlib>
#include <memory>
#include <mutex>
#include <utility>

#include "harmoniq/errors.hpp"

namespace harmoniq {
namespace {

std::mutex& guard() {
  static std::mutex mutex;
  return mutex;
}

std::shared_ptr<HarmoniQClient>& current() {
  static std::shared_ptr<HarmoniQClient> instance;
  return instance;
}

std::shared_ptr<HarmoniQClient> build(const std::string& apiKey, const Backend& backend,
                                      LogLevel logLevel) {
  if (apiKey.find_first_not_of(" \t\r\n") == std::string::npos) throw MissingCredential();
  return std::make_shared<HarmoniQClient>(connect(apiKey, backend, logLevel, false));
}

std::shared_ptr<HarmoniQClient> defaultClient() {
  const std::lock_guard<std::mutex> lock(guard());
  if (!current()) {
    const char* key = std::getenv(kApiKeyVariable);
    current() = build(key ? key : "", planq(), LogLevel::Info);
  }
  return current();
}

}  // namespace

void configure(const std::string& apiKey, const Backend& backend, LogLevel logLevel) {
  auto instance = build(apiKey, backend, logLevel);
  const std::lock_guard<std::mutex> lock(guard());
  current() = std::move(instance);
}

void configure(HarmoniQClient client) {
  const std::lock_guard<std::mutex> lock(guard());
  current() = std::make_shared<HarmoniQClient>(std::move(client));
}

namespace execute {

RunOptions toRunOptions(const Options& options) {
  RunOptions out;
  out.shots = options.shots;
  out.service = options.computer;
  out.seed = options.seed;
  out.temperature = options.temperature;
  out.magneticFieldStability = options.magneticFieldStability;
  out.laserIntensityNoise = options.laserIntensityNoise;
  out.workspaceId = options.workspaceId;
  return out;
}

RunResult circuit(const QuantumCircuit& circuit, const Options& options) {
  return defaultClient()->run(circuit, toRunOptions(options));
}

}  // namespace execute
}  // namespace harmoniq
