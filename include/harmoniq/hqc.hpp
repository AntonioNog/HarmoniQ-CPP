#pragma once

#include <map>
#include <optional>
#include <string>

#include "harmoniq/circuit.hpp"
#include "harmoniq/errors.hpp"
#include "harmoniq/noise.hpp"
#include "harmoniq/results.hpp"

namespace harmoniq {

/**
 * HQC: el formato nativo de HarmoniQ para circuitos.
 *
 * Dos serializaciones del mismo modelo, las dos sin pérdida: texto (.hqc)
 * para leer y editar a mano, JSON (.hqcj) para la web y las APIs. La
 * especificación completa está en HQC.md.
 */
inline constexpr int kHqcVersion = 1;

/** Archivo HQC mal formado, con línea y columna de lo que falló. */
class HqcError : public Error {
 public:
  HqcError(const std::string& message, std::size_t line = 0, std::size_t column = 0);

  /** La línea del archivo donde falló. */
  std::size_t line() const { return line_; }
  /** La columna dentro de esa línea. */
  std::size_t column() const { return column_; }
  /** Qué revisar para corregirlo. */
  std::string hint() const override {
    return "revisa esa posición del archivo contra la especificación de HQC";
  }

 private:
  std::size_t line_;
  std::size_t column_;
};

/** Lo que trae un archivo HQC: el circuito y, si venían, sus acompañantes. */
struct HqcDocument {
  /** El circuito que traía el archivo. */
  QuantumCircuit circuit;
  /** Las opciones de ejecución, si venían. */
  std::optional<RunOptions> run;
  /** El modelo de ruido, si venía. */
  std::optional<NoiseModel> noise;
  /** Los metadatos libres del archivo. */
  std::map<std::string, std::string> meta;
};

/** Texto del ángulo que vuelve al mismo doble, exacto. */
std::string formatAngle(double value);

/** Lee un ángulo en decimal o en notación de pi. */
double parseAngle(const std::string& text, std::size_t line = 0, std::size_t column = 0);

/** Serializa el circuito al texto .hqc. */
std::string toHqc(const QuantumCircuit& circuit,
                  const std::optional<RunOptions>& run = std::nullopt,
                  const std::optional<NoiseModel>& noise = std::nullopt,
                  const std::map<std::string, std::string>& meta = {});

/** Lee el texto .hqc y devuelve el circuito con lo que lo acompañe. */
HqcDocument fromHqc(const std::string& text);

/** Serializa el circuito al JSON .hqcj. */
std::string toHqcJson(const QuantumCircuit& circuit,
                      const std::optional<RunOptions>& run = std::nullopt,
                      const std::optional<NoiseModel>& noise = std::nullopt,
                      const std::map<std::string, std::string>& meta = {});

/** Lee el JSON .hqcj y devuelve el circuito con lo que lo acompañe. */
HqcDocument fromHqcJson(const std::string& text);

}  // namespace harmoniq
