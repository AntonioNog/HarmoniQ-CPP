#include "harmoniq/simulator.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <map>
#include <random>
#include <set>

#include "harmoniq/errors.hpp"
#include "harmoniq/expansion.hpp"

namespace harmoniq {
namespace {

constexpr double kInvRoot2 = 0.70710678118654752440;

/** Matriz 2x2 como [re00,im00, re01,im01, re10,im10, re11,im11]. */
using Matrix2 = std::array<double, 8>;

std::optional<Matrix2> matrixFor(const Gate& g) {
  const auto angle = [&](std::size_t index) {
    return index < g.angles.size() ? g.angles[index] : 0.0;
  };
  const std::string& k = g.kind;
  if (k == gate::kI) return Matrix2{1, 0, 0, 0, 0, 0, 1, 0};
  if (k == gate::kX) return Matrix2{0, 0, 1, 0, 1, 0, 0, 0};
  if (k == gate::kY) return Matrix2{0, 0, 0, -1, 0, 1, 0, 0};
  if (k == gate::kZ) return Matrix2{1, 0, 0, 0, 0, 0, -1, 0};
  if (k == gate::kH) return Matrix2{kInvRoot2, 0, kInvRoot2, 0, kInvRoot2, 0, -kInvRoot2, 0};
  if (k == gate::kS) return Matrix2{1, 0, 0, 0, 0, 0, 0, 1};
  if (k == gate::kSdg) return Matrix2{1, 0, 0, 0, 0, 0, 0, -1};
  if (k == gate::kT) {
    return Matrix2{1, 0, 0, 0, 0, 0, std::cos(kPi / 4), std::sin(kPi / 4)};
  }
  if (k == gate::kTdg) {
    return Matrix2{1, 0, 0, 0, 0, 0, std::cos(-kPi / 4), std::sin(-kPi / 4)};
  }
  if (k == gate::kSx) return Matrix2{0.5, 0.5, 0.5, -0.5, 0.5, -0.5, 0.5, 0.5};
  if (k == gate::kSxdg) return Matrix2{0.5, -0.5, 0.5, 0.5, 0.5, 0.5, 0.5, -0.5};
  if (k == gate::kRx) {
    const double t = angle(0);
    return Matrix2{std::cos(t / 2), 0, 0, -std::sin(t / 2),
                   0, -std::sin(t / 2), std::cos(t / 2), 0};
  }
  if (k == gate::kRy) {
    const double t = angle(0);
    return Matrix2{std::cos(t / 2), 0, -std::sin(t / 2), 0,
                   std::sin(t / 2), 0, std::cos(t / 2), 0};
  }
  if (k == gate::kRz) {
    const double t = angle(0);
    return Matrix2{std::cos(-t / 2), std::sin(-t / 2), 0, 0,
                   0, 0, std::cos(t / 2), std::sin(t / 2)};
  }
  if (k == gate::kP) {
    const double l = angle(0);
    return Matrix2{1, 0, 0, 0, 0, 0, std::cos(l), std::sin(l)};
  }
  if (k == gate::kU) {
    const double theta = angle(0);
    const double phi = angle(1);
    const double lambda = angle(2);
    const double co = std::cos(theta / 2);
    const double si = std::sin(theta / 2);
    return Matrix2{co, 0,
                   -std::cos(lambda) * si, -std::sin(lambda) * si,
                   std::cos(phi) * si, std::sin(phi) * si,
                   std::cos(phi + lambda) * co, std::sin(phi + lambda) * co};
  }
  return std::nullopt;
}

const Matrix2& gateX() {
  static const Matrix2 matrix = *matrixFor(Gate(gate::kX, {0}));
  return matrix;
}
const Matrix2& gateH() {
  static const Matrix2 matrix = *matrixFor(Gate(gate::kH, {0}));
  return matrix;
}
const Matrix2& gateSdg() {
  static const Matrix2 matrix = *matrixFor(Gate(gate::kSdg, {0}));
  return matrix;
}

bool skippable(const std::string& kind) {
  return kind == gate::kBarrier || kind == gate::kPhaseDisk || kind == gate::kQ ||
         kind == gate::kMeasure || kind == gate::kControl || kind == gate::kConditional;
}

std::size_t bitMask(std::size_t n, Qubit qubit) {
  return std::size_t{1} << (n - 1 - qubit);
}

struct Pairs {
  std::vector<std::size_t> low;
  std::size_t mask = 0;
};

Pairs pairsFor(std::size_t n, Qubit target, const std::vector<Qubit>& controls) {
  Pairs out;
  out.mask = bitMask(n, target);
  std::size_t controlMask = 0;
  for (Qubit c : controls) controlMask |= bitMask(n, c);
  const std::size_t size = std::size_t{1} << n;
  out.low.reserve(size / 2);
  for (std::size_t i = 0; i < size; ++i) {
    if ((i & out.mask) == 0 && (i & controlMask) == controlMask) out.low.push_back(i);
  }
  return out;
}

void applyState(std::vector<double>& re, std::vector<double>& im, const Matrix2& m,
                std::size_t n, Qubit target, const std::vector<Qubit>& controls = {}) {
  const Pairs pairs = pairsFor(n, target, controls);
  const double a0r = m[0], a0i = m[1], a1r = m[2], a1i = m[3];
  const double a2r = m[4], a2i = m[5], a3r = m[6], a3i = m[7];
  for (std::size_t i : pairs.low) {
    const std::size_t j = i | pairs.mask;
    const double lr = re[i], li = im[i], hr = re[j], hi = im[j];
    re[i] = a0r * lr - a0i * li + a1r * hr - a1i * hi;
    im[i] = a0r * li + a0i * lr + a1r * hi + a1i * hr;
    re[j] = a2r * lr - a2i * li + a3r * hr - a3i * hi;
    im[j] = a2r * li + a2i * lr + a3r * hi + a3i * hr;
  }
}

void swapState(std::vector<double>& re, std::vector<double>& im, std::size_t n, Qubit a,
               Qubit b) {
  const std::size_t ma = bitMask(n, a);
  const std::size_t mb = bitMask(n, b);
  for (std::size_t i = 0; i < re.size(); ++i) {
    if ((i & ma) != 0 && (i & mb) == 0) {
      const std::size_t j = (i & ~ma) | mb;
      std::swap(re[i], re[j]);
      std::swap(im[i], im[j]);
    }
  }
}

void rzzState(std::vector<double>& re, std::vector<double>& im, std::size_t n, Qubit a,
              Qubit b, double theta) {
  const std::size_t ma = bitMask(n, a);
  const std::size_t mb = bitMask(n, b);
  for (std::size_t i = 0; i < re.size(); ++i) {
    const double sign = ((i & ma) != 0 ? -1.0 : 1.0) * ((i & mb) != 0 ? -1.0 : 1.0);
    const double angle = -theta / 2 * sign;
    const double cr = std::cos(angle);
    const double ci = std::sin(angle);
    const double r = re[i];
    const double m = im[i];
    re[i] = r * cr - m * ci;
    im[i] = r * ci + m * cr;
  }
}

void resetState(std::vector<double>& re, std::vector<double>& im, std::size_t n,
                Qubit qubit) {
  const std::size_t mask = bitMask(n, qubit);
  double p0 = 0;
  for (std::size_t i = 0; i < re.size(); ++i) {
    if ((i & mask) == 0) p0 += re[i] * re[i] + im[i] * im[i];
  }
  if (p0 < 1e-12) {
    applyState(re, im, gateX(), n, qubit);
    return;
  }
  const double scale = std::sqrt(p0);
  for (std::size_t i = 0; i < re.size(); ++i) {
    if (i & mask) {
      re[i] = 0;
      im[i] = 0;
    } else {
      re[i] /= scale;
      im[i] /= scale;
    }
  }
}

void applyDensity(std::vector<double>& re, std::vector<double>& im, const Matrix2& m,
                  std::size_t n, Qubit target, const std::vector<Qubit>& controls = {}) {
  const std::size_t dim = std::size_t{1} << n;
  const Pairs pairs = pairsFor(n, target, controls);
  const double a0r = m[0], a0i = m[1], a1r = m[2], a1i = m[3];
  const double a2r = m[4], a2i = m[5], a3r = m[6], a3i = m[7];

  // Izquierda: M ρ
  for (std::size_t r : pairs.low) {
    const std::size_t rh = r | pairs.mask;
    for (std::size_t col = 0; col < dim; ++col) {
      const std::size_t i = r * dim + col;
      const std::size_t j = rh * dim + col;
      const double lr = re[i], li = im[i], hr = re[j], hi = im[j];
      re[i] = a0r * lr - a0i * li + a1r * hr - a1i * hi;
      im[i] = a0r * li + a0i * lr + a1r * hi + a1i * hr;
      re[j] = a2r * lr - a2i * li + a3r * hr - a3i * hi;
      im[j] = a2r * li + a2i * lr + a3r * hi + a3i * hr;
    }
  }
  // Derecha: ρ M†  (conjugados)
  for (std::size_t row = 0; row < dim; ++row) {
    const std::size_t base = row * dim;
    for (std::size_t c : pairs.low) {
      const std::size_t ch = c | pairs.mask;
      const std::size_t i = base + c;
      const std::size_t j = base + ch;
      const double lr = re[i], li = im[i], hr = re[j], hi = im[j];
      re[i] = lr * a0r + li * a0i + hr * a1r + hi * a1i;
      im[i] = li * a0r - lr * a0i + hi * a1r - hr * a1i;
      re[j] = lr * a2r + li * a2i + hr * a3r + hi * a3i;
      im[j] = li * a2r - lr * a2i + hi * a3r - hr * a3i;
    }
  }
}

/**
 * Aplica un canal de un cúbit en una pasada sobre sus cuatro bloques.
 * En forma cerrada: nada de operadores de Kraus ni copias del estado.
 */
template <typename Transform>
void transformBlocks(std::vector<double>& re, std::vector<double>& im, std::size_t n,
                     Qubit qubit, Transform transform) {
  const std::size_t dim = std::size_t{1} << n;
  const std::size_t mask = bitMask(n, qubit);
  for (std::size_t row = 0; row < dim; ++row) {
    if (row & mask) continue;
    const std::size_t rowHigh = row | mask;
    for (std::size_t col = 0; col < dim; ++col) {
      if (col & mask) continue;
      const std::size_t colHigh = col | mask;
      const std::size_t i00 = row * dim + col;
      const std::size_t i01 = row * dim + colHigh;
      const std::size_t i10 = rowHigh * dim + col;
      const std::size_t i11 = rowHigh * dim + colHigh;
      transform(re[i00], im[i00], re[i01], im[i01], re[i10], im[i10], re[i11], im[i11]);
    }
  }
}

void depolarizing(std::vector<double>& re, std::vector<double>& im, std::size_t n,
                  Qubit qubit, double p) {
  if (p <= 0) return;
  const double keep = 1 - (2 * p) / 3;
  const double exchange = (2 * p) / 3;
  const double coherence = 1 - (4 * p) / 3;
  transformBlocks(re, im, n, qubit,
                  [&](double& r00, double& i00, double& r01, double& i01, double& r10,
                      double& i10, double& r11, double& i11) {
                    const double n00r = r00 * keep + r11 * exchange;
                    const double n00i = i00 * keep + i11 * exchange;
                    const double n11r = r11 * keep + r00 * exchange;
                    const double n11i = i11 * keep + i00 * exchange;
                    r00 = n00r; i00 = n00i;
                    r01 *= coherence; i01 *= coherence;
                    r10 *= coherence; i10 *= coherence;
                    r11 = n11r; i11 = n11i;
                  });
}

void dephasing(std::vector<double>& re, std::vector<double>& im, std::size_t n,
               Qubit qubit, double p) {
  if (p <= 0) return;
  const double factor = 1 - 2 * p;
  transformBlocks(re, im, n, qubit,
                  [&](double&, double&, double& r01, double& i01, double& r10,
                      double& i10, double&, double&) {
                    r01 *= factor; i01 *= factor;
                    r10 *= factor; i10 *= factor;
                  });
}

void amplitudeDamping(std::vector<double>& re, std::vector<double>& im, std::size_t n,
                      Qubit qubit, double gamma) {
  if (gamma <= 0) return;
  const double keep = std::sqrt(1 - gamma);
  transformBlocks(re, im, n, qubit,
                  [&](double& r00, double& i00, double& r01, double& i01, double& r10,
                      double& i10, double& r11, double& i11) {
                    r00 += r11 * gamma;
                    i00 += i11 * gamma;
                    r01 *= keep; i01 *= keep;
                    r10 *= keep; i10 *= keep;
                    r11 *= (1 - gamma);
                    i11 *= (1 - gamma);
                  });
}

void resetDensity(std::vector<double>& re, std::vector<double>& im, std::size_t n,
                  Qubit qubit) {
  transformBlocks(re, im, n, qubit,
                  [](double& r00, double& i00, double& r01, double& i01, double& r10,
                     double& i10, double& r11, double& i11) {
                    r00 += r11;
                    i00 += i11;
                    r01 = i01 = r10 = i10 = r11 = i11 = 0;
                  });
}

void applyNoise(std::vector<double>& re, std::vector<double>& im, std::size_t n,
                const NoiseModel& noise, const std::vector<Qubit>& qubits, bool multi) {
  const double depolarizingRate = multi ? noise.depolarizingTwo() : noise.depolarizingSingle();
  for (Qubit qubit : qubits) {
    depolarizing(re, im, n, qubit, depolarizingRate);
    dephasing(re, im, n, qubit, noise.dephasing());
    amplitudeDamping(re, im, n, qubit, noise.amplitudeDamping());
  }
}

void swapDensity(std::vector<double>& re, std::vector<double>& im, std::size_t n, Qubit a,
                 Qubit b) {
  const std::size_t dim = std::size_t{1} << n;
  const std::size_t ma = bitMask(n, a);
  const std::size_t mb = bitMask(n, b);
  std::vector<std::size_t> perm(dim);
  for (std::size_t i = 0; i < dim; ++i) {
    const bool hasA = (i & ma) != 0;
    const bool hasB = (i & mb) != 0;
    perm[i] = hasA == hasB ? i : (hasA ? (i & ~ma) | mb : (i & ~mb) | ma);
  }
  std::vector<double> outRe(re.size(), 0.0);
  std::vector<double> outIm(im.size(), 0.0);
  for (std::size_t row = 0; row < dim; ++row) {
    for (std::size_t col = 0; col < dim; ++col) {
      outRe[perm[row] * dim + perm[col]] = re[row * dim + col];
      outIm[perm[row] * dim + perm[col]] = im[row * dim + col];
    }
  }
  re.swap(outRe);
  im.swap(outIm);
}

void rzzDensity(std::vector<double>& re, std::vector<double>& im, std::size_t n, Qubit a,
                Qubit b, double theta) {
  const std::size_t dim = std::size_t{1} << n;
  const std::size_t ma = bitMask(n, a);
  const std::size_t mb = bitMask(n, b);
  std::vector<double> phaseRe(dim);
  std::vector<double> phaseIm(dim);
  for (std::size_t i = 0; i < dim; ++i) {
    const double sign = ((i & ma) != 0 ? -1.0 : 1.0) * ((i & mb) != 0 ? -1.0 : 1.0);
    const double angle = -theta / 2 * sign;
    phaseRe[i] = std::cos(angle);
    phaseIm[i] = std::sin(angle);
  }
  for (std::size_t row = 0; row < dim; ++row) {
    for (std::size_t col = 0; col < dim; ++col) {
      // phase(row) * conj(phase(col))
      const double fr = phaseRe[row] * phaseRe[col] + phaseIm[row] * phaseIm[col];
      const double fi = phaseIm[row] * phaseRe[col] - phaseRe[row] * phaseIm[col];
      const std::size_t index = row * dim + col;
      const double r = re[index];
      const double m = im[index];
      re[index] = r * fr - m * fi;
      im[index] = r * fi + m * fr;
    }
  }
}

void checkCircuit(const QuantumCircuit& circuit, std::size_t limit) {
  circuit.validate();
  if (circuit.qubitCount() > limit) throw TooManyQubits(circuit.qubitCount(), limit);
}

std::vector<Gate> expanded(const QuantumCircuit& circuit) {
  std::vector<Gate> all;
  for (const auto& placed : circuit.placedGates()) {
    for (auto& part : expand(placed.gate)) all.push_back(std::move(part));
  }
  return all;
}

void gateDensity(std::vector<double>& re, std::vector<double>& im, std::size_t n,
                 const Gate& g) {
  const std::string& k = g.kind;
  if (k == gate::kSwap) {
    swapDensity(re, im, n, g.targets[0], g.targets[1]);
  } else if (k == gate::kRzz) {
    rzzDensity(re, im, n, g.targets[0], g.targets[1], g.angles[0]);
  } else if (k == gate::kRxx) {
    for (Qubit target : g.targets) applyDensity(re, im, gateH(), n, target);
    rzzDensity(re, im, n, g.targets[0], g.targets[1], g.angles[0]);
    for (Qubit target : g.targets) applyDensity(re, im, gateH(), n, target);
  } else if (k == gate::kCx || k == gate::kCcx) {
    applyDensity(re, im, gateX(), n, g.targets[0], g.controls);
  } else {
    const auto matrix = matrixFor(g);
    if (!matrix) throw UnsupportedInSimulator(k);
    applyDensity(re, im, *matrix, n, g.targets[0], g.controls);
  }
}

std::pair<std::vector<double>, std::vector<double>> evolveState(
    const QuantumCircuit& circuit) {
  const std::size_t n = circuit.qubitCount();
  const std::size_t size = std::size_t{1} << n;
  std::vector<double> re(size, 0.0);
  std::vector<double> im(size, 0.0);
  re[0] = 1;

  for (const Gate& g : expanded(circuit)) {
    const std::string& k = g.kind;
    if (skippable(k)) continue;
    if (k == gate::kReset) { resetState(re, im, n, g.targets[0]); continue; }
    if (k == gate::kSwap) { swapState(re, im, n, g.targets[0], g.targets[1]); continue; }
    if (k == gate::kRzz) {
      rzzState(re, im, n, g.targets[0], g.targets[1], g.angles[0]);
      continue;
    }
    if (k == gate::kRxx) {
      const Qubit a = g.targets[0];
      const Qubit b = g.targets[1];
      applyState(re, im, gateH(), n, a);
      applyState(re, im, gateH(), n, b);
      rzzState(re, im, n, a, b, g.angles[0]);
      applyState(re, im, gateH(), n, a);
      applyState(re, im, gateH(), n, b);
      continue;
    }
    if (k == gate::kCx || k == gate::kCcx) {
      applyState(re, im, gateX(), n, g.targets[0], g.controls);
      continue;
    }
    const auto matrix = matrixFor(g);
    if (!matrix) throw UnsupportedInSimulator(k);
    applyState(re, im, *matrix, n, g.targets[0], g.controls);
  }
  return {std::move(re), std::move(im)};
}

std::pair<std::vector<double>, std::vector<double>> evolveDensity(
    const QuantumCircuit& circuit, const NoiseModel& noise) {
  const std::size_t n = circuit.qubitCount();
  const std::size_t dim = std::size_t{1} << n;
  std::vector<double> re(dim * dim, 0.0);
  std::vector<double> im(dim * dim, 0.0);
  re[0] = 1;

  for (const auto& placed : circuit.placedGates()) {
    const Gate& g = placed.gate;
    if (skippable(g.kind)) continue;
    if (g.kind == gate::kReset) { resetDensity(re, im, n, g.targets[0]); continue; }

    for (const Gate& part : expand(g)) gateDensity(re, im, n, part);

    const auto touched = g.qubits();
    if (!touched.empty()) applyNoise(re, im, n, noise, touched, touched.size() >= 2);
  }
  return {std::move(re), std::move(im)};
}

std::vector<Qubit> measuredQubits(const QuantumCircuit& circuit) {
  std::set<Qubit> unique;
  for (const auto& measurement : circuit.measurements()) {
    unique.insert(measurement.qubits.begin(), measurement.qubits.end());
  }
  return {unique.begin(), unique.end()};
}

template <typename Apply>
void rotate(Apply apply, const QuantumCircuit& circuit, const std::string& basis) {
  if (basis == "Z") return;
  for (Qubit qubit : measuredQubits(circuit)) {
    if (basis == "Y") apply(gateSdg(), qubit);
    apply(gateH(), qubit);
  }
}

}  // namespace

double Mulberry32::operator()() {
  state_ += 0x6D2B79F5u;
  const std::uint32_t a = state_;
  std::uint32_t t = (a ^ (a >> 15)) * (1u | a);
  t = (t + ((t ^ (t >> 7)) * (61u | t))) ^ t;
  return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
}

std::string label(std::size_t index, std::size_t width) {
  std::string out(width, '0');
  for (std::size_t i = 0; i < width; ++i) {
    if (index & (std::size_t{1} << (width - 1 - i))) out[i] = '1';
  }
  return out;
}

std::vector<double> Statevector::probabilities() const {
  std::vector<double> out(re_.size());
  for (std::size_t i = 0; i < out.size(); ++i) out[i] = re_[i] * re_[i] + im_[i] * im_[i];
  return out;
}

std::optional<Amplitude> Statevector::amplitude(const std::string& basisState) const {
  if (basisState.size() != qubitCount_) return std::nullopt;
  std::size_t index = 0;
  for (char ch : basisState) {
    if (ch != '0' && ch != '1') return std::nullopt;
    index = (index << 1) | static_cast<std::size_t>(ch - '0');
  }
  return Amplitude{re_[index], im_[index]};
}

double Statevector::probability(const std::string& basisState) const {
  const auto a = amplitude(basisState);
  return a ? a->re * a->re + a->im * a->im : 0.0;
}

double Statevector::probabilityOfOne(Qubit qubit) const {
  const std::size_t mask = bitMask(qubitCount_, qubit);
  double total = 0;
  for (std::size_t i = 0; i < re_.size(); ++i) {
    if (i & mask) total += re_[i] * re_[i] + im_[i] * im_[i];
  }
  return total;
}

BlochVector Statevector::bloch(Qubit qubit) const {
  const std::size_t mask = bitMask(qubitCount_, qubit);
  BlochVector out;
  for (std::size_t i = 0; i < re_.size(); ++i) {
    if (i & mask) continue;
    const std::size_t j = i | mask;
    // rho01 = a0 * conj(a1)
    const double re = re_[i] * re_[j] + im_[i] * im_[j];
    const double im = im_[i] * re_[j] - re_[i] * im_[j];
    out.x += 2 * re;
    out.y += -2 * im;
    out.z += (re_[i] * re_[i] + im_[i] * im_[i]) - (re_[j] * re_[j] + im_[j] * im_[j]);
  }
  return out;
}

double Statevector::norm() const {
  double total = 0;
  for (std::size_t i = 0; i < re_.size(); ++i) total += re_[i] * re_[i] + im_[i] * im_[i];
  return total;
}

std::string Statevector::toString() const {
  std::string out;
  for (std::size_t i = 0; i < re_.size(); ++i) {
    const double p = re_[i] * re_[i] + im_[i] * im_[i];
    if (p <= 1e-10) continue;
    char buffer[96];
    std::snprintf(buffer, sizeof(buffer), "|%s⟩  %.4f%s%.4fi",
                  label(i, qubitCount_).c_str(), re_[i], im_[i] >= 0 ? "+" : "", im_[i]);
    if (!out.empty()) out.push_back('\n');
    out += buffer;
  }
  return out.empty() ? "(estado vacío)" : out;
}

Amplitude DensityMatrix::at(std::size_t row, std::size_t column) const {
  const std::size_t index = row * dimension_ + column;
  return Amplitude{re_[index], im_[index]};
}

std::vector<double> DensityMatrix::probabilities() const {
  std::vector<double> out(dimension_);
  for (std::size_t i = 0; i < dimension_; ++i) out[i] = re_[i * dimension_ + i];
  return out;
}

double DensityMatrix::probability(const std::string& basisState) const {
  if (basisState.size() != qubitCount_) return 0;
  std::size_t index = 0;
  for (char ch : basisState) {
    if (ch != '0' && ch != '1') return 0;
    index = (index << 1) | static_cast<std::size_t>(ch - '0');
  }
  return re_[index * dimension_ + index];
}

double DensityMatrix::trace() const {
  double total = 0;
  for (std::size_t i = 0; i < dimension_; ++i) total += re_[i * dimension_ + i];
  return total;
}

double DensityMatrix::purity() const {
  double total = 0;
  for (std::size_t i = 0; i < re_.size(); ++i) total += re_[i] * re_[i] + im_[i] * im_[i];
  return total;
}

bool DensityMatrix::isPure(double tolerance) const {
  return std::fabs(purity() - 1) < tolerance;
}

BlochVector DensityMatrix::bloch(Qubit qubit) const {
  const std::size_t mask = bitMask(qubitCount_, qubit);
  double r00 = 0, r11 = 0, re01 = 0, im01 = 0;
  for (std::size_t i = 0; i < dimension_; ++i) {
    if (i & mask) continue;
    const std::size_t j = i | mask;
    r00 += re_[i * dimension_ + i];
    r11 += re_[j * dimension_ + j];
    re01 += re_[i * dimension_ + j];
    im01 += im_[i * dimension_ + j];
  }
  return BlochVector{2 * re01, -2 * im01, r00 - r11};
}

std::string DensityMatrix::toString() const {
  char head[96];
  std::snprintf(head, sizeof(head), "pureza %.4f · traza %.4f", purity(), trace());
  std::string out = head;
  const auto probs = probabilities();
  for (std::size_t i = 0; i < probs.size(); ++i) {
    if (probs[i] <= 1e-9) continue;
    char buffer[64];
    std::snprintf(buffer, sizeof(buffer), "|%s⟩  %.4f", label(i, qubitCount_).c_str(),
                  probs[i]);
    out += "\n";
    out += buffer;
  }
  return out;
}

Statevector LocalSimulator::statevector(const QuantumCircuit& circuit) const {
  checkCircuit(circuit, kMaxQubits);
  auto [re, im] = evolveState(circuit);
  return Statevector(std::move(re), std::move(im), circuit.qubitCount());
}

DensityMatrix LocalSimulator::densityMatrix(const QuantumCircuit& circuit,
                                            const NoiseModel& noise) const {
  checkCircuit(circuit, kMaxNoisyQubits);
  auto [re, im] = evolveDensity(circuit, noise);
  return DensityMatrix(std::move(re), std::move(im), circuit.qubitCount());
}

Counts LocalSimulator::sample(const std::vector<double>& probabilities,
                              const QuantumCircuit& circuit, std::size_t shots,
                              double readoutError) const {
  std::map<Clbit, Qubit> qubitForBit;
  for (const auto& measurement : circuit.measurements()) {
    for (std::size_t i = 0; i < measurement.qubits.size(); ++i) {
      qubitForBit[measurement.classicalBits[i]] = measurement.qubits[i];
    }
  }
  if (qubitForBit.empty() || shots == 0) return Counts();

  double running = 0;
  std::vector<double> cumulative(probabilities.size());
  for (std::size_t i = 0; i < probabilities.size(); ++i) {
    running += std::max(0.0, probabilities[i]);
    cumulative[i] = running;
  }
  if (running <= 0) return Counts();

  std::uint32_t seed;
  if (seed_) {
    seed = static_cast<std::uint32_t>(*seed_);
  } else {
    seed = static_cast<std::uint32_t>(std::random_device{}());
  }
  Mulberry32 random(seed);
  const std::size_t n = circuit.qubitCount();
  std::map<std::string, std::size_t> counts;

  for (std::size_t shot = 0; shot < shots; ++shot) {
    const double pick = random() * running;
    std::size_t low = 0;
    std::size_t high = cumulative.size() - 1;
    while (low < high) {
      const std::size_t mid = (low + high) / 2;
      if (cumulative[mid] < pick) low = mid + 1;
      else high = mid;
    }
    std::string outcome;
    outcome.reserve(qubitForBit.size());
    for (const auto& [bit, qubit] : qubitForBit) {
      const std::size_t mask = bitMask(n, qubit);
      bool value = (low & mask) != 0;
      if (readoutError > 0 && random() < readoutError) value = !value;
      outcome.push_back(value ? '1' : '0');
    }
    counts[outcome] += 1;
  }
  return Counts(std::move(counts));
}

RunResult LocalSimulator::run(const QuantumCircuit& circuit, std::size_t shots) const {
  RunOptions options;
  options.shots = shots;
  return run(circuit, options);
}

RunResult LocalSimulator::run(const QuantumCircuit& circuit,
                              const RunOptions& options) const {
  const NoiseModel noise = options.resolvedNoise();
  const auto started = std::chrono::steady_clock::now();

  QuantumCircuit prepared = circuit;
  if (options.autoMeasure && !circuit.hasMeasurements()) {
    prepared.measureAll();
  }

  std::vector<double> probabilities;
  std::optional<double> purity;
  std::string method;

  if (noise.affectsEvolution()) {
    checkCircuit(prepared, kMaxNoisyQubits);
    auto [re, im] = evolveDensity(prepared, noise);
    const std::size_t n = prepared.qubitCount();
    rotate([&](const Matrix2& m, Qubit q) { applyDensity(re, im, m, n, q); }, prepared,
           options.basis);
    const DensityMatrix rho(std::move(re), std::move(im), n);
    probabilities = rho.probabilities();
    purity = rho.purity();
    method = "density-matrix";
  } else {
    checkCircuit(prepared, kMaxQubits);
    auto [re, im] = evolveState(prepared);
    const std::size_t n = prepared.qubitCount();
    rotate([&](const Matrix2& m, Qubit q) { applyState(re, im, m, n, q); }, prepared,
           options.basis);
    probabilities = Statevector(std::move(re), std::move(im), n).probabilities();
    method = "statevector";
  }

  RunResult result;
  result.counts = sample(probabilities, prepared, options.shots, noise.readoutError());
  result.status = "completed";
  result.measurementBasis = options.basis;

  const auto [single, multi] = prepared.gateCounts();
  result.systemInfo = {
      {"numQubits", Json(prepared.qubitCount())},
      {"numClassicalBits", Json(prepared.clbitCount())},
      {"gatesApplied", Json(prepared.placedGates().size())},
      {"singleQubitGates", Json(single)},
      {"twoQubitGates", Json(multi)},
  };
  result.hardwareStats = {
      {"simulator", Json("local")},
      {"method", Json(method)},
      {"exact", Json(true)},
  };
  if (!noise.isIdeal()) result.hardwareStats.emplace("noise", Json(noise.toString()));
  if (purity) result.hardwareStats.emplace("purity", Json(*purity));

  result.elapsed = std::chrono::duration<double>(std::chrono::steady_clock::now() - started)
                       .count();
  return result;
}

}  // namespace harmoniq
