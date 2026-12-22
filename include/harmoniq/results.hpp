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

/** Computadoras de PlanQ, para `execute::circuit(c, {.computer = computer::kHopper})`. */
namespace computer {
inline constexpr const char* kHopper = "Hopper";
inline constexpr const char* kHermann = "Hermann";
inline constexpr const char* kHarriet = "Harriet";
}  // namespace computer

/** Parámetros de una ejecución. Los valores por omisión sirven casi siempre. */
struct RunOptions {
  /** Cuántas veces se repite el circuito. */
  std::size_t shots = 1024;
  /** En qué procesador se ejecuta. */
  std::optional<std::string> service;
  /** En qué base se mide. */
  std::string basis = "Z";
  /** Qué método de simulación pedir al servicio. */
  std::string method = "auto";
  /** Con qué prioridad se encola el trabajo. */
  std::string priority = "normal";
  /** Semilla para que el muestreo sea reproducible. */
  std::optional<long long> seed;
  /** Temperatura de la trampa, en milikelvin. */
  std::optional<double> temperature;
  /** Estabilidad del campo magnético, de 0 a 1. */
  std::optional<double> magneticFieldStability;
  /** Ruido de intensidad del láser, de 0 a 1. */
  std::optional<double> laserIntensityNoise;
  /** A qué espacio de trabajo se carga la ejecución. */
  std::optional<std::string> workspaceId;
  /** El modelo de ruido que se aplica al simular. */
  std::optional<NoiseModel> noise;
  /** Si se miden todos los cúbits cuando el circuito no mide nada. */
  bool autoMeasure = true;

  /** Modelo explícito, o el derivado de los parámetros físicos. */
  NoiseModel resolvedNoise() const;
};

/** Resultado de una ejecución. */
struct RunResult {
  /** Los conteos de la ejecución. */
  Counts counts;
  /** Cómo terminó la ejecución. */
  std::string status = "unknown";
  /** El identificador del trabajo en el servicio. */
  std::optional<std::string> jobId;
  /** En qué base se midió. */
  std::optional<std::string> measurementBasis;
  /** Cuándo respondió el servicio. */
  std::optional<std::string> timestamp;
  /** Lo que el servicio reportó de la máquina. */
  std::map<std::string, Json> systemInfo;
  /** Las estadísticas de hardware que reportó el servicio. */
  std::map<std::string, Json> hardwareStats;
  /** Lo que tardó, en segundos. */
  double elapsed = 0;

  /** El resultado más frecuente de la ejecución. */
  std::optional<std::string> mostLikely() const { return counts.mostLikely(); }
  /** Estado, trabajo e histograma de la ejecución. */
  std::string toString() const;
};

/** Costo estimado, sin cobrar. */
class CreditQuote {
 public:
  CreditQuote() = default;
  explicit CreditQuote(Json raw);

  /** La respuesta del servicio tal cual, por si trae más campos. */
  const Json& raw() const { return raw_; }
  /** Los créditos estimados, si el servicio los reportó. */
  std::optional<double> credits() const { return credits_; }
  /** El costo estimado en créditos. */
  std::string toString() const;

 private:
  Json raw_;
  std::optional<double> credits_;
};

}  // namespace harmoniq
