#include "harmoniq/hqc.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <set>
#include <sstream>
#include <vector>

#include "harmoniq/json.hpp"

namespace harmoniq {
namespace {

// Denominadores que se escriben en notación de pi; cubren lo que aparece en
// circuitos reales, tercios y sextos incluidos.
constexpr int kPiDenominators[] = {1, 2, 3, 4, 6, 8, 12, 16};

const std::set<std::string>& runKeys() {
  static const std::set<std::string> keys = {"shots", "basis", "method", "priority",
                                             "service", "seed", "workspace"};
  return keys;
}

const std::set<std::string>& noiseKeys() {
  static const std::set<std::string> keys = {"depolarizing1", "depolarizing2",
                                             "dephasing", "damping", "readout"};
  return keys;
}

std::string formatG(double value, int precision) {
  char buffer[64];
  std::snprintf(buffer, sizeof(buffer), "%.*g", precision, value);
  return buffer;
}

/** La misma expresión que evalúa el lector, para que el round-trip sea exacto. */
double piValue(long numerator, long denominator) {
  return (static_cast<double>(numerator) * kPi) / static_cast<double>(denominator);
}

std::string piText(long numerator, long denominator) {
  std::string head = numerator == 1 ? "pi"
                     : numerator == -1 ? "-pi"
                                       : std::to_string(numerator) + "*pi";
  return denominator == 1 ? head : head + "/" + std::to_string(denominator);
}

std::string trim(const std::string& text) {
  const auto first = text.find_first_not_of(" \t\r\n");
  if (first == std::string::npos) return {};
  const auto last = text.find_last_not_of(" \t\r\n");
  return text.substr(first, last - first + 1);
}

std::vector<std::string> split(const std::string& text) {
  std::vector<std::string> out;
  std::istringstream stream(text);
  std::string token;
  while (stream >> token) out.push_back(token);
  return out;
}

bool isInteger(const std::string& token) {
  if (token.empty()) return false;
  std::size_t start = (token[0] == '+' || token[0] == '-') ? 1 : 0;
  if (start >= token.size()) return false;
  return std::all_of(token.begin() + static_cast<long>(start), token.end(),
                     [](unsigned char ch) { return std::isdigit(ch) != 0; });
}

long readInt(const std::string& token, std::size_t line, std::size_t column) {
  if (!isInteger(trim(token))) {
    throw HqcError("se esperaba un entero y llegó \"" + token + "\"", line, column);
  }
  return std::stol(trim(token));
}

std::size_t readRegister(const std::string& token, char prefix, std::size_t line) {
  if (token.size() < 2 || token[0] != prefix) {
    throw HqcError(std::string("se esperaba ") + prefix + "0, " + prefix +
                       "1, … y llegó \"" + token + "\"",
                   line, 1);
  }
  return static_cast<std::size_t>(readInt(token.substr(1), line, 1));
}

std::string escapeText(const std::string& text) {
  std::string out;
  for (char ch : text) {
    if (ch == '\\' || ch == '"') out.push_back('\\');
    out.push_back(ch);
  }
  return out;
}

std::string stripComment(const std::string& line) {
  bool inside = false;
  for (std::size_t position = 0; position < line.size(); ++position) {
    const char ch = line[position];
    if (ch == '"' && (position == 0 || line[position - 1] != '\\')) inside = !inside;
    else if (ch == '#' && !inside) return line.substr(0, position);
  }
  return line;
}

/** Lee "texto entre comillas" y devuelve lo que sigue. */
std::pair<std::string, std::string> readQuoted(const std::string& body, std::size_t line,
                                               std::size_t column) {
  std::string out;
  std::size_t position = 1;
  while (position < body.size()) {
    const char ch = body[position];
    if (ch == '\\' && position + 1 < body.size()) {
      out.push_back(body[position + 1]);
      position += 2;
      continue;
    }
    if (ch == '"') return {out, trim(body.substr(position + 1))};
    out.push_back(ch);
    ++position;
  }
  throw HqcError("falta cerrar la comilla", line, column);
}

std::map<std::string, std::string> readPairs(const std::string& rest, std::size_t line) {
  std::map<std::string, std::string> pairs;
  std::string body = trim(rest);
  while (!body.empty()) {
    const auto equals = body.find('=');
    if (equals == std::string::npos) {
      throw HqcError("se esperaba clave=valor y llegó \"" + body + "\"", line, 1);
    }
    const std::string key = trim(body.substr(0, equals));
    if (key.empty()) throw HqcError("falta el nombre de la clave", line, 1);
    std::string remainder = body.substr(equals + 1);
    const auto first = remainder.find_first_not_of(" \t");
    remainder = first == std::string::npos ? "" : remainder.substr(first);
    std::string value;
    if (!remainder.empty() && remainder[0] == '"') {
      auto [quoted, rest_] = readQuoted(remainder, line, 1);
      value = quoted;
      body = rest_;
    } else {
      const auto space = remainder.find(' ');
      value = space == std::string::npos ? remainder : remainder.substr(0, space);
      body = space == std::string::npos ? "" : trim(remainder.substr(space + 1));
    }
    if (pairs.count(key)) {
      throw HqcError("la clave \"" + key + "\" aparece dos veces", line, 1);
    }
    pairs.emplace(key, value);
  }
  return pairs;
}

std::string joinKeys(const std::set<std::string>& keys) {
  std::string out;
  for (const auto& key : keys) {
    if (!out.empty()) out += ", ";
    out += key;
  }
  return out;
}

// --- JSON canónico ---------------------------------------------------------

/** Número canónico: entero sin punto, y si no, el decimal más corto exacto. */
std::string jsonNumber(double value) {
  if (!std::isfinite(value)) {
    throw HqcError("HQC no puede representar el número " + std::to_string(value));
  }
  if (value == std::floor(value) && std::fabs(value) < 1e16) {
    return std::to_string(static_cast<long long>(value));
  }
  for (int precision = 1; precision <= 17; ++precision) {
    const std::string text = formatG(value, precision);
    if (std::strtod(text.c_str(), nullptr) == value) return text;
  }
  return formatG(value, 17);
}

std::string jsonNumber(std::size_t value) { return std::to_string(value); }

/** Cadena canónica: escapa lo imprescindible y deja el resto en UTF-8. */
std::string jsonString(const std::string& text) {
  std::string out = "\"";
  for (unsigned char ch : text) {
    switch (ch) {
      case '"': out += "\\\""; break;
      case '\\': out += "\\\\"; break;
      case '\n': out += "\\n"; break;
      case '\r': out += "\\r"; break;
      case '\t': out += "\\t"; break;
      case '\b': out += "\\b"; break;
      case '\f': out += "\\f"; break;
      default:
        if (ch < 0x20) {
          char buffer[8];
          std::snprintf(buffer, sizeof(buffer), "\\u%04x", ch);
          out += buffer;
        } else {
          out.push_back(static_cast<char>(ch));
        }
    }
  }
  return out + "\"";
}

/** Los arreglos de escalares van en una línea: se leen mucho mejor. */
template <typename T>
std::string jsonScalars(const std::vector<T>& values) {
  std::string out = "[";
  for (std::size_t i = 0; i < values.size(); ++i) {
    if (i) out += ", ";
    out += jsonNumber(values[i]);
  }
  return out + "]";
}

std::string joinLines(const std::vector<std::string>& parts, const std::string& glue) {
  std::string out;
  for (std::size_t i = 0; i < parts.size(); ++i) {
    if (i) out += glue;
    out += parts[i];
  }
  return out;
}

}  // namespace

HqcError::HqcError(const std::string& message, std::size_t line, std::size_t column)
    : Error(line ? message + " (línea " + std::to_string(line) + ", columna " +
                       std::to_string(column) + ")"
                 : message),
      line_(line), column_(column) {}

std::string formatAngle(double value) {
  if (value == 0) return "0";
  if (!std::isfinite(value)) {
    throw HqcError("HQC no puede representar el ángulo " + std::to_string(value));
  }
  for (int denominator : kPiDenominators) {
    const double scaled = value * denominator / kPi;
    // El umbral se mira antes de redondear: con valores enormes el producto
    // se desborda y redondear infinito no da nada útil.
    if (!std::isfinite(scaled) || std::fabs(scaled) > 512.5) continue;
    const long numerator = std::lround(scaled);
    if (numerator == 0) continue;
    if (piValue(numerator, denominator) != value) continue;
    return piText(numerator, denominator);
  }
  for (int precision = 1; precision <= 17; ++precision) {
    const std::string text = formatG(value, precision);
    if (std::strtod(text.c_str(), nullptr) == value) return text;
  }
  return formatG(value, 17);
}

double parseAngle(const std::string& text, std::size_t line, std::size_t column) {
  const std::string raw = trim(text);
  if (raw.empty()) throw HqcError("falta el ángulo", line, column);

  if (raw.find("pi") != std::string::npos) {
    std::string body = raw;
    long denominator = 1;
    const auto slash = body.find('/');
    if (slash != std::string::npos) {
      const std::string divisor = trim(body.substr(slash + 1));
      body = body.substr(0, slash);
      if (!isInteger(divisor)) {
        throw HqcError("divisor inválido en \"" + raw + "\"", line, column);
      }
      denominator = std::stol(divisor);
      if (denominator == 0) {
        throw HqcError("divisor cero en \"" + raw + "\"", line, column);
      }
    }
    body = trim(body);
    long numerator = 0;
    if (body == "pi" || body == "+pi") numerator = 1;
    else if (body == "-pi") numerator = -1;
    else if (body.size() > 3 && body.compare(body.size() - 3, 3, "*pi") == 0 &&
             isInteger(body.substr(0, body.size() - 3))) {
      numerator = std::stol(body.substr(0, body.size() - 3));
    } else {
      throw HqcError("ángulo inválido: \"" + raw +
                         "\"; se esperaba pi, -pi, k*pi o k*pi/n",
                     line, column);
    }
    return piValue(numerator, denominator);
  }

  char* end = nullptr;
  const double value = std::strtod(raw.c_str(), &end);
  if (end == raw.c_str() || *end != '\0' || !std::isfinite(value)) {
    throw HqcError("ángulo inválido: \"" + raw + "\"", line, column);
  }
  return value;
}

// --- Escritura de texto ------------------------------------------------------

std::string toHqc(const QuantumCircuit& circuit, const std::optional<RunOptions>& run,
                  const std::optional<NoiseModel>& noise,
                  const std::map<std::string, std::string>& meta) {
  std::vector<std::string> lines = {"harmoniq " + std::to_string(kHqcVersion)};

  std::string head = "circuit";
  if (!circuit.name().empty()) head += " \"" + escapeText(circuit.name()) + "\"";
  head += " qubits " + std::to_string(circuit.qubitCount()) + " clbits " +
          std::to_string(circuit.clbitCount());
  lines.push_back(head);

  if (!meta.empty()) {
    std::string entry = "meta";
    for (const auto& [key, value] : meta) {
      entry += " " + key + "=\"" + escapeText(value) + "\"";
    }
    lines.push_back(entry);
  }

  lines.push_back("");

  std::size_t width = 7;
  for (const auto& placed : circuit.placedGates()) {
    width = std::max(width, placed.gate.kind.size());
  }
  const auto pad = [&](std::string text) {
    if (text.size() < width) text.append(width - text.size(), ' ');
    return text;
  };

  for (const auto& placed : circuit.placedGates()) {
    const Gate& gate = placed.gate;
    std::vector<std::string> parts = {pad(gate.kind)};
    std::string qubits;
    if (!gate.controls.empty()) {
      for (std::size_t i = 0; i < gate.controls.size(); ++i) {
        if (i) qubits += " ";
        qubits += "q" + std::to_string(gate.controls[i]);
      }
      qubits += " -> ";
    }
    for (std::size_t i = 0; i < gate.targets.size(); ++i) {
      if (i) qubits += " ";
      qubits += "q" + std::to_string(gate.targets[i]);
    }
    if (!qubits.empty()) parts.push_back(qubits);
    if (gate.angles.size() == 1) {
      parts.push_back("angle=" + formatAngle(gate.angles[0]));
    } else if (!gate.angles.empty()) {
      std::string angles = "angles=";
      for (std::size_t i = 0; i < gate.angles.size(); ++i) {
        if (i) angles += ",";
        angles += formatAngle(gate.angles[i]);
      }
      parts.push_back(angles);
    }
    parts.push_back("@" + std::to_string(placed.column) + "," +
                    std::to_string(placed.row));
    lines.push_back(joinLines(parts, " "));
  }

  for (const auto& measurement : circuit.measurements()) {
    std::string entry = pad("measure") + " ";
    for (std::size_t i = 0; i < measurement.qubits.size(); ++i) {
      if (i) entry += " ";
      entry += "q" + std::to_string(measurement.qubits[i]);
    }
    entry += " ->";
    for (Clbit bit : measurement.classicalBits) entry += " c" + std::to_string(bit);
    lines.push_back(entry);
  }

  std::string runLine;
  if (run) {
    runLine = "run shots=" + std::to_string(run->shots) + " basis=" + run->basis +
              " method=" + run->method + " priority=" + run->priority;
    if (run->service) runLine += " service=\"" + escapeText(*run->service) + "\"";
    if (run->seed) runLine += " seed=" + std::to_string(*run->seed);
    if (run->workspaceId) {
      runLine += " workspace=\"" + escapeText(*run->workspaceId) + "\"";
    }
  }
  std::string noiseLine;
  if (noise && !noise->isIdeal()) {
    const std::pair<const char*, double> channels[] = {
        {"depolarizing1", noise->depolarizingSingle()},
        {"depolarizing2", noise->depolarizingTwo()},
        {"dephasing", noise->dephasing()},
        {"damping", noise->amplitudeDamping()},
        {"readout", noise->readoutError()}};
    for (const auto& [key, value] : channels) {
      if (value == 0) continue;
      noiseLine += (noiseLine.empty() ? "noise " : " ");
      noiseLine += std::string(key) + "=" + formatAngle(value);
    }
  }
  if (!runLine.empty() || !noiseLine.empty()) {
    lines.push_back("");
    if (!runLine.empty()) lines.push_back(runLine);
    if (!noiseLine.empty()) lines.push_back(noiseLine);
  }

  std::string out = joinLines(lines, "\n");
  while (!out.empty() && out.back() == '\n') out.pop_back();
  return out + "\n";
}

// --- Lectura de texto --------------------------------------------------------

HqcDocument fromHqc(const std::string& text) {
  std::optional<std::size_t> qubits;
  std::optional<std::size_t> clbits;
  std::string name;
  std::vector<PlacedGate> placed;
  std::vector<QubitMeasurement> measurements;
  std::map<std::string, std::string> meta;
  std::optional<RunOptions> run;
  std::optional<NoiseModel> noise;
  bool seenHeader = false;

  const auto autoColumn = [&](const Gate& gate) {
    std::vector<Qubit> involved = gate.qubits();
    if (involved.empty()) {
      for (Qubit q = 0; q < qubits.value_or(0); ++q) involved.push_back(q);
    }
    std::size_t column = 0;
    for (const auto& previous : placed) {
      std::vector<Qubit> used = previous.gate.qubits();
      if (used.empty()) {
        for (Qubit q = 0; q < qubits.value_or(0); ++q) used.push_back(q);
      }
      const bool overlaps = std::any_of(involved.begin(), involved.end(), [&](Qubit q) {
        return std::find(used.begin(), used.end(), q) != used.end();
      });
      if (overlaps) column = std::max(column, previous.column + 1);
    }
    return column;
  };

  std::istringstream stream(text);
  std::string raw;
  std::size_t number = 0;
  while (std::getline(stream, raw)) {
    ++number;
    const std::string line = trim(stripComment(raw));
    if (line.empty()) continue;

    if (!seenHeader) {
      const auto parts = split(line);
      if (parts.size() != 2 || parts[0] != "harmoniq") {
        throw HqcError("se esperaba la cabecera 'harmoniq " +
                           std::to_string(kHqcVersion) + "' y llegó \"" + line + "\"",
                       number, 1);
      }
      const long version = readInt(parts[1], number, 10);
      if (version != kHqcVersion) {
        throw HqcError("este lector entiende HQC " + std::to_string(kHqcVersion) +
                           " y el archivo dice " + std::to_string(version),
                       number, 10);
      }
      seenHeader = true;
      continue;
    }

    const auto space = line.find(' ');
    const std::string keyword = space == std::string::npos ? line : line.substr(0, space);
    const std::string rest = space == std::string::npos ? "" : line.substr(space + 1);

    if (keyword == "circuit") {
      if (qubits) throw HqcError("la línea 'circuit' aparece dos veces", number, 1);
      std::string body = trim(rest);
      if (!body.empty() && body[0] == '"') {
        auto [quoted, remainder] = readQuoted(body, number, 9);
        name = quoted;
        body = remainder;
      }
      const auto tokens = split(body);
      std::map<std::string, long> values;
      for (std::size_t position = 0; position < tokens.size(); position += 2) {
        const std::string& key = tokens[position];
        if (key != "qubits" && key != "clbits") {
          throw HqcError("'circuit' no reconoce \"" + key + "\"; usa qubits y clbits",
                         number, 1);
        }
        if (position + 1 >= tokens.size()) {
          throw HqcError("falta el valor de \"" + key + "\"", number, 1);
        }
        values[key] = readInt(tokens[position + 1], number, 1);
      }
      if (!values.count("qubits")) {
        throw HqcError("'circuit' necesita 'qubits'", number, 1);
      }
      if (values["qubits"] <= 0) {
        throw HqcError("el circuito necesita al menos un cúbit", number, 1);
      }
      qubits = static_cast<std::size_t>(values["qubits"]);
      // Ausente vale lo mismo que qubits; cero es cero de verdad.
      if (values.count("clbits")) {
        clbits = static_cast<std::size_t>(values["clbits"]);
      }
    } else if (keyword == "meta") {
      if (!meta.empty()) throw HqcError("la línea 'meta' aparece dos veces", number, 1);
      meta = readPairs(rest, number);
    } else if (keyword == "run") {
      if (run) throw HqcError("la línea 'run' aparece dos veces", number, 1);
      const auto pairs = readPairs(rest, number);
      for (const auto& [key, value] : pairs) {
        if (!runKeys().count(key)) {
          throw HqcError("'run' no reconoce \"" + key + "\"; usa " + joinKeys(runKeys()),
                         number, 1);
        }
      }
      RunOptions options;
      if (pairs.count("shots")) {
        options.shots = static_cast<std::size_t>(readInt(pairs.at("shots"), number, 1));
      }
      if (pairs.count("basis")) options.basis = pairs.at("basis");
      if (pairs.count("method")) options.method = pairs.at("method");
      if (pairs.count("priority")) options.priority = pairs.at("priority");
      if (pairs.count("service")) options.service = pairs.at("service");
      if (pairs.count("seed")) options.seed = readInt(pairs.at("seed"), number, 1);
      if (pairs.count("workspace")) options.workspaceId = pairs.at("workspace");
      run = options;
    } else if (keyword == "noise") {
      if (noise) throw HqcError("la línea 'noise' aparece dos veces", number, 1);
      const auto pairs = readPairs(rest, number);
      for (const auto& [key, value] : pairs) {
        if (!noiseKeys().count(key)) {
          throw HqcError("'noise' no reconoce \"" + key + "\"; usa " +
                             joinKeys(noiseKeys()),
                         number, 1);
        }
      }
      const auto channel = [&](const char* key) {
        return pairs.count(key) ? parseAngle(pairs.at(key), number, 1) : 0.0;
      };
      noise = NoiseModel(channel("depolarizing1"), channel("depolarizing2"),
                         channel("dephasing"), channel("damping"), channel("readout"));
    } else if (keyword == "measure") {
      const auto arrow = rest.find("->");
      if (arrow == std::string::npos) {
        throw HqcError("'measure' necesita '->' entre cúbits y bits", number, 1);
      }
      std::vector<Qubit> qubitList;
      for (const auto& token : split(rest.substr(0, arrow))) {
        qubitList.push_back(readRegister(token, 'q', number));
      }
      std::vector<Clbit> clbitList;
      for (const auto& token : split(rest.substr(arrow + 2))) {
        clbitList.push_back(readRegister(token, 'c', number));
      }
      if (qubitList.empty()) {
        throw HqcError("'measure' no indica qué cúbits medir", number, 1);
      }
      if (qubitList.size() != clbitList.size()) {
        throw HqcError("'measure' tiene " + std::to_string(qubitList.size()) +
                           " cúbit(s) y " + std::to_string(clbitList.size()) + " bit(s)",
                       number, 1);
      }
      measurements.push_back(QubitMeasurement{qubitList, clbitList});
    } else {
      if (!isKnownGate(keyword)) {
        throw HqcError("compuerta desconocida: \"" + keyword + "\"", number, 1);
      }
      std::string body = rest;
      std::optional<std::size_t> column;
      std::size_t row = 0;
      const auto at = body.find('@');
      if (at != std::string::npos) {
        const std::string position = trim(body.substr(at + 1));
        const auto comma = position.find(',');
        if (comma == std::string::npos) {
          throw HqcError("la posición se escribe @columna,fila", number, 1);
        }
        column = static_cast<std::size_t>(
            readInt(trim(position.substr(0, comma)), number, 1));
        row = static_cast<std::size_t>(readInt(trim(position.substr(comma + 1)), number, 1));
        body = body.substr(0, at);
      }

      std::vector<double> angles;
      std::vector<std::string> tokens;
      for (const auto& token : split(body)) {
        if (token.rfind("angle=", 0) == 0 || token.rfind("angles=", 0) == 0) {
          const std::string values = token.substr(token.find('=') + 1);
          std::istringstream pieces(values);
          std::string piece;
          while (std::getline(pieces, piece, ',')) {
            angles.push_back(parseAngle(piece, number, 1));
          }
        } else {
          tokens.push_back(token);
        }
      }

      const std::string joined = joinLines(tokens, " ");
      std::vector<Qubit> controls;
      std::vector<Qubit> targets;
      const auto arrow = joined.find("->");
      if (arrow != std::string::npos) {
        for (const auto& token : split(joined.substr(0, arrow))) {
          controls.push_back(readRegister(token, 'q', number));
        }
        for (const auto& token : split(joined.substr(arrow + 2))) {
          targets.push_back(readRegister(token, 'q', number));
        }
      } else {
        for (const auto& token : split(joined)) {
          targets.push_back(readRegister(token, 'q', number));
        }
      }

      const std::size_t expected = angleCount(keyword);
      if (angles.size() != expected) {
        throw HqcError("la compuerta " + keyword + " necesita " +
                           std::to_string(expected) + " ángulo(s) y trae " +
                           std::to_string(angles.size()),
                       number, 1);
      }

      Gate gate(keyword, targets, controls, angles);
      const std::size_t resolved = column ? *column : autoColumn(gate);
      placed.push_back(PlacedGate{std::move(gate), resolved, row});
    }
  }

  if (!seenHeader) {
    throw HqcError("el archivo está vacío; falta la cabecera 'harmoniq 1'", 1, 1);
  }
  if (!qubits) throw HqcError("falta la línea 'circuit'", 1, 1);

  return HqcDocument{
      QuantumCircuit::restoring(*qubits, clbits.value_or(*qubits), std::move(placed),
                                std::move(measurements), name),
      run, noise, meta};
}

// --- JSON --------------------------------------------------------------------

std::string toHqcJson(const QuantumCircuit& circuit, const std::optional<RunOptions>& run,
                      const std::optional<NoiseModel>& noise,
                      const std::map<std::string, std::string>& meta) {
  std::vector<std::string> lines = {"{", "  \"harmoniq\": " + std::to_string(kHqcVersion) + ",",
                                    "  \"circuit\": {"};

  std::vector<std::string> body;
  if (!circuit.name().empty()) {
    body.push_back("    \"name\": " + jsonString(circuit.name()));
  }
  body.push_back("    \"qubits\": " + std::to_string(circuit.qubitCount()));
  body.push_back("    \"clbits\": " + std::to_string(circuit.clbitCount()));

  if (!circuit.placedGates().empty()) {
    std::vector<std::string> entries;
    for (const auto& placed : circuit.placedGates()) {
      const Gate& gate = placed.gate;
      std::vector<std::string> fields = {
          "        \"kind\": " + jsonString(gate.kind),
          "        \"targets\": " + jsonScalars(gate.targets)};
      if (!gate.controls.empty()) {
        fields.push_back("        \"controls\": " + jsonScalars(gate.controls));
      }
      if (!gate.angles.empty()) {
        fields.push_back("        \"angles\": " + jsonScalars(gate.angles));
      }
      fields.push_back("        \"column\": " + std::to_string(placed.column));
      fields.push_back("        \"row\": " + std::to_string(placed.row));
      entries.push_back("      {\n" + joinLines(fields, ",\n") + "\n      }");
    }
    body.push_back("    \"gates\": [\n" + joinLines(entries, ",\n") + "\n    ]");
  } else {
    body.push_back("    \"gates\": []");
  }

  if (!circuit.measurements().empty()) {
    std::vector<std::string> entries;
    for (const auto& measurement : circuit.measurements()) {
      entries.push_back("      {\n        \"qubits\": " +
                        jsonScalars(measurement.qubits) + ",\n        \"clbits\": " +
                        jsonScalars(measurement.classicalBits) + "\n      }");
    }
    body.push_back("    \"measurements\": [\n" + joinLines(entries, ",\n") + "\n    ]");
  }

  lines.push_back(joinLines(body, ",\n"));
  lines.push_back("  }");

  std::vector<std::string> tail;
  if (!meta.empty()) {
    std::vector<std::string> pairs;
    for (const auto& [key, value] : meta) {
      pairs.push_back("    " + jsonString(key) + ": " + jsonString(value));
    }
    tail.push_back("  \"meta\": {\n" + joinLines(pairs, ",\n") + "\n  }");
  }
  if (run) {
    std::vector<std::string> pairs = {
        "    \"shots\": " + std::to_string(run->shots),
        "    \"basis\": " + jsonString(run->basis),
        "    \"method\": " + jsonString(run->method),
        "    \"priority\": " + jsonString(run->priority)};
    if (run->service) pairs.push_back("    \"service\": " + jsonString(*run->service));
    if (run->seed) pairs.push_back("    \"seed\": " + std::to_string(*run->seed));
    if (run->workspaceId) {
      pairs.push_back("    \"workspace\": " + jsonString(*run->workspaceId));
    }
    tail.push_back("  \"run\": {\n" + joinLines(pairs, ",\n") + "\n  }");
  }
  if (noise && !noise->isIdeal()) {
    const std::pair<const char*, double> channels[] = {
        {"depolarizing1", noise->depolarizingSingle()},
        {"depolarizing2", noise->depolarizingTwo()},
        {"dephasing", noise->dephasing()},
        {"damping", noise->amplitudeDamping()},
        {"readout", noise->readoutError()}};
    std::vector<std::string> pairs;
    for (const auto& [key, value] : channels) {
      if (value == 0) continue;
      pairs.push_back("    " + jsonString(key) + ": " + jsonNumber(value));
    }
    tail.push_back("  \"noise\": {\n" + joinLines(pairs, ",\n") + "\n  }");
  }

  std::string document = joinLines(lines, "\n");
  if (!tail.empty()) document += ",\n" + joinLines(tail, ",\n");
  return document + "\n}\n";
}

HqcDocument fromHqcJson(const std::string& text) {
  Json document;
  try {
    document = Json::parse(text);
  } catch (const std::exception& error) {
    throw HqcError(std::string("JSON inválido: ") + error.what());
  }
  if (!document.isObject()) throw HqcError("el documento debe ser un objeto JSON");
  if (document["harmoniq"].asInt(-1) != kHqcVersion) {
    throw HqcError("este lector entiende HQC " + std::to_string(kHqcVersion) +
                   " y el archivo dice " + document["harmoniq"].dump());
  }
  const Json& body = document["circuit"];
  if (!body.isObject()) throw HqcError("falta el objeto 'circuit'");
  if (!body["qubits"].isNumber() || body["qubits"].asInt() <= 0) {
    throw HqcError("'circuit.qubits' debe ser un entero positivo");
  }

  std::vector<PlacedGate> placed;
  for (const auto& entry : body["gates"].items()) {
    if (!entry.isObject()) throw HqcError("cada compuerta debe ser un objeto");
    const std::string kind = entry["kind"].asString();
    if (!isKnownGate(kind)) {
      throw HqcError("compuerta desconocida: " + entry["kind"].dump());
    }
    std::vector<Qubit> targets;
    for (const auto& value : entry["targets"].items()) {
      targets.push_back(static_cast<Qubit>(value.asNumber()));
    }
    std::vector<Qubit> controls;
    for (const auto& value : entry["controls"].items()) {
      controls.push_back(static_cast<Qubit>(value.asNumber()));
    }
    std::vector<double> angles;
    for (const auto& value : entry["angles"].items()) angles.push_back(value.asNumber());
    if (angles.size() != angleCount(kind)) {
      throw HqcError("la compuerta " + kind + " necesita " +
                     std::to_string(angleCount(kind)) + " ángulo(s)");
    }
    placed.push_back(PlacedGate{Gate(kind, targets, controls, angles),
                                static_cast<std::size_t>(entry["column"].asNumber()),
                                static_cast<std::size_t>(entry["row"].asNumber())});
  }

  std::vector<QubitMeasurement> measurements;
  for (const auto& entry : body["measurements"].items()) {
    std::vector<Qubit> qubits;
    for (const auto& value : entry["qubits"].items()) {
      qubits.push_back(static_cast<Qubit>(value.asNumber()));
    }
    std::vector<Clbit> clbits;
    for (const auto& value : entry["clbits"].items()) {
      clbits.push_back(static_cast<Clbit>(value.asNumber()));
    }
    if (clbits.empty()) clbits = qubits;
    if (qubits.size() != clbits.size()) {
      throw HqcError("una medición tiene distinto número de cúbits y de bits");
    }
    measurements.push_back(QubitMeasurement{qubits, clbits});
  }

  const auto qubitCount = static_cast<std::size_t>(body["qubits"].asNumber());
  QuantumCircuit circuit = QuantumCircuit::restoring(
      qubitCount,
      body["clbits"].isNumber() ? static_cast<std::size_t>(body["clbits"].asNumber())
                                : qubitCount,
      std::move(placed), std::move(measurements),
      body["name"].isString() ? body["name"].asString() : std::string{});

  std::optional<RunOptions> run;
  if (document["run"].isObject()) {
    const Json& raw = document["run"];
    RunOptions options;
    if (raw["shots"].isNumber()) {
      options.shots = static_cast<std::size_t>(raw["shots"].asNumber());
    }
    if (raw["basis"].isString()) options.basis = raw["basis"].asString();
    if (raw["method"].isString()) options.method = raw["method"].asString();
    if (raw["priority"].isString()) options.priority = raw["priority"].asString();
    if (raw["service"].isString()) options.service = raw["service"].asString();
    if (raw["seed"].isNumber()) {
      options.seed = static_cast<long long>(raw["seed"].asNumber());
    }
    if (raw["workspace"].isString()) options.workspaceId = raw["workspace"].asString();
    run = options;
  }

  std::optional<NoiseModel> noise;
  if (document["noise"].isObject()) {
    const Json& raw = document["noise"];
    noise = NoiseModel(raw["depolarizing1"].asNumber(), raw["depolarizing2"].asNumber(),
                       raw["dephasing"].asNumber(), raw["damping"].asNumber(),
                       raw["readout"].asNumber());
  }

  std::map<std::string, std::string> meta;
  for (const auto& [key, value] : document["meta"].fields()) {
    meta.emplace(key, value.asString());
  }

  return HqcDocument{std::move(circuit), run, noise, meta};
}

}  // namespace harmoniq
