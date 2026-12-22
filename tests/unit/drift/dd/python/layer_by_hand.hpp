// A C layer written by hand for the runtime's unit tests (DS-1364): things with a note, a text, a next, a ref to one, and
// others, a ref to many, whose inverse is before. What a whole domain's does is TestPythonFace's.
#ifndef DD_TEST_LAYER_BY_HAND_HPP
#define DD_TEST_LAYER_BY_HAND_HPP

#include <Python.h>

#include <algorithm>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "drift/dd/python/Module.hpp"
#include "drift/dd/store/Datum.hpp"

struct Hand {
  struct Thing {
    std::string name;
    std::optional<std::string> note;
    std::map<int, std::vector<std::uint32_t>> refs;
    bool gone = false;
  };
  struct Store {
    std::vector<Thing> things;
    std::string error = "as it was told to";
    std::uint64_t writes = 0, reads = 0;
    static inline int alive = 0;
    Store() { ++alive; }
    Store(const Store& other) : things(other.things) { ++alive; }
    ~Store() { --alive; }
  };
  struct Text {
    const char* data;
    std::size_t size;
  };
  struct Finding {
    Text code, severity, message, subject, file;
    std::int64_t line;
    std::uint32_t entity;
    std::int32_t located, fails, apart;
  };
  using Value = drift::dd::store::Datum;
  using Form = drift::dd::python::MemberSpec::Form;
  using Id = std::uint32_t;
  static constexpr int kGone = 2, kType = 4, kAbsent = 5;

  static Thing* at(Store* s, Id e) { return e && e <= s->things.size() && !s->things[e - 1].gone ? &s->things[e - 1] : nullptr; }
  static Text of(const std::string& t) { return {t.data(), t.size()}; }

  static Store* open() { return new Store; }
  static void close(Store* s) { delete s; }
  static const char* error(const Store* s) { return s->error.c_str(); }
  static Store* copy(const Store* s) { return new Store(*s); }
  static const std::uint64_t* writes(const Store* s) { return &s->writes; }
  static int load(Store*, const char*, std::size_t size) { return size ? 0 : 9; }
  // a document given as a value: a map with a key
  static int loadValue(Store*, const Value* document) { return document->type == Value::Map && document->size ? 0 : 9; }
  // an image is the names of the things, a line each
  static int save(Store* s, Text* out) {
    s->error.clear();
    for (const Thing& t : s->things) s->error += t.name + "\n";
    return *out = of(s->error), 0;
  }
  static int restore(Store* s, const char* image, std::size_t size) {
    if (!s->things.empty()) return 6;
    std::string name;
    for (const char c : std::string(image, size)) {
      if (c == '\n') s->things.push_back({name, {}, {}}), name.clear();
      else name += c;
    }
    return 0;
  }
  static int create(Store* s, int, const char* name, std::size_t size, Id* out) {
    s->things.push_back({std::string(name, size), {}, {}});
    *out = static_cast<Id>(s->things.size());
    return 0;
  }
  static int createWith(Store* s, int kind, const char* name, std::size_t size, const std::int32_t* fields, const Value* values, std::size_t count, Id* out) {
    create(s, kind, name, size, out);
    for (std::size_t i = 0; i < count; ++i)
      if (const int refused = set(s, *out, fields[i], &values[i])) return s->things.pop_back(), refused;
    return 0;
  }
  static int destroy(Store* s, Id e) { return ++s->writes, at(s, e) ? (at(s, e)->gone = true, 0) : kGone; }
  static int find(Store* s, int, const char* name, std::size_t size, Id* out) {
    *out = 0;
    for (Id e = 1; e <= s->things.size(); ++e)
      if (at(s, e) && at(s, e)->name == std::string(name, size)) *out = e;
    return 0;
  }
  static int next(Store* s, int, Id after, Id* out) {
    for (Id e = after + 1; e <= s->things.size(); ++e)
      if (at(s, e)) return *out = e, 0;
    return *out = 0, 0;
  }
  static int kindOf(Store* s, Id e, int* kind) { return at(s, e) ? (*kind = 1, 0) : kGone; }
  static int nameOf(Store* s, Id e, Text* out) { return at(s, e) ? (*out = of(at(s, e)->name), 0) : kGone; }
  static int get(Store* s, Id e, int, Value* out) {
    if (!at(s, e)) return kGone;
    ++s->reads;
    return at(s, e)->note ? (out->is(std::string_view(*at(s, e)->note)), 0) : kAbsent;
  }
  static int set(Store* s, Id e, int, const Value* value) {
    if (!at(s, e)) return kGone;
    if (value->type != Value::Text) return kType;
    ++s->writes;
    return at(s, e)->note = std::string(value->as.text, value->size), 0;
  }
  static int unset(Store* s, Id e, int) { return ++s->writes, at(s, e) ? (at(s, e)->note.reset(), 0) : kGone; }
  // a target called odd is of a kind no ref takes
  static int add(Store* s, Id e, int ref, Id target) {
    if (at(s, target)->name == "odd") return kType;
    auto& held = at(s, e)->refs[ref];
    if (std::find(held.begin(), held.end(), target) == held.end()) held.push_back(target);
    return 0;
  }
  static int addName(Store* s, Id e, int ref, const char* name, std::size_t size) {
    Id target = 0;
    find(s, 1, name, size, &target);
    return target ? add(s, e, ref, target) : 0;
  }
  static int remove(Store* s, Id e, int ref, Id target) {
    auto& held = at(s, e)->refs[ref];
    held.erase(std::remove(held.begin(), held.end(), target), held.end());
    return 0;
  }
  static int removeName(Store*, Id, int, const char*, std::size_t) { return 0; }
  static int clear(Store* s, Id e, int ref) { return at(s, e)->refs[ref].clear(), 0; }
  static int give(const std::vector<Id>& ids, Id* out, std::size_t room, std::size_t* count) {
    std::copy_n(ids.begin(), std::min(room, ids.size()), out);
    return *count = ids.size(), 0;
  }
  static int targets(Store* s, Id e, int ref, Id* out, std::size_t room, std::size_t* count) { return give(at(s, e)->refs[ref], out, room, count); }
  static int sources(Store* s, Id e, int, Id* out, std::size_t room, std::size_t* count) {
    std::vector<Id> from;
    for (Id f = 1; f <= s->things.size(); ++f)
      if (at(s, f) && std::count(at(s, f)->refs[3].begin(), at(s, f)->refs[3].end(), e)) from.push_back(f);
    return give(from, out, room, count);
  }
  static int check(Store* s, std::size_t* count) { return *count = s->things.size(), 0; }
  static int findingAt(Store* s, std::size_t i, Finding* out) {
    static const std::string code = "W-A", severity = "warning", file = "a.dd";
    *out = {of(code), of(severity), of(s->things[i].name), of(code), of(file), 7, static_cast<Id>(i + 1), i == 0, 0, 1};
    return 0;
  }
  static int findingsJson(Store*, Text* out) { return *out = {"{}", 2}, 0; }

  static constexpr const char* kName = "hand";
  static constexpr const char* kDomain = "by-hand";
  static constexpr const char* kDoc = "Things.";
  static constexpr const char* kStore = "hand.Store";
  static constexpr const char* kEntity = "hand.Entity";
  static constexpr const char* kRefs = "hand.Refs";
  static constexpr const char* kFinding = "hand.Finding";
  static const std::vector<drift::dd::python::KindSpec>& kinds() {
    static const std::vector<drift::dd::python::KindSpec> all{
        {"hand.Thing", -1, "t:thing", {{"note", Form::Text, 1, false, 0, 1}, {"next", Form::One, 2}, {"others", Form::Many, 3}, {"before", Form::Inverse, 1}}, 2}};
    return all;
  }
  static const std::vector<drift::dd::python::EnumSpec>& enums() {
    static const std::vector<drift::dd::python::EnumSpec> all{{"Note", {{"short", "short"}, {"not_so", "not-so"}}}};
    return all;
  }

  /// The module, made once, and a program of it: the names it leaves; an exception it ends in fails the test.
  static PyObject* module() {
    static PyObject* made = drift::dd::python::Module<Hand>::init();
    return made;
  }
  /// The value of an expression over the module's names, as its repr; an exception's type name when it raises.
  static std::string said(const std::string& expression, const std::string& before = "") {
    using drift::dd::python::Owned;
    const Owned names(PyDict_Copy(PyModule_GetDict(module())));
    PyDict_SetItemString(names.get(), "__builtins__", PyEval_GetBuiltins());
    const Owned program(Py_CompileString(before.c_str(), "before", Py_file_input)), asked(Py_CompileString(expression.c_str(), "asked", Py_eval_input));
    const Owned ran(program.get() ? PyEval_EvalCode(program.get(), names.get(), names.get()) : nullptr);
    const Owned value(ran.get() && asked.get() ? PyEval_EvalCode(asked.get(), names.get(), names.get()) : nullptr);
    if (value.get()) return text(Owned(PyObject_Repr(value.get())).get());
    return raised();
  }
  /// The type name of the exception that is set, taken; empty for none.
  static std::string raised() {
    PyObject *type = nullptr, *value = nullptr, *trace = nullptr;
    PyErr_Fetch(&type, &value, &trace);
    const drift::dd::python::Owned a(type), b(value), c(trace);
    return type ? text(drift::dd::python::Owned(PyObject_GetAttrString(type, "__name__")).get()) : "";
  }
  static std::string text(PyObject* object) {
    Py_ssize_t size = 0;
    const char* data = PyUnicode_AsUTF8AndSize(object, &size);
    return data ? std::string(data, static_cast<std::size_t>(size)) : "?";
  }
};

#endif
