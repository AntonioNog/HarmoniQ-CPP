#include "harmoniq/counts.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <numeric>

namespace harmoniq {

std::size_t Counts::total() const {
  std::size_t sum = 0;
  for (const auto& [outcome, count] : values_) sum += count;
  return sum;
}

std::size_t Counts::count(const std::string& outcome) const {
  const auto found = values_.find(outcome);
  return found == values_.end() ? 0 : found->second;
}

double Counts::probability(const std::string& outcome) const {
  const std::size_t sum = total();
  return sum == 0 ? 0.0 : static_cast<double>(count(outcome)) / static_cast<double>(sum);
}

std::map<std::string, double> Counts::probabilities() const {
  std::map<std::string, double> out;
  const std::size_t sum = total();
  if (sum == 0) return out;
  for (const auto& [outcome, count] : values_) {
    out.emplace(outcome, static_cast<double>(count) / static_cast<double>(sum));
  }
  return out;
}

std::optional<std::string> Counts::mostLikely() const {
  if (values_.empty()) return std::nullopt;
  const auto best = std::max_element(
      values_.begin(), values_.end(),
      [](const auto& a, const auto& b) { return a.second < b.second; });
  return best->first;
}

std::vector<RankedOutcome> Counts::ranked() const {
  std::vector<RankedOutcome> out;
  out.reserve(values_.size());
  const std::size_t sum = total();
  for (const auto& [outcome, count] : values_) {
    out.push_back(RankedOutcome{outcome, count,
                          sum == 0 ? 0.0
                                   : static_cast<double>(count) / static_cast<double>(sum)});
  }
  std::sort(out.begin(), out.end(), [](const RankedOutcome& a, const RankedOutcome& b) {
    if (a.count != b.count) return a.count > b.count;
    return a.outcome < b.outcome;
  });
  return out;
}

std::optional<int> Counts::bit(Qubit qubit, const std::string& outcome) const {
  if (qubit >= outcome.size()) return std::nullopt;
  const char ch = outcome[qubit];
  if (ch != '0' && ch != '1') return std::nullopt;
  return ch - '0';
}

Counts Counts::marginal(const std::vector<Qubit>& qubits) const {
  std::map<std::string, std::size_t> out;
  for (const auto& [outcome, count] : values_) {
    std::string key;
    key.reserve(qubits.size());
    for (Qubit qubit : qubits) {
      key.push_back(qubit < outcome.size() ? outcome[qubit] : '0');
    }
    out[key] += count;
  }
  return Counts(std::move(out));
}

double Counts::expectationZ(Qubit qubit) const {
  const std::size_t sum = total();
  if (sum == 0) return 0;
  long long accumulated = 0;
  for (const auto& [outcome, count] : values_) {
    const auto value = bit(qubit, outcome);
    if (!value) continue;
    accumulated += (*value == 0 ? 1 : -1) * static_cast<long long>(count);
  }
  return static_cast<double>(accumulated) / static_cast<double>(sum);
}

double Counts::parity() const {
  const std::size_t sum = total();
  if (sum == 0) return 0;
  long long accumulated = 0;
  for (const auto& [outcome, count] : values_) {
    const auto ones = std::count(outcome.begin(), outcome.end(), '1');
    accumulated += (ones % 2 == 0 ? 1 : -1) * static_cast<long long>(count);
  }
  return static_cast<double>(accumulated) / static_cast<double>(sum);
}

double Counts::entropy() const {
  const std::size_t sum = total();
  if (sum == 0) return 0;
  double bits = 0;
  for (const auto& [outcome, count] : values_) {
    if (count == 0) continue;
    const double p = static_cast<double>(count) / static_cast<double>(sum);
    bits -= p * std::log2(p);
  }
  return bits;
}

std::string Counts::histogram(std::size_t width) const {
  const auto entries = ranked();
  if (entries.empty()) return "(sin resultados)";
  const std::size_t labelWidth =
      std::max_element(entries.begin(), entries.end(),
                       [](const RankedOutcome& a, const RankedOutcome& b) {
                         return a.outcome.size() < b.outcome.size();
                       })
          ->outcome.size();
  const double peak = entries.front().probability;
  std::string out;
  for (const auto& entry : entries) {
    const std::size_t filled =
        peak <= 0 ? 0 : static_cast<std::size_t>(std::round(entry.probability / peak * static_cast<double>(width)));
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), " %5.1f%% (%zu)", entry.probability * 100,
                  entry.count);
    out += entry.outcome + std::string(labelWidth - entry.outcome.size(), ' ') + " │";
    for (std::size_t i = 0; i < filled; ++i) out += "█";
    out += buffer;
    out.push_back('\n');
  }
  return out;
}

std::string Counts::toString() const {
  if (values_.empty()) return "Counts(vacío)";
  std::string out = "Counts(" + std::to_string(total()) + " disparos:";
  const auto entries = ranked();
  for (std::size_t i = 0; i < entries.size() && i < 4; ++i) {
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), " %s %.1f%%", entries[i].outcome.c_str(),
                  entries[i].probability * 100);
    out += buffer;
  }
  if (entries.size() > 4) out += " …";
  return out + ")";
}

}  // namespace harmoniq
