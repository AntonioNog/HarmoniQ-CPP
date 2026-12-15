#pragma once

#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace harmoniq {

/** Cada nivel incluye los anteriores. */
enum class LogLevel { Silent = 0, Error = 1, Warning = 2, Info = 3, Debug = 4, Trace = 5 };

enum class Outcome { Success, Failure, Warning, Neutral };

struct LogEvent {
  LogLevel level = LogLevel::Info;
  Outcome outcome = Outcome::Neutral;
  std::string category;
  std::string message;
  std::vector<std::pair<std::string, std::string>> details;
};

class Logger {
 public:
  virtual ~Logger() = default;
  virtual void log(const LogEvent& event) = 0;
};

/** Imprime en consola, alineado y legible. */
class ConsoleLogger : public Logger {
 public:
  explicit ConsoleLogger(LogLevel level = LogLevel::Info, std::string prefix = "HarmoniQ",
                         bool showsTimestamp = true)
      : level_(level), prefix_(std::move(prefix)), showsTimestamp_(showsTimestamp) {}

  void log(const LogEvent& event) override;
  LogLevel level() const { return level_; }
  void setLevel(LogLevel level) { level_ = level; }

 private:
  LogLevel level_;
  std::string prefix_;
  bool showsTimestamp_;
};

class SilentLogger : public Logger {
 public:
  void log(const LogEvent&) override {}
};

/** Guarda los sucesos para revisarlos o adjuntarlos a un reporte. */
class MemoryLogger : public Logger {
 public:
  explicit MemoryLogger(LogLevel level = LogLevel::Trace) : level_(level) {}

  void log(const LogEvent& event) override;
  const std::vector<LogEvent>& events() const { return events_; }
  void clear() { events_.clear(); }

 private:
  LogLevel level_;
  std::vector<LogEvent> events_;
};

using Details = std::vector<std::pair<std::string, std::string>>;

void success(Logger& logger, const std::string& category, const std::string& message,
             Details details = {}, LogLevel level = LogLevel::Info);
void failure(Logger& logger, const std::string& category, const std::string& message,
             Details details = {});
void warn(Logger& logger, const std::string& category, const std::string& message,
          Details details = {});
void note(Logger& logger, const std::string& category, const std::string& message,
          Details details = {}, LogLevel level = LogLevel::Debug);

std::string formatBytes(std::size_t count);
std::string formatDuration(double seconds);

}  // namespace harmoniq
