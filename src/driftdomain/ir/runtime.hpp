// driftdomain's store runtime (dd-ir/0 spike): what every generated store shares. Findings in the IR's form,
// instances interned to ints in load order, relation tables indexed both ways, histories, the skip of a rule that
// reads an absent value, and the byte form of the findings document.
#ifndef DRIFTDOMAIN_IR_RUNTIME_HPP
#define DRIFTDOMAIN_IR_RUNTIME_HPP

#include <algorithm>
#include <cstdint>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <tuple>
#include <type_traits>
#include <unordered_map>
#include <utility>
#include <vector>

namespace dd {

using ojson = nlohmann::ordered_json;

/// Thrown when an expression reads an absent value: the rule or check is skipped for that binding.
struct Skip {};

struct Finding {
  std::string code, severity, subject, message, file;
  long line = 0;
  bool located = false;
  bool operator<(const Finding& o) const {
    return std::tie(located, file, line, code, subject, message) < std::tie(o.located, o.file, o.line, o.code, o.subject, o.message);
  }
  bool operator==(const Finding& o) const {
    return std::tie(located, file, line, code, severity, subject, message) ==
           std::tie(o.located, o.file, o.line, o.code, o.severity, o.subject, o.message);
  }
};

/// One instance as the store knows it whatever its kind: where its typed value lives and what was written.
struct Instance {
  int kind = -1;               ///< the generated kind id, -1 when no loaded domain declares it
  std::size_t index = 0;       ///< its place in its kind's typed table
  std::string domain, name;    ///< its domain and bare name
  std::string file;
  long line = 0;
  bool located = false;
  std::set<std::string> present;  ///< the attributes it has a value for (written, or by default)
  std::vector<ojson> history;     ///< its past versions, oldest first
  std::map<std::string, std::vector<std::string>> written;  ///< the names each ref writes, until the store resolves them
  std::set<std::string> keys;  ///< every attribute key it writes (any value) and every ref it writes a target for: written()
  std::string qname() const { return domain + ":" + name; }
};

/// A ref's pairs (from, to), indexed both ways.
struct Relation {
  std::vector<std::pair<int, int>> rows;
  std::unordered_map<int, std::vector<int>> forward, backward;
  void add(int from, int to) {
    rows.emplace_back(from, to);
    forward[from].push_back(to);
    backward[to].push_back(from);
  }
  std::vector<int> targets(int from) const {
    auto it = forward.find(from);
    return it == forward.end() ? std::vector<int>{} : it->second;
  }
  std::vector<int> sources(int to) const {
    auto it = backward.find(to);
    return it == backward.end() ? std::vector<int>{} : it->second;
  }
};

class StoreBase {
 public:
  std::vector<Instance> instances;
  std::unordered_map<std::string, int> byName;  ///< qualified name -> id
  std::vector<Finding> findings;
  std::vector<std::pair<std::string, double>> check_times;  ///< seconds each check took, by code, in run order ("rules" first)

  const Instance& at(int id) const { return instances[static_cast<std::size_t>(id)]; }

  /// The name a message writes: bare in the rule's own domain, qualified otherwise.
  std::string shown(int id, const std::string& domain) const {
    const Instance& i = at(id);
    return i.domain == domain ? i.name : i.qname();
  }
  std::string shown(const std::vector<int>& ids, const std::string& domain) const {
    std::vector<std::string> names;
    for (int id : ids) names.push_back(shown(id, domain));
    std::sort(names.begin(), names.end());
    std::string out;
    for (const auto& n : names) out += (out.empty() ? "" : ", ") + n;
    return out;
  }

  void report(const std::string& code, const std::string& severity, int id, const std::string& message) {
    const Instance& i = at(id);
    findings.push_back({code, severity, i.qname(), message, i.file, i.line, i.located});
  }

  /// changed(key): the last two versions of the history differ on key.
  bool changed(int id, const std::string& key) const {
    const auto& h = at(id).history;
    if (h.size() < 2) return false;
    const ojson& a = h[h.size() - 2];
    const ojson& b = h[h.size() - 1];
    const bool ina = a.contains(key), inb = b.contains(key);
    if (ina != inb) return true;
    return ina && a[key] != b[key];
  }

  static bool contains(const std::vector<int>& set, int id) { return std::find(set.begin(), set.end(), id) != set.end(); }
  static bool same(std::vector<int> a, std::vector<int> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    a.erase(std::unique(a.begin(), a.end()), a.end());
    b.erase(std::unique(b.begin(), b.end()), b.end());
    return a == b;
  }

  /// The findings document, sorted, each written once, indented by two, with one trailing newline.
  std::string document() {
    std::sort(findings.begin(), findings.end());
    findings.erase(std::unique(findings.begin(), findings.end()), findings.end());
    ojson list = ojson::array();
    for (const auto& f : findings) {
      ojson o;
      o["code"] = f.code;
      o["severity"] = f.severity;
      o["subject"] = f.subject;
      o["message"] = f.message;
      if (f.located) o["location"] = ojson{{"file", f.file}, {"line", f.line}};
      list.push_back(o);
    }
    return ojson{{"findings", list}}.dump(2) + "\n";
  }

  static std::string number(double v) {
    std::string s = nlohmann::json(v).dump();
    return s;
  }
};

/// base(x): the text up to its last '-' when what follows is one or more digits, else the whole text.
inline std::string base_of(const std::string& t) {
  const auto dash = t.rfind('-');
  if (dash == std::string::npos || dash + 1 == t.size()) return t;
  for (std::size_t i = dash + 1; i < t.size(); ++i)
    if (t[i] < '0' || t[i] > '9') return t;
  return t.substr(0, dash);
}

/// revision(x): that trailing number; none (the read is absent: Skip) when the text has no such tail.
inline std::int64_t revision_of(const std::string& t) {
  if (base_of(t) == t) throw Skip{};
  return std::stoll(t.substr(t.rfind('-') + 1));
}

/// intersects(a, b) on two sets of entities: they share an id.
inline bool intersects(const std::vector<int>& a, const std::vector<int>& b) {
  for (int x : a)
    if (std::find(b.begin(), b.end(), x) != b.end()) return true;
  return false;
}
/// intersects(a, b) on two collections of values: they share a member, compared by its JSON.
template <class A, class B>
bool intersects(const A& a, const B& b) {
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
        if (ojson(x) == ojson(y)) return true;
    return false;
  }
}

/// changed-keys(a, b, except): the keys whose values differ between two maps (a key on one side only counts), sorted,
/// the excepted ones left out.
inline std::vector<std::string> changed_keys(const std::map<std::string, std::string>& a,
                                             const std::map<std::string, std::string>& b,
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
inline std::string joined(const std::vector<std::string>& xs) {
  std::string out;
  for (const auto& x : xs) out += (out.empty() ? "" : ", ") + x;
  return out;
}

/// A message template filled: {key} replaced by what `value` gives for key.
template <class F>
std::string fill(const std::string& text, F value) {
  std::string out;
  for (std::size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '{') {
      const std::size_t end = text.find('}', i);
      if (end != std::string::npos) {
        out += value(text.substr(i + 1, end - i - 1));
        i = end;
        continue;
      }
    }
    out += text[i];
  }
  return out;
}

}  // namespace dd

#endif  // DRIFTDOMAIN_IR_RUNTIME_HPP
