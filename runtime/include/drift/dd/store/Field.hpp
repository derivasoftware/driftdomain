#ifndef DRIFTDOMAIN_DD_STORE_FIELD_HPP
#define DRIFTDOMAIN_DD_STORE_FIELD_HPP

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

#include "drift/dd/store/Ojson.hpp"

namespace drift {
namespace dd {
namespace store {

/// A value that is no collection, seen where the store holds it: a text (an enum's value as its text), an int, a
/// float or a bool; none for a collection, a map or a record.
using Scalar = std::variant<std::monostate, std::string_view, std::int64_t, double, bool>;

/// How a field's member is read and written whatever its C++ type (DS-1363). `member` is the struct's own.
class FieldType {
 public:
  explicit FieldType(std::string text) : text_(std::move(text)) {}
  virtual ~FieldType() = default;
  /// The type as a message names it.
  const std::string& text() const { return text_; }
  virtual bool collection() const = 0;
  virtual Scalar value(const void* member) const = 0;
  virtual Ojson json(const void* member) const = 0;
  /// A collection's members: how many, and the one at a place below that, a map's in key order. One of a list is
  /// reached at once, one of a set or a map by walking to it.
  virtual std::size_t size(const void* member) const = 0;
  virtual std::string_view key(const void* member, std::size_t at) const = 0;
  virtual Scalar item(const void* member, std::size_t at) const = 0;
  virtual Ojson itemJson(const void* member, std::size_t at) const = 0;
  /// The member given a value as load reads it; false, and nothing changed, when it is not of the type.
  virtual bool write(void* member, const Ojson& value) const = 0;
  virtual void copy(void* member, const void* from) const = 0;

 private:
  std::string text_;
};

/// The field type of a struct's `Member`: its `Value`, or an optional of it, read by `Parse`, the function the
/// store's load reads it with. An enum's `words` are its values' texts in order.
template <class Member, class Value, bool (*Parse)(const Ojson&, Value&)>
class FieldOf : public FieldType {
 public:
  FieldOf(std::string text, std::vector<std::string> words) : FieldType(std::move(text)), words_(std::move(words)) {}

  bool collection() const override { return kList || kMap; }
  Scalar value(const void* member) const override {
    if constexpr (std::is_enum_v<Value>) return std::string_view(words_[static_cast<std::size_t>(of(member))]);
    else return scalar(of(member));
  }
  Ojson json(const void* member) const override {
    if constexpr (std::is_enum_v<Value>) return Ojson(words_[static_cast<std::size_t>(of(member))]);
    else return Ojson(of(member));
  }
  std::size_t size(const void* member) const override {
    if constexpr (kList || kMap) return of(member).size();
    else return static_cast<void>(member), 0;
  }
  std::string_view key(const void* member, std::size_t at) const override {
    if constexpr (kMap) return place(member, at)->first;
    else return static_cast<void>(member), static_cast<void>(at), std::string_view();
  }
  Scalar item(const void* member, std::size_t at) const override {
    if constexpr (kMap) return scalar(place(member, at)->second);
    else if constexpr (kBits) return static_cast<bool>(*place(member, at));
    else if constexpr (kList) return scalar(*place(member, at));
    else return static_cast<void>(member), static_cast<void>(at), Scalar();
  }
  Ojson itemJson(const void* member, std::size_t at) const override {
    if constexpr (kMap) return Ojson(place(member, at)->second);
    else if constexpr (kBits) return Ojson(static_cast<bool>(*place(member, at)));
    else if constexpr (kList) return Ojson(*place(member, at));
    else return static_cast<void>(member), static_cast<void>(at), Ojson();
  }
  bool write(void* member, const Ojson& value) const override {
    Value read{};
    if (!Parse(value, read)) return false;
    *static_cast<Member*>(member) = std::move(read);
    return true;
  }
  void copy(void* member, const void* from) const override { *static_cast<Member*>(member) = *static_cast<const Member*>(from); }

 private:
  // whether a type is a map, or a container: by overload, as GCC before 14 takes no member template specialized here
  template <class T>
  static std::true_type keyed(typename T::mapped_type*);
  template <class T>
  static std::false_type keyed(...);
  template <class T>
  static std::true_type filled(typename T::value_type*);
  template <class T>
  static std::false_type filled(...);
  static constexpr bool kMap = decltype(keyed<Value>(nullptr))::value;
  static constexpr bool kList = decltype(filled<Value>(nullptr))::value && !kMap && !std::is_same_v<Value, std::string>;
  static constexpr bool kBits = std::is_same_v<Value, std::vector<bool>>;  // its members are no bools to refer to

  static const Value& of(const void* member) {
    if constexpr (std::is_same_v<Member, Value>) return *static_cast<const Value*>(member);
    else return **static_cast<const Member*>(member);
  }
  static auto place(const void* member, std::size_t at) {
    return std::next(of(member).begin(), static_cast<std::ptrdiff_t>(at));
  }
  template <class T>
  static Scalar scalar(const T& v) {
    if constexpr (std::is_same_v<T, std::string>) return std::string_view(v);
    else if constexpr (std::is_same_v<T, std::int64_t> || std::is_same_v<T, double> || std::is_same_v<T, bool>) return v;
    else return static_cast<void>(v), Scalar();
  }

  std::vector<std::string> words_;
};

/// A field of one instance: its type, its member, the member of a new instance; no type for none.
struct Field {
  const FieldType* type = nullptr;
  void* member = nullptr;
  const void* initial = nullptr;
  bool defaulted = false;  ///< a new instance has a value for it, its default
  bool held = false;       ///< held down the containment tree (DS-962)
  explicit operator bool() const { return type != nullptr; }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_FIELD_HPP
