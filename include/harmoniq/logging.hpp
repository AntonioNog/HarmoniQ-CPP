#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace harmoniq {

/** Cada nivel incluye los anteriores. */
enum class LogLevel { Silent = 0, Error = 1, Warning = 2, Info = 3, Debug = 4, Trace = 5 };

/** Si un suceso salió bien, mal o es neutro. */
enum class Outcome { Success, Failure, Warning, Neutral };

/** Un suceso del registro: nivel, categoría, mensaje y detalles alineados. */
struct LogEvent {
  /** Nivel del suceso. */
  LogLevel level = LogLevel::Info;
  /** Si salió bien, mal o es neutro. */
  Outcome outcome = Outcome::Neutral;
  /** De qué parte de la librería viene. */
  std::string category;
  /** El mensaje, en una línea. */
  std::string message;
  /** Los detalles alineados que acompañan al mensaje. */
  std::vector<std::pair<std::string, std::string>> details;
};

/** El destino del registro. Implementa este tipo para el tuyo. */
class Logger {
 public:
  virtual ~Logger() = default;
  /** Recibe un suceso. Este es el método que implementa tu destino. */
  virtual void log(const LogEvent& event) = 0;
};

/** Imprime en consola, alineado y legible. */
class ConsoleLogger : public Logger {
 public:
  explicit ConsoleLogger(LogLevel level = LogLevel::Info, std::string prefix = "HarmoniQ",
                         bool showsTimestamp = true)
      : level_(level), prefix_(std::move(prefix)), showsTimestamp_(showsTimestamp) {}

  /** Imprime el suceso si su nivel entra en el configurado. */
  void log(const LogEvent& event) override;
  /** Hasta qué nivel se imprime; lo demás se descarta. */
  LogLevel level() const { return level_; }
  /** Cambia hasta qué nivel se imprime. */
  void setLevel(LogLevel level) { level_ = level; }

 private:
  LogLevel level_;
  std::string prefix_;
  bool showsTimestamp_;
};

/** No imprime nada. */
class SilentLogger : public Logger {
 public:
  /** Descarta el suceso. */
  void log(const LogEvent&) override {}
};

/** Guarda los sucesos para revisarlos o adjuntarlos a un reporte. */
class MemoryLogger : public Logger {
 public:
  explicit MemoryLogger(LogLevel level = LogLevel::Trace) : level_(level) {}

  /** Guarda el suceso en `events` si su nivel entra en el configurado. */
  void log(const LogEvent& event) override;
  /** Los sucesos guardados, en orden. */
  const std::vector<LogEvent>& events() const { return events_; }
  /** Vacía los sucesos guardados. */
  void clear() { events_.clear(); }

 private:
  LogLevel level_;
  std::vector<LogEvent> events_;
};

using Details = std::vector<std::pair<std::string, std::string>>;

/** Registra algo que salió bien. */
void success(Logger& logger, const std::string& category, const std::string& message,
             Details details = {}, LogLevel level = LogLevel::Info);
/** Registra un fallo, siempre en nivel ERROR. */
void failure(Logger& logger, const std::string& category, const std::string& message,
             Details details = {});
/** Registra una advertencia: no detuvo nada, pero conviene mirarla. */
void warn(Logger& logger, const std::string& category, const std::string& message,
          Details details = {});
/** Registra una nota neutra de seguimiento. */
void note(Logger& logger, const std::string& category, const std::string& message,
          Details details = {}, LogLevel level = LogLevel::Debug);

/** Un tamaño en bytes como texto legible: B, KB o MB. */
std::string formatBytes(std::size_t count);
/** Una duración en segundos como texto legible: ms o s. */
std::string formatDuration(double seconds);

}  // namespace harmoniq
