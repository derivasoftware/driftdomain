#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLEFACTS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLEFACTS_HPP

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/Tables.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// What the rules a document writes read (DS-960), over Tables: dd's engine and a generated store both read the facts
/// through it. The words are the domain's: a kind by its short name, a relation by a ref's name or its inverse's,
/// `contains` for every ref whose base is contains, a flag a bool attribute, a field an attribute; an entity by its
/// instance's name.
class TableFacts : public Facts {
 public:
  explicit TableFacts(const Tables& tables) : tables_(tables) {
    for (std::size_t k = 0; k < tables_.kinds.size(); ++k) {
      const TableKind& kind = tables_.kinds[k];
      kinds_[kind.word].push_back(static_cast<int>(k));
      for (const TableField& a : kind.attributes) {
        if (a.name.find('*') == std::string::npos) fields_.insert(a.name);  // a family (local.*) is no one name
        if (a.flag) flags_.insert(a.name);
      }
      for (const auto& r : kind.refs) declaring_[r.second].push_back(static_cast<int>(k));
    }
    const std::size_t n = tables_.instances.size();
    instances_.reserve(n);
    first_.resize(n);
    for (std::size_t i = 0; i < n; ++i) {
      const TableInstance& in = tables_.instances[i];
      first_[i] = instances_.emplace(in.name, static_cast<int>(i)).first->second;  // a name is its first instance
      if (first_[i] == static_cast<int>(i)) byName_.push_back(static_cast<int>(i));
      for (const auto& [field, value] : in.attributes) written_[field].insert(value.text);
    }
    std::sort(byName_.begin(), byName_.end(), [this](int a, int b) { return nameOf(a) < nameOf(b); });
    rank_.assign(n, 0);
    for (std::size_t r = 0; r < byName_.size(); ++r) rank_[static_cast<std::size_t>(byName_[r])] = static_cast<int>(r);
    for (const int i : byName_) {
      const std::string kind = kindOf(nameOf(i));
      if (!kind.empty()) members_[kind].push_back(nameOf(i));
    }
    for (std::size_t i = 0; i < n; ++i) link(static_cast<int>(i));
    for (Relation& r : relations_) r.settle(rank_);
    held_.settle(rank_);
    heldCounts_.assign(n, kUncounted);
  }

  bool kind(const std::string& word) const override { return kinds_.count(word) > 0; }
  std::vector<std::string> kinds() const override {
    std::vector<std::string> out;
    for (const auto& k : kinds_) out.push_back(k.first);
    return out;
  }
  bool flag(const std::string& word) const override { return flags_.count(word) > 0; }
  bool relation(const std::string& word) const override {
    for (const TableRef& r : tables_.refs)
      if (r.name == word || r.inverse == word || (word == "contains" && r.contains)) return true;
    return false;
  }
  bool joins(const std::string& relation, const std::string& kind, bool from) const override {
    const auto named = kinds_.find(kind);
    if (named == kinds_.end()) return true;
    for (std::size_t r = 0; r < tables_.refs.size(); ++r) {
      const TableRef& ref = tables_.refs[r];
      if ((ref.name == relation || (relation == "contains" && ref.contains)) && stands(static_cast<int>(r), named->second, from)) return true;
    }
    for (std::size_t r = 0; r < tables_.refs.size(); ++r)  // an inverse, read backward: it leaves what the ref reaches
      if (tables_.refs[r].inverse == relation && stands(static_cast<int>(r), named->second, !from)) return true;
    return false;
  }
  FieldSpec field(const std::string& name) const override {
    FieldSpec spec;
    spec.closed = true;
    for (const TableKind& k : tables_.kinds)
      for (const TableField& a : k.attributes) {
        if (a.name != name) continue;
        spec.declared = true;
        spec.closed = spec.closed && a.closed;
        if (a.closed) spec.values.insert(a.values.begin(), a.values.end());
        break;  // a kind's first attribute of that name
      }
    spec.closed = spec.closed && spec.declared;
    return spec;
  }
  std::set<std::string> fields() const override { return fields_; }

  bool declared(const std::string& id) const override { return instances_.count(id) > 0; }
  std::string kindOf(const std::string& id) const override {
    const TableInstance* in = find(id);
    return !in || in->kind < 0 ? "" : tables_.kinds[static_cast<std::size_t>(in->kind)].word;
  }
  bool written(const std::string& field) const override { return written_.count(field) > 0; }
  bool written(const std::string& field, const std::string& value) const override {
    const auto it = written_.find(field);
    return it != written_.end() && it->second.count(value) > 0;
  }
  std::set<std::string> writtenFields() const override {
    std::set<std::string> out;
    for (const auto& w : written_) out.insert(w.first);
    return out;
  }

  std::vector<std::string> members(const std::string& kind) const override {
    const auto it = members_.find(kind);
    return it == members_.end() ? std::vector<std::string>() : it->second;
  }
  std::vector<std::string> targets(const std::string& relation, const std::string& from) const override {
    const Relation* r = named(relation);
    return r ? names(r->forward.of(idOf(from))) : std::vector<std::string>();
  }
  std::vector<std::string> sources(const std::string& relation, const std::string& to) const override {
    const Relation* r = named(relation);
    return r ? names(r->backward.of(idOf(to))) : std::vector<std::string>();
  }
  std::vector<std::string> holdersOf(const std::string& relation) const override {
    const Relation* r = named(relation);
    return r ? names({r->holders.data(), r->holders.data() + r->holders.size()}) : std::vector<std::string>();  // by name
  }
  std::string parentOf(const std::string& id) const override {
    const Span from = held_.backward.of(idOf(id));  // the first that holds it, as written
    return from.first == from.second ? "" : nameOf(*from.first);
  }
  std::vector<std::string> children(const std::string& id) const override { return names(held_.forward.of(idOf(id))); }
  /// The box an entity is declared in: the first target of its `about`, the ref by which ds's export says where an
  /// artefact is written (DS-1017); "" for none.
  std::string declaredIn(const std::string& id) const override {
    const Relation* r = named(kDeclaredIn);
    if (!r) return "";
    const Span to = r->forward.of(idOf(id));
    return to.first == to.second ? "" : nameOf(*to.first);
  }
  static constexpr const char* kDeclaredIn = "about";
  /// What ds's Entity::field gives: the text written, a list's members joined by ", "; "" for one not written.
  std::string fieldOf(const std::string& id, const std::string& field) const override {
    const TableInstance* in = find(id);
    if (!in) return "";
    if (field == "name") return entityName(id);
    if (field == "id") return id;
    const auto value = in->attributes.find(field);
    if (value == in->attributes.end()) return "";
    if (!value->second.list) return value->second.text;
    std::string out;
    for (const std::string& member : value->second.members) out += (out.empty() ? "" : ", ") + member;
    return out;
  }
  std::string propertyOf(const std::string& id, const std::string& property) const override {
    if (!find(id)) return "";
    if (property == "kind") return kindOf(id);
    return property == "name" ? entityName(id) : id;
  }
  bool flagged(const std::string& id, const std::string& flag) const override {
    const TableInstance* in = find(id);
    if (!in) return false;
    const auto value = in->attributes.find(flag);
    return value != in->attributes.end() && value->second.isTrue;
  }
  /// What ds's Facts::argsTo gives: the first thing the call calls, its parameters by name, each with the argument
  /// written in its place.
  std::vector<std::pair<std::string, std::string>> argsTo(const std::string& call) const override {
    std::vector<std::pair<std::string, std::string>> out;
    const std::vector<std::string> called = targets("calls", call);
    const TableInstance* message = find(call);
    const TableInstance* op = called.empty() ? nullptr : find(called.front());
    if (!message || !op) return out;
    const auto params = op->attributes.find("params");
    const std::vector<std::string> names = params == op->attributes.end() ? std::vector<std::string>() : parameterNames(params->second);
    const auto args = message->attributes.find("args");
    if (args == message->attributes.end() || !args->second.list) return out;
    for (std::size_t i = 0; i < names.size() && i < args->second.members.size(); ++i) out.push_back({names[i], args->second.members[i]});
    return out;
  }

  /// The names of a callable's parameters, from its params ("msg: int, tag: string", or one "name: type" each).
  static std::vector<std::string> parameterNames(const TableValue& params) {
    std::vector<std::string> written;
    if (params.list) {
      written = params.members;
    } else if (params.quoted) {
      for (std::size_t from = 0; from < params.text.size();) {
        const std::size_t comma = params.text.find(',', from);
        written.push_back(params.text.substr(from, comma == std::string::npos ? std::string::npos : comma - from));
        from = comma == std::string::npos ? params.text.size() : comma + 1;
      }
    }
    std::vector<std::string> out;
    for (const std::string& p : written) {
      const std::size_t start = p.find_first_not_of(' ');
      const std::size_t colon = p.find(':');
      if (start != std::string::npos) out.push_back(p.substr(start, (colon == std::string::npos ? p.size() : colon) - start));
    }
    for (std::string& name : out)
      while (!name.empty() && name.back() == ' ') name.pop_back();
    return out;
  }
  /// An entity's name as ds names it, from its id: what follows the last ::, else the last @ (shop@store::Cart -> Cart,
  /// shop@store -> store, shop -> shop).
  static std::string entityName(const std::string& id) {
    const std::size_t colons = id.rfind("::");
    if (colons != std::string::npos) return id.substr(colons + 2);
    std::string trimmed = id;
    while (!trimmed.empty() && (trimmed.back() == '@' || trimmed.back() == ':')) trimmed.pop_back();
    const std::size_t at = trimmed.rfind('@');
    return at == std::string::npos ? trimmed : trimmed.substr(at + 1);
  }
  std::size_t count(const std::string& kind) const override {
    const auto it = members_.find(kind);
    return it == members_.end() ? 0 : it->second.size();
  }
  /// How many pairs a relation holds, counted on the first ask.
  std::size_t pairs(const std::string& relation) const override {
    const auto known = pairs_.find(relation);
    if (known != pairs_.end()) return known->second;
    const Relation* r = named(relation);
    return pairs_.emplace(relation, r ? r->forward.values.size() : 0).first->second;
  }
  /// How many things an entity holds at any depth, counted on the first ask; a loop ends the count early.
  std::size_t heldCount(const std::string& id) const override {
    const int i = idOf(id);
    return i < 0 ? 0 : heldCount(i);
  }

  /// A kind's short name: logic.rule -> rule.
  static std::string shortName(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    return dot == std::string::npos ? name : name.substr(dot + 1);
  }

 private:
  // each ref the instance writes, by its name, its targets in the order written: its name, contains when its base is,
  // its inverse back
  // An instance is held by the first instance of its name (a name is one entity), and so are the pairs.
  using Span = std::pair<const int*, const int*>;
  /// One way of a relation's pairs: each key's values in the order written, the keys in order of their places.
  struct Side {
    std::vector<int> keys;
    std::vector<std::size_t> starts;  ///< where each key's values begin; one more, the end
    std::vector<int> values;
    Span of(int key) const {
      const auto k = std::lower_bound(keys.begin(), keys.end(), key);
      if (key < 0 || k == keys.end() || *k != key) return {nullptr, nullptr};
      const std::size_t at = static_cast<std::size_t>(k - keys.begin());
      return {values.data() + starts[at], values.data() + starts[at + 1]};
    }
    // the pairs, each (key, value), grouped by key, each key's in the order given
    void fill(std::vector<std::pair<int, int>> pairs) {
      std::stable_sort(pairs.begin(), pairs.end(), [](const auto& a, const auto& b) { return a.first < b.first; });
      values.reserve(pairs.size());
      for (const auto& [key, value] : pairs) {
        if (keys.empty() || keys.back() != key) {
          keys.push_back(key);
          starts.push_back(values.size());
        }
        values.push_back(value);
      }
      starts.push_back(values.size());
    }
  };
  /// A relation, by its word: its pairs as written, then both ways, and its sources in the order of their names.
  struct Relation {
    std::vector<std::pair<int, int>> written;  ///< (from, to), as written; emptied once settled
    Side forward;
    Side backward;
    std::vector<int> holders;
    void settle(const std::vector<int>& rank) {
      std::vector<std::pair<int, int>> back;
      back.reserve(written.size());
      for (const auto& [from, to] : written) back.emplace_back(to, from);
      forward.fill(std::move(written));
      backward.fill(std::move(back));
      written = {};
      holders = forward.keys;
      std::sort(holders.begin(), holders.end(), [&rank](int a, int b) { return rank[static_cast<std::size_t>(a)] < rank[static_cast<std::size_t>(b)]; });
    }
  };

  void link(int i) {
    const TableInstance& in = tables_.instances[static_cast<std::size_t>(i)];
    if (in.kind < 0) return;
    const int from = first_[static_cast<std::size_t>(i)];
    const TableKind& kind = tables_.kinds[static_cast<std::size_t>(in.kind)];
    for (const auto& [name, to] : in.refs) {
      const auto r = kind.refs.find(name);
      if (r == kind.refs.end()) continue;
      const TableRef& ref = tables_.refs[static_cast<std::size_t>(r->second)];
      // by place: a word met for the first time grows relations_, and a reference into it would not outlive that
      const std::size_t named = word(ref.name);
      const std::size_t inverse = ref.inverse.empty() ? kNone : word(ref.inverse);
      const std::size_t contains = ref.contains ? word("contains") : kNone;
      for (const int t : to) {
        const int target = first_[static_cast<std::size_t>(t)];
        relations_[named].written.emplace_back(from, target);
        if (inverse != kNone) relations_[inverse].written.emplace_back(target, from);
        if (contains == kNone) continue;
        relations_[contains].written.emplace_back(from, target);
        held_.written.emplace_back(from, target);
      }
    }
  }
  static constexpr std::size_t kNone = static_cast<std::size_t>(-1);
  // the place of a relation's word in relations_, made on its first use
  std::size_t word(const std::string& w) {
    const auto it = words_.find(w);
    if (it != words_.end()) return it->second;
    words_.emplace(w, relations_.size());
    relations_.emplace_back();
    return relations_.size() - 1;
  }
  const Relation* named(const std::string& w) const {
    const auto it = words_.find(w);
    return it == words_.end() ? nullptr : &relations_[it->second];
  }
  int idOf(const std::string& name) const {
    const auto it = instances_.find(name);
    return it == instances_.end() ? -1 : it->second;
  }
  const std::string& nameOf(int i) const { return tables_.instances[static_cast<std::size_t>(i)].name; }
  std::vector<std::string> names(Span s) const {
    std::vector<std::string> out;
    out.reserve(static_cast<std::size_t>(s.second - s.first));
    for (const int* i = s.first; i != s.second; ++i) out.push_back(nameOf(*i));
    return out;
  }
  std::size_t heldCount(int i) const {
    std::size_t& known = heldCounts_[static_cast<std::size_t>(i)];
    if (known != kUncounted) return known;
    known = 0;  // while it is counted: a loop back to it adds nothing
    std::size_t n = 0;
    const Span kids = held_.forward.of(i);
    for (const int* kid = kids.first; kid != kids.second; ++kid) n += 1 + heldCount(*kid);
    return heldCounts_[static_cast<std::size_t>(i)] = n;
  }
  static constexpr std::size_t kUncounted = static_cast<std::size_t>(-1);
  const TableInstance* find(const std::string& id) const {
    const auto it = instances_.find(id);
    return it == instances_.end() ? nullptr : &tables_.instances[static_cast<std::size_t>(it->second)];
  }
  bool isA(int kind, int ancestor) const {
    for (int k = kind; k >= 0; k = tables_.kinds[static_cast<std::size_t>(k)].parent)
      if (k == ancestor) return true;
    return false;
  }
  // the kinds an entity of `kind`'s kinds can be of, and those it is of: derived and base kinds both
  std::set<int> related(const std::vector<int>& kind) const {
    std::set<int> out;
    for (const int k : kind)
      for (int d = 0; d < static_cast<int>(tables_.kinds.size()); ++d)
        if (isA(d, k) || isA(k, d)) out.insert(d);
    return out;
  }
  // whether an entity of the kinds `kind` names can stand at the end of the ref (`declaring`: the end that declares it)
  bool stands(int r, const std::vector<int>& kind, bool declaring) const {
    const TableRef& ref = tables_.refs[static_cast<std::size_t>(r)];
    if (!declaring && ref.anyKind) return true;
    const auto has = declaring_.find(r);
    for (const int d : related(kind)) {
      if (!declaring)
        for (const int t : ref.targets)
          if (isA(d, t)) return true;
      if (declaring && has != declaring_.end() && std::find(has->second.begin(), has->second.end(), d) != has->second.end()) return true;
    }
    return false;
  }

  const Tables& tables_;
  std::map<std::string, std::vector<int>> kinds_;  // short name -> kinds
  std::set<std::string> flags_;
  std::set<std::string> fields_;
  std::map<int, std::vector<int>> declaring_;  // ref -> the kinds that have it
  std::unordered_map<std::string, int> instances_;  // name -> its first instance
  std::vector<int> first_;   // instance -> the first instance of its name
  std::vector<int> byName_;  // the first instance of each name, in the order of the names
  std::vector<int> rank_;    // such an instance -> its place in byName_
  std::map<std::string, std::set<std::string>> written_;  // field -> the values written
  std::map<std::string, std::vector<std::string>> members_;  // short kind -> its instances, by name
  std::map<std::string, std::size_t> words_;  // a relation's word -> its place in relations_
  std::vector<Relation> relations_;
  Relation held_;  // holder -> what it holds, by every ref whose base is contains, as written
  mutable std::map<std::string, std::size_t> pairs_;          // word -> how many pairs, once asked
  mutable std::vector<std::size_t> heldCounts_;               // holder -> how many it holds at any depth, once asked
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLEFACTS_HPP
