#pragma once

#include <string>

namespace harmoniq {

/**
 * Coeficientes que traducen parámetros físicos a probabilidades de error.
 * Son valores de calibración, no constantes de la naturaleza.
 */
struct TrappedIonCalibration {
  /** Desfase por unidad de inestabilidad del campo. */
  double dephasingPerUnitInstability = 0.05;
  /** Error de dos cúbits por milikelvin. */
  double twoQubitErrorPerMilliKelvin = 0.002;
  /** Error de un cúbit por unidad de ruido del láser. */
  double singleQubitErrorPerUnitLaserNoise = 0.02;
  /** Amortiguamiento de amplitud por compuerta. */
  double amplitudeDampingPerGate = 0;
  /** Error de lectura al medir. */
  double readoutError = 0;
};

/** Canales que se aplican por compuerta, a cada cúbit que toca. */
class NoiseModel {
 public:
  NoiseModel() = default;
  NoiseModel(double depolarizingSingle, double depolarizingTwo, double dephasing,
             double amplitudeDamping, double readoutError);

  /** Modelo sin ruido: la evolución queda exacta. */
  static NoiseModel ideal() { return NoiseModel(); }

  /**
   * Modelo derivado de los parámetros físicos de iones atrapados.
   * La traducción es la convención de HarmoniQ, calibrable; no reproduce
   * número por número el modelo de ningún backend remoto.
   */
  static NoiseModel trappedIon(double temperature = 0, double magneticFieldStability = 1,
                               double laserIntensityNoise = 0,
                               const TrappedIonCalibration& calibration = {});

  /** Error despolarizante por compuerta de un cúbit. */
  double depolarizingSingle() const { return depolarizingSingle_; }
  /** Error despolarizante por compuerta de dos cúbits. */
  double depolarizingTwo() const { return depolarizingTwo_; }
  /** Pérdida de fase por compuerta. */
  double dephasing() const { return dephasing_; }
  /** Amortiguamiento de amplitud: decaimiento hacia |0>. */
  double amplitudeDamping() const { return amplitudeDamping_; }
  /** Probabilidad de leer invertido un bit al medir. */
  double readoutError() const { return readoutError_; }

  /** Cierto si no hay ningún canal activo. */
  bool isIdeal() const;
  /** Si cambia el estado, hay que usar matriz de densidad. */
  bool affectsEvolution() const;

  /** Los canales activos, o «ideal» si no hay ninguno. */
  std::string toString() const;

 private:
  double depolarizingSingle_ = 0;
  double depolarizingTwo_ = 0;
  double dephasing_ = 0;
  double amplitudeDamping_ = 0;
  double readoutError_ = 0;
};

}  // namespace harmoniq
