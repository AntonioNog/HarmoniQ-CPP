#include "harmoniq/noise.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace harmoniq {
namespace {
double clamp(double value) {
  if (!std::isfinite(value)) return 0;
  return std::max(0.0, std::min(1.0, value));
}
}  // namespace

NoiseModel::NoiseModel(double depolarizingSingle, double depolarizingTwo,
                       double dephasing, double amplitudeDamping, double readoutError)
    : depolarizingSingle_(clamp(depolarizingSingle)),
      depolarizingTwo_(clamp(depolarizingTwo)),
      dephasing_(clamp(dephasing)),
      amplitudeDamping_(clamp(amplitudeDamping)),
      readoutError_(clamp(readoutError)) {}

NoiseModel NoiseModel::trappedIon(double temperature, double magneticFieldStability,
                                  double laserIntensityNoise,
                                  const TrappedIonCalibration& calibration) {
  const double instability = std::max(0.0, 1.0 - magneticFieldStability);
  return NoiseModel(
      std::max(0.0, laserIntensityNoise) * calibration.singleQubitErrorPerUnitLaserNoise,
      std::max(0.0, temperature) * calibration.twoQubitErrorPerMilliKelvin,
      instability * calibration.dephasingPerUnitInstability,
      calibration.amplitudeDampingPerGate, calibration.readoutError);
}

bool NoiseModel::isIdeal() const {
  return depolarizingSingle_ == 0 && depolarizingTwo_ == 0 && dephasing_ == 0 &&
         amplitudeDamping_ == 0 && readoutError_ == 0;
}

bool NoiseModel::affectsEvolution() const {
  return depolarizingSingle_ != 0 || depolarizingTwo_ != 0 || dephasing_ != 0 ||
         amplitudeDamping_ != 0;
}

std::string NoiseModel::toString() const {
  if (isIdeal()) return "NoiseModel.ideal";
  std::string out;
  const auto add = [&](const char* label, double value) {
    if (value == 0) return;
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "%s %.4f", label, value);
    if (!out.empty()) out += " · ";
    out += buffer;
  };
  add("despolarizante 1q", depolarizingSingle_);
  add("despolarizante 2q", depolarizingTwo_);
  add("desfase", dephasing_);
  add("amortiguamiento", amplitudeDamping_);
  add("lectura", readoutError_);
  return out;
}

}  // namespace harmoniq
