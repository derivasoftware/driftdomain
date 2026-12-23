#ifndef DRIFTDOMAIN_DD_STORE_VALUES_HPP
#define DRIFTDOMAIN_DD_STORE_VALUES_HPP

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <iterator>
#include <map>
#include <set>
#include <string>
#include <type_traits>
#include <vector>

#include "drift/dd/store/ByText.hpp"
#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/Skip.hpp"

namespace drift {
namespace dd {
namespace store {

/// The calls a generated check makes on values: a name's base and revision, the values an enum attribute holds outside its enum, a name's stem and whether two names are one
/// edit apart, a type without its qualifiers, a text split and a list made unique, whether two collections meet, the keys two maps differ
/// on, and a message's text. The engine makes the same calls through these, so the two judge alike.
class Values {
 public:
  /// base(x): the text up to its last '-' when what follows is one or more digits, else the whole text.
  static std::string baseOf(const std::string& t) {
    const auto dash = t.rfind('-');
    if (dash == std::string::npos || dash + 1 == t.size()) return t;
    for (std::size_t i = dash + 1; i < t.size(); ++i)
      if (t[i] < '0' || t[i] > '9') return t;
    return t.substr(0, dash);
  }

  /// revision(x): that trailing number; none (the read is absent: Skip) when the text has no such tail.
  static std::int64_t revisionOf(const std::string& t) {
    if (baseOf(t) == t) throw Skip{};
    return std::stoll(t.substr(t.rfind('-') + 1));
  }

  /// stem(x): the text without a trailing version, the digits at its end, keeping one character: python3 -> python.
  static std::string stem(const std::string& t) {
    std::string out = t;
    while (out.size() > 1 && out.back() >= '0' && out.back() <= '9') out.pop_back();
    return out;
  }

  /// one-edit-apart(a, b): two different texts one insertion, deletion, substitution or swap of two neighbours apart,
  /// as ds's Spelling::oneEditApart judges a misspelling.
  static bool oneEditApart(const std::string& a, const std::string& b) {
    if (a == b) return false;
    if (a.size() == b.size()) {
      std::vector<std::size_t> differ;
      for (std::size_t i = 0; i < a.size() && differ.size() < 3; ++i)
        if (a[i] != b[i]) differ.push_back(i);
      if (differ.size() == 1) return true;
      return differ.size() == 2 && differ[1] == differ[0] + 1 && a[differ[0]] == b[differ[1]] && a[differ[1]] == b[differ[0]];
    }
    const std::string& longer = a.size() > b.size() ? a : b;
    const std::string& shorter = a.size() > b.size() ? b : a;
    if (longer.size() != shorter.size() + 1) return false;
    std::size_t i = 0;
    while (i < shorter.size() && shorter[i] == longer[i]) ++i;
    return shorter.compare(i, std::string::npos, longer, i + 1, std::string::npos) == 0;
  }

  /// split(x, sep): the text cut at each sep, each part without the spaces around it, the empty ones dropped.
  static std::vector<std::string> split(const std::string& t, const std::string& sep) {
    std::vector<std::string> out;
    std::size_t from = 0;
    while (true) {
      const std::size_t at = sep.empty() ? std::string::npos : t.find(sep, from);
      kept(out, t.substr(from, at == std::string::npos ? std::string::npos : at - from));
      if (at == std::string::npos) return out;
      from = at + sep.size();
    }
  }

  /// split-outside-quotes(x, sep): as split, but a sep between double quotes does not cut. A " opens a quote and the
  /// next " closes it; nothing escapes a quote, as in ds's strings; a quote left open runs to the end of the text, so
  /// nothing after it is cut (DS-1088).
  static std::vector<std::string> splitOutsideQuotes(const std::string& t, const std::string& sep) {
    std::vector<std::string> out;
    std::size_t from = 0;
    bool quoted = false;
    for (std::size_t i = 0; i < t.size() && !sep.empty();) {
      if (t[i] == '"') {
        quoted = !quoted;
        ++i;
      } else if (!quoted && t.compare(i, sep.size(), sep) == 0) {
        kept(out, t.substr(from, i - from));
        from = i += sep.size();
      } else {
        ++i;
      }
    }
    kept(out, t.substr(from));
    return out;
  }

  /// A part of a split, without the spaces around it, kept unless nothing is left.
  static void kept(std::vector<std::string>& out, const std::string& part) {
    const std::size_t first = part.find_first_not_of(" \t");
    if (first != std::string::npos) out.push_back(part.substr(first, part.find_last_not_of(" \t") - first + 1));
  }

  /// unqualified(x): a type's text as the idea it commits to, as ds's InterfaceContracts compares two signatures
  /// (DS-958): a word that starts a name and is followed by "::" is dropped with it (ds's WrittenType::unqualified),
  /// outside(x.a): what an attribute typed an enum, or a list or set of one, writes and the enum does not hold, in the
  /// order first written, each once however often written, as ds says each name it does not take once (DS-435,
  /// DS-1163); an empty text, a value that is no text and an unwritten attribute say nothing (DS-1109).
  template <typename C>
  static std::vector<std::string> outside(const Ojson& written, const C& holds) {
    std::vector<std::string> out;
    const auto judge = [&](const Ojson& value) {
      if (!value.is_string()) return;
      const std::string& v = value.get_ref<const std::string&>();
      if (!v.empty() && std::find(std::begin(holds), std::end(holds), v) == std::end(holds) &&
          std::find(out.begin(), out.end(), v) == out.end())
        out.push_back(v);
    };
    if (written.is_array())
      for (const Ojson& value : written) judge(value);
    else
      judge(written);
    return out;
  }

  /// and so is every space. std::map<std::string, int> is map<string,int>.
  static std::string unqualified(const std::string& t) {
    const auto starts = [](char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_'; };
    const auto in = [&starts](char c) { return starts(c) || (c >= '0' && c <= '9'); };
    std::string out;
    out.reserve(t.size());
    std::size_t i = 0;
    while (i < t.size()) {
      if (!in(t[i])) {
        if (!std::isspace(static_cast<unsigned char>(t[i]))) out += t[i];
        ++i;
        continue;
      }
      std::size_t end = i;
      while (end < t.size() && in(t[end])) ++end;
      if (starts(t[i]) && t.compare(end, 2, "::") == 0) {
        i = end + 2;
        continue;
      }
      out.append(t, i, end - i);
      i = end;
    }
    return out;
  }

  /// unique(xs): each member once, sorted.
  template <class T>
  static std::vector<T> unique(std::vector<T> xs) {
    std::sort(xs.begin(), xs.end());
    xs.erase(std::unique(xs.begin(), xs.end()), xs.end());
    return xs;
  }

  /// intersects(a, b) on two sets of entities: they share an id.
  static bool intersects(const std::vector<int>& a, const std::vector<int>& b) {
    for (int x : a)
      if (std::find(b.begin(), b.end(), x) != b.end()) return true;
    return false;
  }
  /// intersects(a, b) on two collections of values: they share a member, compared by its JSON.
  template <class A, class B>
  static bool intersects(const A& a, const B& b) {
    using X = std::decay_t<decltype(*std::begin(a))>;
    using Y = std::decay_t<decltype(*std::begin(b))>;
    if constexpr (std::is_same_v<X, Y>) {
      // the same type on both sides: compared directly (their JSON would be equal exactly when they are)
      for (const auto& x : a)
        for (const auto& y : b)
          if (x == y) return true;
      return false;
    } else {
      for (const auto& x : a)
        for (const auto& y : b)
          if (json(x) == json(y)) return true;
      return false;
    }
  }

  /// A value as JSON, an enum's as its text (DS-1382): bare, JSON would write its number.
  template <class T>
  static Ojson json(const T& value) {
    if constexpr (std::is_enum_v<T>) return Ojson(std::string(ByText::of(value)));
    else return Ojson(value);
  }

  /// A collection of an enum's values as the engine reads it: their texts, in its order (DS-1382).
  template <class C>
  static std::vector<std::string> texts(const C& values) {
    std::vector<std::string> out;
    out.reserve(values.size());
    for (const auto& value : values) out.emplace_back(ByText::of(value));
    return out;
  }

  /// changed-keys(a, b, except): the keys whose values differ between two maps (a key on one side only counts), sorted,
  /// the excepted ones left out.
  static std::vector<std::string> changedKeys(const std::map<std::string, std::string>& a, const std::map<std::string, std::string>& b,
                                              const std::vector<std::string>& except) {
    std::set<std::string> keys;
    for (const auto& [k, v] : a) keys.insert(k);
    for (const auto& [k, v] : b) keys.insert(k);
    std::vector<std::string> out;
    for (const auto& k : keys) {
      if (std::find(except.begin(), except.end(), k) != except.end()) continue;
      auto x = a.find(k), y = b.find(k);
      if (x == a.end() || y == b.end() || x->second != y->second) out.push_back(k);
    }
    return out;
  }

  /// A list's text in a message: its members joined by ", ".
  static std::string joined(const std::vector<std::string>& xs) {
    std::string out;
    for (const auto& x : xs) out += (out.empty() ? "" : ", ") + x;
    return out;
  }

  /// join(list, separator): the members with the separator between each two, as the engine's Calls::join (an empty
  /// member keeps its separators).
  /// same(a, b): the two lists hold the same values, each counted once, in any order.
  template <class T>
  static bool same(std::vector<T> a, std::vector<T> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    a.erase(std::unique(a.begin(), a.end()), a.end());
    b.erase(std::unique(b.begin(), b.end()), b.end());
    return a == b;
  }

  /// unqualified(xs): each member's text without its qualifiers and spaces (DS-958).
  static std::vector<std::string> unqualified(const std::vector<std::string>& xs) {
    std::vector<std::string> out;
    out.reserve(xs.size());
    for (const auto& x : xs) out.push_back(unqualified(x));
    return out;
  }

  /// each(records, key): the key of each record as text; a record that writes no text there gives "", as ds's Param
  /// leaves a parameter's type empty (the engine's Calls::each, DS-958).
  static std::vector<std::string> each(const std::vector<Ojson>& records, const std::string& key) {
    std::vector<std::string> out;
    out.reserve(records.size());
    for (const auto& r : records)
      out.push_back(r.is_object() && r.contains(key) && r[key].is_string() ? r[key].template get<std::string>() : std::string());
    return out;
  }

  /// A record's field, as the engine reads a member of a record (Evaluator::elementMember): absent when the value
  /// is no record, the field is not written, or it is written null.
  static const Ojson& field(const Ojson& record, const std::string& name) {
    if (!record.is_object() || !record.contains(name) || record[name].is_null()) throw Skip{};
    return record[name];
  }

  /// The members of a record's list value, each as written; any other value has none, and a null member makes the
  /// whole absent (Evaluator::elements, Value::literal).
  static const Ojson& items(const Ojson& value) {
    static const Ojson kNone = Ojson::array();
    if (!value.is_array()) return kNone;
    for (const Ojson& x : value)
      if (x.is_null()) throw Skip{};
    return value;
  }

  /// The text a message writes of a record's value (Value::textOf).
  static std::string textOf(const Ojson& value) {
    if (value.is_string()) return value.get<std::string>();
    if (value.is_boolean()) return value.get<bool>() ? "true" : "false";
    if (value.is_null()) return "";
    if (!value.is_array()) return value.dump(-1, ' ', false);
    std::string out;
    for (std::size_t i = 0; i < value.size(); ++i) out += (i ? ", " : "") + textOf(value[i]);
    return out;
  }

  /// A comparison where one side is a record's value, both read as the engine's literals (Comparison::order): numbers
  /// and texts and truths in their order, two lists or records equal or in no order (2), anything else in none.
  static bool compare(const std::string& op, const Ojson& l, const Ojson& r) {
    const int c = order(l, r);
    if (op == "==") return c == 0;
    if (op == "!=") return c != 0;
    if (op == "<") return c < 0;
    if (op == "<=") return c <= 0;
    if (op == ">") return c > 0;
    return c >= 0;
  }

  static int order(const Ojson& l, const Ojson& r) {
    if (l.is_number() && r.is_number()) return three(l.get<double>(), r.get<double>());
    if (l.is_string() && r.is_string()) return three(l.get<std::string>(), r.get<std::string>());
    if (l.is_boolean() && r.is_boolean()) return three(l.get<bool>(), r.get<bool>());
    if ((l.is_array() || l.is_object()) && (r.is_array() || r.is_object())) return l == r ? 0 : 2;
    return 2;
  }

  template <class T>
  static int three(const T& a, const T& b) {
    return a < b ? -1 : (b < a ? 1 : 0);
  }

  /// A record's value among a list's values: equal as written (Evaluator::among).
  template <class C>
  static bool amongJson(const C& xs, const Ojson& x) {
    for (const auto& v : xs)
      if (Ojson(v) == x) return true;
    return false;
  }

  /// The names reached from start through the records' edges `from` -> `to`, sorted, each once; a record that
  /// writes either as no text is no edge (Calls::reachable).
  static std::vector<std::string> reachable(const std::string& start, const std::vector<Ojson>& records,
                                            const std::string& from, const std::string& to) {
    std::map<std::string, std::vector<std::string>> next;
    for (const Ojson& r : records)
      if (r.is_object() && r.contains(from) && r.contains(to) && r[from].is_string() && r[to].is_string())
        next[r[from].get<std::string>()].push_back(r[to].get<std::string>());
    std::set<std::string> seen;
    std::vector<std::string> todo{start};
    while (!todo.empty()) {
      const std::string n = todo.back();
      todo.pop_back();
      for (const std::string& m : next[n])
        if (seen.insert(m).second) todo.push_back(m);
    }
    return std::vector<std::string>(seen.begin(), seen.end());
  }

  /// x among a list's values (Evaluator::among).
  template <class C, class T>
  static bool among(const C& xs, const T& x) {
    return std::find(xs.begin(), xs.end(), x) != xs.end();
  }

  /// first(list): its first value; an empty list reads as absent (Calls::firstOrRest).
  template <class T>
  static const T& first(const std::vector<T>& xs) {
    if (xs.empty()) throw Skip{};
    return xs.front();
  }

  /// rest(list): every value but the first; an empty list reads as absent.
  template <class T>
  static std::vector<T> rest(const std::vector<T>& xs) {
    if (xs.empty()) throw Skip{};
    return std::vector<T>(xs.begin() + 1, xs.end());
  }

  static std::string join(const std::vector<std::string>& xs, const std::string& separator) {
    std::string out;
    for (std::size_t k = 0; k < xs.size(); ++k) out += (k ? separator : "") + xs[k];
    return out;
  }

  /// A message template filled: {key} replaced by what `value` gives for key.
  template <class F>
  static std::string fill(const std::string& text, F value) {
    std::string out;
    std::size_t p = 0;
    while (p < text.size()) {
      const std::size_t open = text.find('{', p);
      if (open == std::string::npos) break;
      if (open + 1 < text.size() && text[open + 1] == '{') {  // {{ writes a brace
        out += plain(text.substr(p, open - p)) + "{";
        p = open + 2;
        continue;
      }
      const std::size_t close = text.find('}', open);
      if (close == std::string::npos) break;
      out += plain(text.substr(p, open - p)) + value(text.substr(open + 1, close - open - 1));
      p = close + 1;
    }
    return out + plain(text.substr(p));
  }

  /// Text outside the keys as a message writes it: }} is one brace (Template::plain).
  static std::string plain(const std::string& text) {
    std::string out;
    for (std::size_t k = 0; k < text.size(); ++k) {
      out += text[k];
      if (text[k] == '}' && k + 1 < text.size() && text[k + 1] == '}') ++k;
    }
    return out;
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_VALUES_HPP
