#pragma once

#include <map>
#include <optional>
#include <string>

#include "harmoniq/counts.hpp"
#include "harmoniq/json.hpp"
#include "harmoniq/noise.hpp"

namespace harmoniq {

/** Servicios conocidos. El campo es texto libre: uno nuevo funciona igual. */
namespace service {
inline constexpr const char* kCuriosity = "Curiosity";
inline constexpr const char* kDiscovery = "Discovery";
inline constexpr const char* kOpportunity = "Opportunity";
}  // namespace service

struct RunOptions {
  std::size_t shots = 1024;
  std::optional<std::string> service;
  std::string basis = "Z";
  std::string method = "auto";
  std::string priority = "normal";
  std::optional<long long> seed;
  std::optional<double> temperature;
  std::optional<double> magneticFieldStability;
  std::optional<double> laserIntensityNoise;
  std::optional<std::string> workspaceId;
  std::optional<NoiseModel> noise;
  bool autoMeasure = true;

  /** Modelo explícito, o el derivado de los parámetros físicos. */
  NoiseModel resolvedNoise() const;
};

struct RunResult {
  Counts counts;
  std::string status = "unknown";
  std::optional<std::string> jobId;
  std::optional<std::string> measurementBasis;
  std::optional<std::string> timestamp;
  std::map<std::string, Json> systemInfo;
  std::map<std::string, Json> hardwareStats;
  double elapsed = 0;

  std::optional<std::string> mostLikely() const { return counts.mostLikely(); }
  std::string toString() const;
};

/** Costo estimado, sin cobrar. */
class CreditQuote {
 public:
  CreditQuote() = default;
  explicit CreditQuote(Json raw);

  const Json& raw() const { return raw_; }
  std::optional<double> credits() const { return credits_; }
  std::string toString() const;

 private:
  Json raw_;
  std::optional<double> credits_;
};

}  // namespace harmoniq
