#include "harmoniq/results.hpp"

#include <cstdio>

namespace harmoniq {

NoiseModel RunOptions::resolvedNoise() const {
  if (noise) return *noise;
  const bool physical = temperature || magneticFieldStability || laserIntensityNoise;
  if (!physical) return NoiseModel::ideal();
  return NoiseModel::trappedIon(temperature.value_or(0),
                                magneticFieldStability.value_or(1),
                                laserIntensityNoise.value_or(0));
}

std::string RunResult::toString() const {
  std::string out = "Estado: " + status + "\n";
  if (jobId) out += "Job: " + *jobId + "\n";
  out += counts.histogram();
  return out;
}

CreditQuote::CreditQuote(Json raw) : raw_(std::move(raw)) {
  for (const char* key : {"credits", "cost", "estimated_credits", "total_credits"}) {
    const Json& value = raw_[key];
    if (value.isNumber()) {
      credits_ = value.asNumber();
      break;
    }
  }
}

std::string CreditQuote::toString() const {
  if (!credits_) return "costo no reportado";
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "≈ %g créditos", *credits_);
  return buffer;
}

}  // namespace harmoniq
