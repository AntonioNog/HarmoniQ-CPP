#include "harmoniq/json.hpp"

#include <cmath>
#include <cstdio>
#include <sstream>

namespace harmoniq {
namespace {

const Json& nullValue() {
  static const Json value;
  return value;
}

void escapeInto(const std::string& text, std::string& out) {
  out.push_back('"');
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
  out.push_back('"');
}

std::string numberToString(double value) {
  if (std::isfinite(value) && value == static_cast<long long>(value) &&
      std::fabs(value) < 1e15) {
    return std::to_string(static_cast<long long>(value));
  }
  char buffer[40];
  std::snprintf(buffer, sizeof(buffer), "%.17g", value);
  return buffer;
}

class Parser {
 public:
  explicit Parser(const std::string& text) : text_(text) {}

  Json parse() {
    Json value = parseValue();
    skipSpace();
    if (position_ != text_.size()) fail("sobra texto después del valor");
    return value;
  }

 private:
  [[noreturn]] void fail(const std::string& reason) const {
    throw std::runtime_error("JSON inválido en la posición " +
                            std::to_string(position_) + ": " + reason);
  }

  void skipSpace() {
    while (position_ < text_.size()) {
      const char ch = text_[position_];
      if (ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r') ++position_;
      else break;
    }
  }

  char peek() const {
    if (position_ >= text_.size()) fail("fin de texto inesperado");
    return text_[position_];
  }

  void expect(char expected) {
    if (peek() != expected) fail(std::string("se esperaba '") + expected + "'");
    ++position_;
  }

  bool literal(const char* word) {
    const std::size_t length = std::char_traits<char>::length(word);
    if (text_.compare(position_, length, word) != 0) return false;
    position_ += length;
    return true;
  }

  Json parseValue() {
    skipSpace();
    switch (peek()) {
      case '{': return parseObject();
      case '[': return parseArray();
      case '"': return Json(parseString());
      case 't': if (literal("true")) return Json(true); fail("literal inválido");
      case 'f': if (literal("false")) return Json(false); fail("literal inválido");
      case 'n': if (literal("null")) return Json(); fail("literal inválido");
      default: return parseNumber();
    }
  }

  Json parseObject() {
    expect('{');
    Json::Object fields;
    skipSpace();
    if (peek() == '}') { ++position_; return Json(std::move(fields)); }
    while (true) {
      skipSpace();
      std::string key = parseString();
      skipSpace();
      expect(':');
      fields.emplace(std::move(key), parseValue());
      skipSpace();
      if (peek() == ',') { ++position_; continue; }
      expect('}');
      break;
    }
    return Json(std::move(fields));
  }

  Json parseArray() {
    expect('[');
    Json::Array values;
    skipSpace();
    if (peek() == ']') { ++position_; return Json(std::move(values)); }
    while (true) {
      values.push_back(parseValue());
      skipSpace();
      if (peek() == ',') { ++position_; continue; }
      expect(']');
      break;
    }
    return Json(std::move(values));
  }

  void appendUtf8(unsigned code, std::string& out) const {
    if (code < 0x80) {
      out.push_back(static_cast<char>(code));
    } else if (code < 0x800) {
      out.push_back(static_cast<char>(0xC0 | (code >> 6)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else if (code < 0x10000) {
      out.push_back(static_cast<char>(0xE0 | (code >> 12)));
      out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    } else {
      out.push_back(static_cast<char>(0xF0 | (code >> 18)));
      out.push_back(static_cast<char>(0x80 | ((code >> 12) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | ((code >> 6) & 0x3F)));
      out.push_back(static_cast<char>(0x80 | (code & 0x3F)));
    }
  }

  unsigned parseHex4() {
    if (position_ + 4 > text_.size()) fail("escape \\u incompleto");
    unsigned code = 0;
    for (int i = 0; i < 4; ++i) {
      const char ch = text_[position_++];
      code <<= 4;
      if (ch >= '0' && ch <= '9') code |= unsigned(ch - '0');
      else if (ch >= 'a' && ch <= 'f') code |= unsigned(ch - 'a' + 10);
      else if (ch >= 'A' && ch <= 'F') code |= unsigned(ch - 'A' + 10);
      else fail("dígito hexadecimal inválido");
    }
    return code;
  }

  std::string parseString() {
    expect('"');
    std::string out;
    while (true) {
      if (position_ >= text_.size()) fail("cadena sin cerrar");
      const char ch = text_[position_++];
      if (ch == '"') break;
      if (ch != '\\') { out.push_back(ch); continue; }
      if (position_ >= text_.size()) fail("escape incompleto");
      switch (text_[position_++]) {
        case '"': out.push_back('"'); break;
        case '\\': out.push_back('\\'); break;
        case '/': out.push_back('/'); break;
        case 'n': out.push_back('\n'); break;
        case 'r': out.push_back('\r'); break;
        case 't': out.push_back('\t'); break;
        case 'b': out.push_back('\b'); break;
        case 'f': out.push_back('\f'); break;
        case 'u': {
          unsigned code = parseHex4();
          if (code >= 0xD800 && code <= 0xDBFF && position_ + 1 < text_.size() &&
              text_[position_] == '\\' && text_[position_ + 1] == 'u') {
            position_ += 2;
            const unsigned low = parseHex4();
            if (low >= 0xDC00 && low <= 0xDFFF) {
              code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
            } else {
              appendUtf8(code, out);
              code = low;
            }
          }
          appendUtf8(code, out);
          break;
        }
        default: fail("escape desconocido");
      }
    }
    return out;
  }

  Json parseNumber() {
    const std::size_t start = position_;
    if (position_ < text_.size() && (text_[position_] == '-' || text_[position_] == '+')) {
      ++position_;
    }
    while (position_ < text_.size()) {
      const char ch = text_[position_];
      if ((ch >= '0' && ch <= '9') || ch == '.' || ch == 'e' || ch == 'E' ||
          ch == '+' || ch == '-') {
        ++position_;
      } else {
        break;
      }
    }
    if (position_ == start) fail("número inválido");
    try {
      return Json(std::stod(text_.substr(start, position_ - start)));
    } catch (const std::exception&) {
      fail("número inválido");
    }
  }

  const std::string& text_;
  std::size_t position_ = 0;
};

}  // namespace

std::string Json::asLoose() const {
  if (isString()) return string_;
  if (isNumber()) return numberToString(number_);
  return {};
}

const Json::Array& Json::items() const {
  static const Array empty;
  return isArray() ? array_ : empty;
}

const Json::Object& Json::fields() const {
  static const Object empty;
  return isObject() ? object_ : empty;
}

bool Json::contains(const std::string& key) const {
  return isObject() && object_.find(key) != object_.end();
}

const Json& Json::operator[](const std::string& key) const {
  if (!isObject()) return nullValue();
  const auto found = object_.find(key);
  return found == object_.end() ? nullValue() : found->second;
}

const Json& Json::operator[](std::size_t index) const {
  if (!isArray() || index >= array_.size()) return nullValue();
  return array_[index];
}

Json& Json::operator[](const std::string& key) {
  if (!isObject()) { type_ = Type::Object; object_.clear(); }
  return object_[key];
}

void Json::push(Json value) {
  if (!isArray()) { type_ = Type::Array; array_.clear(); }
  array_.push_back(std::move(value));
}

void Json::dumpInto(std::string& out) const {
  switch (type_) {
    case Type::Null: out += "null"; break;
    case Type::Bool: out += bool_ ? "true" : "false"; break;
    case Type::Number: out += numberToString(number_); break;
    case Type::String: escapeInto(string_, out); break;
    case Type::Array: {
      out.push_back('[');
      for (std::size_t i = 0; i < array_.size(); ++i) {
        if (i) out.push_back(',');
        array_[i].dumpInto(out);
      }
      out.push_back(']');
      break;
    }
    case Type::Object: {
      out.push_back('{');
      bool first = true;
      for (const auto& [key, value] : object_) {
        if (!first) out.push_back(',');
        first = false;
        escapeInto(key, out);
        out.push_back(':');
        value.dumpInto(out);
      }
      out.push_back('}');
      break;
    }
  }
}

std::string Json::dump() const {
  std::string out;
  dumpInto(out);
  return out;
}

Json Json::parse(const std::string& text) { return Parser(text).parse(); }

}  // namespace harmoniq
