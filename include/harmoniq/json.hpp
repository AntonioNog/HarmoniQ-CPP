// JSON mínimo y correcto: sin dependencias externas.
#pragma once

#include <cstdint>
#include <initializer_list>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

namespace harmoniq {

class Json {
 public:
  enum class Type { Null, Bool, Number, String, Array, Object };

  using Array = std::vector<Json>;
  using Object = std::map<std::string, Json>;

  Json() = default;
  Json(std::nullptr_t) {}
  Json(bool value) : type_(Type::Bool), bool_(value) {}
  Json(int value) : type_(Type::Number), number_(value) {}
  Json(long value) : type_(Type::Number), number_(static_cast<double>(value)) {}
  Json(long long value) : type_(Type::Number), number_(static_cast<double>(value)) {}
  Json(unsigned value) : type_(Type::Number), number_(value) {}
  Json(std::size_t value) : type_(Type::Number), number_(static_cast<double>(value)) {}
  Json(double value) : type_(Type::Number), number_(value) {}
  Json(const char* value) : type_(Type::String), string_(value) {}
  Json(std::string value) : type_(Type::String), string_(std::move(value)) {}
  Json(Array value) : type_(Type::Array), array_(std::move(value)) {}
  Json(Object value) : type_(Type::Object), object_(std::move(value)) {}

  static Json array(std::initializer_list<Json> values) { return Json(Array(values)); }
  static Json object(std::initializer_list<Object::value_type> values) {
    return Json(Object(values));
  }

  Type type() const { return type_; }
  bool isNull() const { return type_ == Type::Null; }
  bool isObject() const { return type_ == Type::Object; }
  bool isArray() const { return type_ == Type::Array; }
  bool isString() const { return type_ == Type::String; }
  bool isNumber() const { return type_ == Type::Number; }
  bool isBool() const { return type_ == Type::Bool; }

  bool asBool(bool fallback = false) const { return isBool() ? bool_ : fallback; }
  double asNumber(double fallback = 0) const { return isNumber() ? number_ : fallback; }
  int asInt(int fallback = 0) const {
    return isNumber() ? static_cast<int>(number_) : fallback;
  }
  std::string asString(const std::string& fallback = {}) const {
    return isString() ? string_ : fallback;
  }

  // Número o cadena: la API devuelve ids de las dos maneras.
  std::string asLoose() const;

  const Array& items() const;
  const Object& fields() const;

  bool contains(const std::string& key) const;
  const Json& operator[](const std::string& key) const;
  const Json& operator[](std::size_t index) const;

  Json& operator[](const std::string& key);
  void push(Json value);

  std::string dump() const;
  static Json parse(const std::string& text);

 private:
  void dumpInto(std::string& out) const;

  Type type_ = Type::Null;
  bool bool_ = false;
  double number_ = 0;
  std::string string_;
  Array array_;
  Object object_;
};

}  // namespace harmoniq
