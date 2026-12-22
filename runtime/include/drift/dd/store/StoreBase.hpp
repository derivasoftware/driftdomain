#ifndef DRIFTDOMAIN_DD_STORE_STOREBASE_HPP
#define DRIFTDOMAIN_DD_STORE_STOREBASE_HPP

#include <algorithm>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "drift/dd/store/Instance.hpp"
#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/QualifiedRoot.hpp"
#include "drift/dd/store/Reopened.hpp"
#include "drift/dd/store/Revisions.hpp"
#include "drift/dd/store/Skip.hpp"
#include "drift/dd/store/StoreFinding.hpp"

namespace drift {
namespace dd {
namespace store {

/// What every generated store shares: its instances interned to ints in load order, the findings it reports, histories
/// and the byte form of the findings document. A generated Store derives from it.
class StoreBase {
 public:
  std::vector<Instance> instances;
  std::unordered_map<std::string, std::vector<int>> byName;  ///< qualified name -> its instances, in load order (DS-957)
  std::vector<StoreFinding> findings;
  std::vector<std::string> notRead;  ///< the domains named and not loaded, first named first (DS-1004)
  std::set<std::string> loaded;      ///< the domains that declare a kind
  /// A domain's own code and severity for a core finding about its instances: (domain, core code) -> (code, severity)
  std::map<std::pair<std::string, std::string>, std::pair<std::string, std::string>> renames;
  /// the severities the domains declare: whether a finding of one fails the check, and whether it is kept apart (DS-963)
  std::map<std::string, std::pair<bool, bool>> severities;
  Revisions revisions;  ///< the kinds whose names carry a revision, and each base's latest (DS-961)
  // What reading an instance found, kept so the free checks can be made again (DS-1363): each by the instance's id, an
  // attribute or a ref by its number in the key table.
  std::set<std::pair<int, int>> refused;         ///< the attributes written with a value not of their type
  std::set<std::pair<int, int>> both;            ///< the names written both as an attribute and as a ref
  std::map<int, std::string> foreign;            ///< the kind written on each instance of a kind nothing loaded declares
  std::vector<Reopened> reopened;                ///< the values written twice that cannot add up
  std::unordered_set<std::string> open;          ///< the names refs write that name nothing loaded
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

  /// A finding about an instance, under its domain's own code and severity when the domain renames it
  /// (Findings::emit).
  void report(const std::string& code, const std::string& severity, int id, const std::string& message) {
    const Instance& i = at(id);
    const auto renamed = renames.find({i.domain, code});
    if (renamed != renames.end()) {
      findings.push_back({renamed->second.first, renamed->second.second, i.qname(), message, i.file, i.line, i.located, id});
      return;
    }
    findings.push_back({code, severity, i.qname(), message, i.file, i.line, i.located, id});
  }

  /// A finding about one instance that sits where another is written, when it is (DS-1016); else where `id` is.
  void report_at(const std::string& code, const std::string& severity, int id, int placed, const std::string& message) {
    report(code, severity, id, message);
    const Instance& p = at(placed);
    if (!p.located) return;
    findings.back().file = p.file;
    findings.back().line = p.line;
    findings.back().located = true;
  }

  /// A finding about an instance, placed where something of it is written: a clause line's part (DS-1019).
  void report_placed(const std::string& code, const std::string& severity, int id, const std::string& file, std::int64_t line,
                     const std::string& message) {
    report(code, severity, id, message);
    findings.back().file = file;
    findings.back().line = line;
    findings.back().located = true;
  }

  /// The one finding of a check with no for: no subject, no location.
  void report_free(const std::string& code, const std::string& severity, const std::string& message) {
    findings.push_back({code, severity, "", message, "", 0, false, -1});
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

  /// The names `ref` writes on the instance, as written: an element of a ref is bound by them (Evaluator::refTargets).
  const std::vector<std::string>& wrote(int id, const std::string& ref) const {
    static const std::vector<std::string> kNone;
    const auto it = at(id).written.find(ref);
    return it == at(id).written.end() ? kNone : it->second;
  }

  /// outside(x.a): what the attribute writes that its enum does not hold, in the order written (Calls::outside, DS-1109).
  const std::vector<std::string>& outside_of(int id, const std::string& attribute) const {
    static const std::vector<std::string> kNone;
    const auto it = at(id).outside.find(attribute);
    return it == at(id).outside.end() ? kNone : it->second;
  }

  /// The target a written name names, by its name or its qualified name (the last such), or -1 for one that names
  /// nothing the ref holds: the engine binds it as the text written.
  int named(const std::vector<int>& targets, const std::string& name) const {
    int hit = -1;
    for (int t : targets) {
      const Instance& i = at(t);
      const bool qualified = name.size() == i.domain.size() + 1 + i.name.size() && name.compare(0, i.domain.size(), i.domain) == 0 &&
                             name[i.domain.size()] == ':' && name.compare(i.domain.size() + 1, std::string::npos, i.name) == 0;
      if (i.name == name || qualified) hit = t;
    }
    return hit;
  }

  /// folder(x): the name of the folder holding the instance's file; one with no location reads as absent.
  std::string folder(int id) const {
    const Instance& i = at(id);
    if (!i.located) throw Skip{};
    const std::size_t slash = i.file.rfind('/');
    const std::string dir = slash == std::string::npos ? "" : i.file.substr(0, slash);
    const std::size_t up = dir.rfind('/');
    return dir.substr(up == std::string::npos ? 0 : up + 1);
  }

  /// An instance an expression reads through: an element bound to a name nothing loaded holds reads as absent.
  static int entity(int id) {
    if (id < 0) throw Skip{};
    return id;
  }

  /// Notes a domain named and not loaded, once, the first named first: an external dependency, never a finding.
  void unread(const std::string& domain) {
    if (std::find(notRead.begin(), notRead.end(), domain) == notRead.end()) notRead.push_back(domain);
  }

  /// The domain prefix of a written name, or empty: QualifiedRoot's one split rule (DS-1004, DS-957).
  static std::string root(const std::string& name) { return QualifiedRoot::of(name); }

  /// Of the instances a qualified name names, the first `takes` accepts, else the first; -1 when none. Instances of
  /// different kinds may share a name, as a spec shares its top package's (DS-957): a ref takes the one of its kind.
  template <class Takes>
  int lookup(const std::string& qualified, Takes takes) const {
    const auto found = byName.find(qualified);
    if (found == byName.end() || found->second.empty()) return -1;
    for (const int id : found->second)
      if (takes(id)) return id;
    return found->second.front();
  }

  /// A name in a domain not loaded: noted as not read, true; a name of no domain or of a loaded one, false.
  bool external(const std::string& name) {
    const std::string domain = root(name);
    if (domain.empty() || loaded.count(domain)) return false;
    unread(domain);
    return true;
  }

  static bool contains(const std::vector<int>& set, int id) { return std::find(set.begin(), set.end(), id) != set.end(); }
  static bool same(std::vector<int> a, std::vector<int> b) {
    std::sort(a.begin(), a.end());
    std::sort(b.begin(), b.end());
    a.erase(std::unique(a.begin(), a.end()), a.end());
    b.erase(std::unique(b.begin(), b.end()), b.end());
    return a == b;
  }

  /// The findings in the document's order, each once.
  void sortFindings() {
    std::sort(findings.begin(), findings.end(), StoreFinding::before);
    findings.erase(std::unique(findings.begin(), findings.end()), findings.end());
  }

  /// The findings document, sorted, each written once, indented by two, with one trailing newline.
  std::string document() {
    sortFindings();
    Ojson list = Ojson::array();
    Ojson coverage = Ojson::array();  // a kept-apart severity's findings, apart, as the engine writes them (DS-963)
    for (const auto& f : findings) {
      Ojson o;
      o["code"] = f.code;
      o["severity"] = f.severity;
      o["subject"] = f.subject;
      o["message"] = f.message;
      if (f.located) o["location"] = Ojson{{"file", f.file}, {"line", f.line}};
      (keptApart(f.severity) ? coverage : list).push_back(o);
    }
    Ojson out{{"findings", list}};
    if (!coverage.empty()) out["coverage"] = coverage;
    if (!notRead.empty()) out["not_read"] = notRead;  // as the engine writes it (DS-1004)
    return out.dump(2) + "\n";
  }

  /// Whether a finding's severity fails the check: the command exits 1, as dd check does (DS-963).
  bool fails() const {
    return std::any_of(findings.begin(), findings.end(), [this](const StoreFinding& f) { return failing(f.severity); });
  }

  bool failing(const std::string& severity) const {
    const auto declared = severities.find(severity);
    return declared != severities.end() ? declared->second.first : severity == "error";  // as Codes::severityRow
  }

  bool keptApart(const std::string& severity) const {
    const auto declared = severities.find(severity);
    return declared != severities.end() ? declared->second.second : severity == "info";  // as Codes::severityRow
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
