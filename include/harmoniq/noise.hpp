#pragma once

#include <string>

namespace harmoniq {

/**
 * Coeficientes que traducen parámetros físicos a probabilidades de error.
 * Son valores de calibración, no constantes de la naturaleza.
 */
struct TrappedIonCalibration {
  double dephasingPerUnitInstability = 0.05;
  double twoQubitErrorPerMilliKelvin = 0.002;
  double singleQubitErrorPerUnitLaserNoise = 0.02;
  double amplitudeDampingPerGate = 0;
  double readoutError = 0;
};

/** Canales que se aplican por compuerta, a cada cúbit que toca. */
class NoiseModel {
 public:
  NoiseModel() = default;
  NoiseModel(double depolarizingSingle, double depolarizingTwo, double dephasing,
             double amplitudeDamping, double readoutError);

  static NoiseModel ideal() { return NoiseModel(); }

  /**
   * Modelo derivado de los parámetros físicos de iones atrapados.
   * La traducción es la convención de HarmoniQ, calibrable; no reproduce
   * número por número el modelo de ningún backend remoto.
   */
  static NoiseModel trappedIon(double temperature = 0, double magneticFieldStability = 1,
                               double laserIntensityNoise = 0,
                               const TrappedIonCalibration& calibration = {});

  double depolarizingSingle() const { return depolarizingSingle_; }
  double depolarizingTwo() const { return depolarizingTwo_; }
  double dephasing() const { return dephasing_; }
  double amplitudeDamping() const { return amplitudeDamping_; }
  double readoutError() const { return readoutError_; }

  bool isIdeal() const;
  /** Si cambia el estado, hay que usar matriz de densidad. */
  bool affectsEvolution() const;

  std::string toString() const;

 private:
  double depolarizingSingle_ = 0;
  double depolarizingTwo_ = 0;
  double dephasing_ = 0;
  double amplitudeDamping_ = 0;
  double readoutError_ = 0;
};

}  // namespace harmoniq
