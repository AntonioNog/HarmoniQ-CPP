#include "harmoniq/gates.hpp"

#include <map>
#include <set>
#include <utility>

namespace harmoniq {
namespace {

const std::set<std::string>& angleOne() {
  static const std::set<std::string> set = {gate::kRx, gate::kRy, gate::kRz,
                                            gate::kP, gate::kRxx, gate::kRyy,
                                            gate::kRzz, gate::kRzx};
  return set;
}

const std::set<std::string>& singleTarget() {
  static const std::set<std::string> set = {
      gate::kI,  gate::kX,    gate::kY,   gate::kZ,         gate::kH,
      gate::kS,  gate::kT,    gate::kSdg, gate::kTdg,       gate::kSx,
      gate::kSxdg, gate::kRx, gate::kRy,  gate::kRz,        gate::kP,
      gate::kU,  gate::kReset, gate::kMeasure, gate::kPhaseDisk, gate::kQ,
      gate::kCx, gate::kCcx,  gate::kRccx, gate::kRc3x};
  return set;
}

const std::set<std::string>& twoTarget() {
  static const std::set<std::string> set = {gate::kSwap, gate::kRxx, gate::kRyy,
                                            gate::kRzz, gate::kRzx, gate::kIswap,
                                            gate::kEcr};
  return set;
}

const std::set<std::string>& structural() {
  static const std::set<std::string> set = {gate::kBarrier, gate::kPhaseDisk,
                                            gate::kQ, gate::kControl,
                                            gate::kConditional};
  return set;
}

const std::set<std::string>& known() {
  static const std::set<std::string> set = {
      gate::kI,    gate::kX,     gate::kY,       gate::kZ,       gate::kH,
      gate::kS,    gate::kT,     gate::kSdg,     gate::kTdg,     gate::kSx,
      gate::kSxdg, gate::kRx,    gate::kRy,      gate::kRz,      gate::kP,
      gate::kU,    gate::kCx,    gate::kSwap,    gate::kRxx,     gate::kRzz,
      gate::kCcx,  gate::kRccx,  gate::kRc3x,    gate::kCmult,   gate::kBarrier,
      gate::kReset, gate::kMeasure, gate::kControl, gate::kConditional,
      gate::kPhaseDisk, gate::kQ, gate::kRyy, gate::kRzx, gate::kIswap, gate::kEcr};
  return set;
}

using Base = std::pair<std::string, std::size_t>;

const std::map<std::string, Base>& controlledNames() {
  static const std::map<std::string, Base> map = {
      {"cz", {gate::kZ, 1}},   {"cy", {gate::kY, 1}},   {"ch", {gate::kH, 1}},
      {"csx", {gate::kSx, 1}}, {"cp", {gate::kP, 1}},   {"crx", {gate::kRx, 1}},
      {"cry", {gate::kRy, 1}}, {"crz", {gate::kRz, 1}}, {"ccz", {gate::kZ, 2}},
      {"cswap", {gate::kSwap, 1}}};
  return map;
}

}  // namespace

std::string kindFromName(const std::string& name) {
  const auto found = controlledNames().find(name);
  return found == controlledNames().end() ? name : found->second.first;
}

std::string Gate::platformName() const {
  if (kind == gate::kX && controls.size() == 1) return gate::kCx;
  if (kind == gate::kX && controls.size() == 2) return gate::kCcx;
  for (const auto& [name, base] : controlledNames()) {
    if (base.first == kind && base.second == controls.size()) return name;
  }
  return kind;
}

std::size_t angleCount(const std::string& kind) {
  if (angleOne().count(kind)) return 1;
  if (kind == gate::kU) return 3;
  return 0;
}

std::size_t targetCount(const std::string& kind) {
  if (singleTarget().count(kind)) return 1;
  if (twoTarget().count(kind)) return 2;
  return 0;
}

bool isStructural(const std::string& kind) { return structural().count(kind) > 0; }

bool isKnownGate(const std::string& kind) { return known().count(kind) > 0; }

std::vector<Qubit> Gate::qubits() const {
  std::vector<Qubit> all = targets;
  all.insert(all.end(), controls.begin(), controls.end());
  return all;
}

}  // namespace harmoniq
