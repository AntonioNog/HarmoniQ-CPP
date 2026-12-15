#include "harmoniq/logging.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <iostream>

namespace harmoniq {
namespace {

const char* symbolFor(Outcome outcome) {
  switch (outcome) {
    case Outcome::Success: return "✓";
    case Outcome::Failure: return "✗";
    case Outcome::Warning: return "!";
    case Outcome::Neutral: return "·";
  }
  return "·";
}

std::string timestampNow() {
  using namespace std::chrono;
  const auto now = system_clock::now();
  const auto millis = duration_cast<milliseconds>(now.time_since_epoch()) % 1000;
  const std::time_t seconds = system_clock::to_time_t(now);
  std::tm utc{};
  gmtime_r(&seconds, &utc);
  char buffer[32];
  std::snprintf(buffer, sizeof(buffer), "%02d:%02d:%02d.%03d", utc.tm_hour, utc.tm_min,
                utc.tm_sec, static_cast<int>(millis.count()));
  return buffer;
}

std::string padded(std::string text, std::size_t width) {
  if (text.size() < width) text.append(width - text.size(), ' ');
  return text;
}

}  // namespace

void ConsoleLogger::log(const LogEvent& event) {
  if (level_ == LogLevel::Silent || event.level > level_) return;
  std::string head = prefix_;
  if (showsTimestamp_) head += " " + timestampNow();
  std::cout << head << " " << symbolFor(event.outcome) << " "
            << padded(event.category, 11) << " " << event.message << "\n";
  if (event.details.empty()) return;
  std::size_t width = 0;
  for (const auto& [key, value] : event.details) width = std::max(width, key.size());
  for (const auto& [key, value] : event.details) {
    std::cout << "    " << padded(key, width) << "  " << value << "\n";
  }
  std::cout.flush();
}

void MemoryLogger::log(const LogEvent& event) {
  if (level_ == LogLevel::Silent || event.level > level_) return;
  events_.push_back(event);
}

namespace {
void emit(Logger& logger, LogLevel level, Outcome outcome, const std::string& category,
          const std::string& message, Details details) {
  logger.log(LogEvent{level, outcome, category, message, std::move(details)});
}
}  // namespace

void success(Logger& logger, const std::string& category, const std::string& message,
             Details details, LogLevel level) {
  emit(logger, level, Outcome::Success, category, message, std::move(details));
}

void failure(Logger& logger, const std::string& category, const std::string& message,
             Details details) {
  emit(logger, LogLevel::Error, Outcome::Failure, category, message, std::move(details));
}

void warn(Logger& logger, const std::string& category, const std::string& message,
          Details details) {
  emit(logger, LogLevel::Warning, Outcome::Warning, category, message, std::move(details));
}

void note(Logger& logger, const std::string& category, const std::string& message,
          Details details, LogLevel level) {
  emit(logger, level, Outcome::Neutral, category, message, std::move(details));
}

std::string formatBytes(std::size_t count) {
  char buffer[32];
  if (count < 1024) {
    std::snprintf(buffer, sizeof(buffer), "%zu B", count);
    return buffer;
  }
  const double kilobytes = static_cast<double>(count) / 1024;
  if (kilobytes < 1024) std::snprintf(buffer, sizeof(buffer), "%.1f KB", kilobytes);
  else std::snprintf(buffer, sizeof(buffer), "%.1f MB", kilobytes / 1024);
  return buffer;
}

std::string formatDuration(double seconds) {
  char buffer[32];
  if (seconds < 1) std::snprintf(buffer, sizeof(buffer), "%d ms",
                                 static_cast<int>(std::lround(seconds * 1000)));
  else std::snprintf(buffer, sizeof(buffer), "%.2f s", seconds);
  return buffer;
}

}  // namespace harmoniq
