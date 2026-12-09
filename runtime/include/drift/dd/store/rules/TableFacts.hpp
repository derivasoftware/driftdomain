#ifndef DRIFTDOMAIN_DD_STORE_RULES_TABLEFACTS_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_TABLEFACTS_HPP

#include <algorithm>
#include <map>
#include <set>
#include <string>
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
    for (std::size_t i = 0; i < tables_.instances.size(); ++i) {
      const TableInstance& in = tables_.instances[i];
      instances_.emplace(in.name, static_cast<int>(i));
      for (const auto& [field, value] : in.attributes) written_[field].insert(value.text);
    }
    for (const auto& [name, i] : instances_) {
      const std::string kind = kindOf(name);
      if (!kind.empty()) members_[kind].push_back(name);
    }
    for (std::size_t i = 0; i < tables_.instances.size(); ++i) link(tables_.instances[i]);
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

  std::vector<std::string> members(const std::string& kind) const override { return listed(members_, kind); }
  std::vector<std::string> targets(const std::string& relation, const std::string& from) const override {
    const auto it = forward_.find(relation);
    return it == forward_.end() ? std::vector<std::string>() : listed(it->second, from);
  }
  std::vector<std::string> sources(const std::string& relation, const std::string& to) const override {
    const auto it = backward_.find(relation);
    return it == backward_.end() ? std::vector<std::string>() : listed(it->second, to);
  }
  std::vector<std::string> holdersOf(const std::string& relation) const override {
    std::vector<std::string> out;
    const auto it = forward_.find(relation);
    if (it != forward_.end())
      for (const auto& from : it->second) out.push_back(from.first);  // a map: in the order of their names
    return out;
  }
  std::string parentOf(const std::string& id) const override {
    const auto it = parent_.find(id);
    return it == parent_.end() ? "" : it->second;
  }
  std::vector<std::string> children(const std::string& id) const override { return listed(children_, id); }
  /// The box an entity is declared in: the first target of its `about`, the ref by which ds's export says where an
  /// artefact is written (DS-1017); "" for none.
  std::string declaredIn(const std::string& id) const override {
    const auto word = forward_.find(kDeclaredIn);
    if (word == forward_.end()) return "";
    const auto from = word->second.find(id);
    return from == word->second.end() || from->second.empty() ? "" : from->second.front();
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
    std::size_t n = 0;
    const auto word = forward_.find(relation);
    if (word != forward_.end())
      for (const auto& from : word->second) n += from.second.size();
    return pairs_.emplace(relation, n).first->second;
  }
  /// How many things an entity holds at any depth, counted on the first ask; a loop ends the count early.
  std::size_t heldCount(const std::string& id) const override {
    const auto known = held_.find(id);
    if (known != held_.end()) return known->second;
    held_[id] = 0;  // while it is counted: a loop back to it adds nothing
    std::size_t n = 0;
    const auto kids = children_.find(id);
    if (kids != children_.end())
      for (const std::string& kid : kids->second) n += 1 + heldCount(kid);
    return held_[id] = n;
  }

  /// A kind's short name: logic.rule -> rule.
  static std::string shortName(const std::string& name) {
    const std::size_t dot = name.rfind('.');
    return dot == std::string::npos ? name : name.substr(dot + 1);
  }

 private:
  // each ref the instance writes, by its name, its targets in the order written: its name, contains when its base is,
  // its inverse back
  void link(const TableInstance& in) {
    if (in.kind < 0) return;
    const TableKind& kind = tables_.kinds[static_cast<std::size_t>(in.kind)];
    for (const auto& [name, to] : in.refs) {
      const auto r = kind.refs.find(name);
      if (r == kind.refs.end()) continue;
      const TableRef& ref = tables_.refs[static_cast<std::size_t>(r->second)];
      for (const int t : to) {
        const std::string& target = tables_.instances[static_cast<std::size_t>(t)].name;
        edge(ref.name, in.name, target);
        if (!ref.inverse.empty()) edge(ref.inverse, target, in.name);
        if (!ref.contains) continue;
        edge("contains", in.name, target);
        parent_.emplace(target, in.name);
        children_[in.name].push_back(target);
      }
    }
  }
  void edge(const std::string& word, const std::string& from, const std::string& to) {
    forward_[word][from].push_back(to);
    backward_[word][to].push_back(from);
  }
  static std::vector<std::string> listed(const std::map<std::string, std::vector<std::string>>& by, const std::string& key) {
    const auto it = by.find(key);
    return it == by.end() ? std::vector<std::string>() : it->second;
  }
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
  std::map<std::string, int> instances_;       // name -> instance
  std::map<std::string, std::set<std::string>> written_;  // field -> the values written
  std::map<std::string, std::vector<std::string>> members_;  // short kind -> its instances, by name
  std::map<std::string, std::map<std::string, std::vector<std::string>>> forward_;   // word -> from -> to, as written
  std::map<std::string, std::map<std::string, std::vector<std::string>>> backward_;  // word -> to -> from
  std::map<std::string, std::string> parent_;                 // held -> its holder, the first
  std::map<std::string, std::vector<std::string>> children_;  // holder -> what it holds, as written
  mutable std::map<std::string, std::size_t> pairs_;          // word -> how many pairs, once asked
  mutable std::map<std::string, std::size_t> held_;           // holder -> how many it holds at any depth, once asked
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_TABLEFACTS_HPP
