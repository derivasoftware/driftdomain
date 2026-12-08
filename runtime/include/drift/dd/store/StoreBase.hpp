#ifndef DRIFTDOMAIN_DD_STORE_STOREBASE_HPP
#define DRIFTDOMAIN_DD_STORE_STOREBASE_HPP

#include <algorithm>
#include <nlohmann/json.hpp>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "drift/dd/store/Instance.hpp"
#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/StoreFinding.hpp"

namespace drift {
namespace dd {
namespace store {

/// What every generated store shares: its instances interned to ints in load order, the findings it reports, histories
/// and the byte form of the findings document. A generated Store derives from it.
class StoreBase {
 public:
  std::vector<Instance> instances;
  std::unordered_map<std::string, int> byName;  ///< qualified name -> id
  std::vector<StoreFinding> findings;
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
    const Ojson& a = h[h.size() - 2];
    const Ojson& b = h[h.size() - 1];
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
    std::sort(findings.begin(), findings.end(), StoreFinding::before);
    findings.erase(std::unique(findings.begin(), findings.end()), findings.end());
    Ojson list = Ojson::array();
    for (const auto& f : findings) {
      Ojson o;
      o["code"] = f.code;
      o["severity"] = f.severity;
      o["subject"] = f.subject;
      o["message"] = f.message;
      if (f.located) o["location"] = Ojson{{"file", f.file}, {"line", f.line}};
      list.push_back(o);
    }
    return Ojson{{"findings", list}}.dump(2) + "\n";
  }

  static std::string number(double v) {
    std::string s = nlohmann::json(v).dump();
    return s;
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_STOREBASE_HPP
