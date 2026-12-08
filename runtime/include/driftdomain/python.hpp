// driftdomain: what every generated binding shares — Pydantic's lax reading of Python values,
// its ValidationError, parcels-style Python enums, and the per-instance cache of Python values.
#ifndef DRIFTDOMAIN_PYTHON_HPP
#define DRIFTDOMAIN_PYTHON_HPP

#include <nanobind/nanobind.h>
#include <nanobind/stl/string.h>

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "driftdomain/field_error.hpp"

namespace dd {

namespace nb = nanobind;

/// An attribute of an importable module, imported once and kept to the end of the process.
inline nb::handle imported(const std::string& module, const std::string& attr) {
  static std::map<std::string, nb::object*> cache;
  const std::string key = module + "." + attr;
  auto it = cache.find(key);
  if (it == cache.end()) it = cache.emplace(key, new nb::object(nb::module_::import_(module.c_str()).attr(attr.c_str()))).first;
  return *it->second;
}

/// A Python enum member by its value: Status("OPEN") of parcels.dev.status.
inline nb::object py_enum(const char* module, const char* cls, const char* value) { return imported(module, cls)(value); }

inline nb::object frozenset(const nb::list& items) { return imported("builtins", "frozenset")(items); }

struct Errors {
  std::vector<FieldError> items;
  bool empty() const { return items.empty(); }
  void add(const std::string& loc, const std::string& type, const std::string& msg = "") { items.push_back({loc, type, msg}); }
  void add_all(const std::vector<FieldError>& more, const std::string& prefix) {
    for (const auto& e : more) items.push_back({prefix + e.loc, e.type, e.msg});
  }

  /// pydantic_core.ValidationError with every error, as a Pydantic model raises it.
  [[noreturn]] void raise(const char* title, nb::handle input) const {
    nb::list line_errors;
    for (const auto& e : items) {
      nb::dict d;
      d["type"] = e.type;
      nb::list loc;
      std::string part;
      for (char c : e.loc + ".") {
        if (c == '.') {
          if (!part.empty()) loc.append(part);
          part.clear();
        } else {
          part += c;
        }
      }
      d["loc"] = nb::tuple(loc);
      d["input"] = input;
      if (e.type == "value_error") {
        nb::dict ctx;
        ctx["error"] = imported("builtins", "ValueError")(e.msg);
        d["ctx"] = ctx;
      } else if (e.type == "enum") {
        nb::dict ctx;
        ctx["expected"] = e.msg;
        d["ctx"] = ctx;
      }
      line_errors.append(d);
    }
    nb::object exc = imported("pydantic_core", "ValidationError").attr("from_exception_data")(title, line_errors);
    PyErr_SetObject(reinterpret_cast<PyObject*>(Py_TYPE(exc.ptr())), exc.ptr());
    throw nb::python_error();
  }
};

[[noreturn]] inline void frozen(const char* title, const std::string& field, nb::handle value) {
  Errors e;
  e.add(field, "frozen_instance");
  e.raise(title, value);
}

// ---- Pydantic's lax mode ----
inline std::optional<std::string> as_str(nb::handle v) {
  if (!nb::isinstance<nb::str>(v)) return std::nullopt;
  if (nb::hasattr(v, "value")) {  // a str Enum gives its value
    nb::object value = v.attr("value");
    if (nb::isinstance<nb::str>(value)) return nb::cast<std::string>(value);
  }
  return nb::cast<std::string>(v);
}
inline std::optional<int64_t> as_int(nb::handle v) {
  if (nb::isinstance<nb::bool_>(v)) return nb::cast<bool>(v) ? 1 : 0;
  if (nb::isinstance<nb::int_>(v)) return nb::cast<int64_t>(v);
  if (nb::isinstance<nb::str>(v)) {
    const std::string s = nb::cast<std::string>(v);
    if (!s.empty() && s.find_first_not_of("+-0123456789") == std::string::npos) return std::stoll(s);
  }
  return std::nullopt;
}
inline std::optional<double> as_float(nb::handle v) {
  if (nb::isinstance<nb::float_>(v) || nb::isinstance<nb::int_>(v)) return nb::cast<double>(v);
  return std::nullopt;
}
inline std::optional<bool> as_bool(nb::handle v) {
  if (nb::isinstance<nb::bool_>(v)) return nb::cast<bool>(v);
  if (nb::isinstance<nb::int_>(v)) {
    const auto i = nb::cast<int64_t>(v);
    if (i == 0 || i == 1) return i == 1;
  }
  if (nb::isinstance<nb::str>(v)) {
    const std::string s = nb::cast<std::string>(v);
    if (s == "true" || s == "True" || s == "1" || s == "yes" || s == "on") return true;
    if (s == "false" || s == "False" || s == "0" || s == "no" || s == "off") return false;
  }
  return std::nullopt;
}
inline bool is_iterable(nb::handle v) { return !nb::isinstance<nb::str>(v) && nb::hasattr(v, "__iter__"); }

/// A field read from a mapping (dict input) or an object (another model with these attributes).
inline nb::object field_of(nb::handle input, bool mapping, const char* name) {
  if (mapping) {
    nb::dict d = nb::borrow<nb::dict>(input);
    return d.contains(name) ? nb::borrow(d[name]) : nb::object();
  }
  return nb::hasattr(input, name) ? nb::borrow(input.attr(name)) : nb::object();
}

// ---- the instance's Python state: the cache of field values and the private attributes ----
inline nb::dict state(nb::handle self) { return nb::borrow<nb::dict>(nb::getattr(self, "__dict__")); }

/// The field's Python value, built on its first read: a frozen model never changes it.
inline nb::object cached(nb::handle self, const char* field, const std::function<nb::object()>& build) {
  nb::dict d = state(self);
  if (d.contains(field)) return nb::borrow(d[field]);
  nb::object v = build();
  d[field] = v;
  return v;
}

/// A private attribute that is a mutable dict (Pydantic's PrivateAttr(default_factory=dict)).
inline nb::dict private_dict(nb::handle self, const char* name) {
  nb::dict d = state(self);
  if (!d.contains(name)) d[name] = nb::dict();
  return nb::borrow<nb::dict>(d[name]);
}

inline void hash_mix(std::size_t& h, std::size_t v) { h ^= v + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2); }

}  // namespace dd

#endif  // DRIFTDOMAIN_PYTHON_HPP
