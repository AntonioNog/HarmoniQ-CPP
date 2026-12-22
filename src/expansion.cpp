#include "harmoniq/expansion.hpp"

namespace harmoniq {
namespace {

using Gates = std::vector<Gate>;

void add(Gates& out, const Gates& more) { out.insert(out.end(), more.begin(), more.end()); }

Gates relativeToffoliTail(Qubit a, Qubit b, Qubit t) {
  return {Gate(gate::kCx, {t}, {a}), Gate(gate::kT, {t}), Gate(gate::kCx, {t}, {b}),
          Gate(gate::kTdg, {t})};
}

}  // namespace

Gates expand(const Gate& g) {
  const auto& k = g.kind;
  if (g.targets.empty()) return {g};
  const Qubit a = g.targets[0];
  const Qubit b = g.targets.size() > 1 ? g.targets[1] : a;

  if (k == gate::kSwap && !g.controls.empty()) {
    auto controls = g.controls;
    controls.push_back(a);
    return {Gate(gate::kCx, {a}, {b}), Gate(gate::kX, {b}, controls),
            Gate(gate::kCx, {a}, {b})};
  }
  if (k == gate::kRyy) {
    return {Gate(gate::kSdg, {a}), Gate(gate::kSdg, {b}),
            Gate(gate::kRxx, {a, b}, {}, g.angles), Gate(gate::kS, {a}),
            Gate(gate::kS, {b})};
  }
  if (k == gate::kRzx) {
    return {Gate(gate::kH, {b}), Gate(gate::kRzz, {a, b}, {}, g.angles),
            Gate(gate::kH, {b})};
  }
  if (k == gate::kIswap) {
    Gates out = {Gate(gate::kRxx, {a, b}, {}, {-kPi / 2})};
    add(out, expand(Gate(gate::kRyy, {a, b}, {}, {-kPi / 2})));
    return out;
  }
  if (k == gate::kEcr) {
    Gates out = expand(Gate(gate::kRzx, {a, b}, {}, {kPi / 4}));
    out.push_back(Gate(gate::kX, {a}));
    add(out, expand(Gate(gate::kRzx, {a, b}, {}, {-kPi / 4})));
    return out;
  }
  if (k == gate::kRccx && g.controls.size() == 2) {
    Gates out = {Gate(gate::kH, {a}), Gate(gate::kT, {a}),
                 Gate(gate::kCx, {a}, {g.controls[1]}), Gate(gate::kTdg, {a})};
    add(out, relativeToffoliTail(g.controls[0], g.controls[1], a));
    out.push_back(Gate(gate::kH, {a}));
    return out;
  }
  if (k == gate::kRc3x && g.controls.size() == 3) {
    const Gates side = {Gate(gate::kH, {a}), Gate(gate::kT, {a}),
                        Gate(gate::kCx, {a}, {g.controls[2]}), Gate(gate::kTdg, {a}),
                        Gate(gate::kH, {a})};
    const Gates middle = relativeToffoliTail(g.controls[0], g.controls[1], a);
    Gates out = side;
    add(out, middle);
    add(out, middle);
    add(out, side);
    return out;
  }
  return {g};
}

Gates expandForQASM(const Gate& g) {
  const auto& k = g.kind;
  if (g.controls.size() == 1 && g.targets.size() == 1) {
    const Qubit t = g.targets[0];
    if (k == gate::kSx) {
      return {Gate(gate::kH, {t}), Gate(gate::kP, {t}, g.controls, {kPi / 2}),
              Gate(gate::kH, {t})};
    }
    if (k == gate::kRx) {
      return {Gate(gate::kH, {t}), Gate(gate::kRz, {t}, g.controls, g.angles),
              Gate(gate::kH, {t})};
    }
    if (k == gate::kRy) {
      const double half = g.angles.at(0) / 2;
      return {Gate(gate::kRy, {t}, {}, {half}), Gate(gate::kCx, {t}, g.controls),
              Gate(gate::kRy, {t}, {}, {-half}), Gate(gate::kCx, {t}, g.controls)};
    }
  }
  if (g.controls.size() == 2 && k == gate::kZ) {
    const Qubit t = g.targets.at(0);
    return {Gate(gate::kH, {t}), Gate(gate::kCcx, {t}, g.controls), Gate(gate::kH, {t})};
  }
  return expand(g);
}

}  // namespace harmoniq
