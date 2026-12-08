#include "drift/dd/RuleFacts.hpp"

#include <algorithm>

namespace drift {
namespace dd {

RuleFacts::RuleFacts(const Workspace& workspace) : workspace_(workspace), model_(workspace.model()) {
  for (int k = 0; k < model_.kindCount(); ++k) {
    const KindDecl& kind = model_.kind(k);
    kinds_[shortName(kind.name)].push_back(k);
    for (const AttributeDecl& a : kind.attributes) {
      if (a.name.find('*') == std::string::npos) fields_.insert(a.name);  // a family (local.*) is no one name
      if (a.type.form == FieldType::Form::Primitive && a.type.primitive == "bool") flags_.insert(a.name);
    }
    for (const int r : kind.refs) declaring_[r].push_back(k);
  }
  for (int i = 0; i < workspace_.count(); ++i) {
    const Instance& in = workspace_.instance(i);
    instances_.emplace(in.name, i);
    if (!in.attributes.is_object()) continue;
    for (const auto& [field, value] : in.attributes.items()) written_[field].insert(text(value));
  }
}

std::string RuleFacts::shortName(const std::string& name) {
  const std::size_t dot = name.rfind('.');
  return dot == std::string::npos ? name : name.substr(dot + 1);
}

std::string RuleFacts::text(const Json& value) { return value.is_string() ? value.get<std::string>() : value.dump(); }

std::vector<std::string> RuleFacts::kinds() const {
  std::vector<std::string> out;
  for (const auto& k : kinds_) out.push_back(k.first);
  return out;
}

bool RuleFacts::relation(const std::string& word) const {
  for (const RefDecl& r : model_.refs())
    if (r.name == word || r.inverse == word || (word == "contains" && r.base == "contains")) return true;
  return false;
}

// the refs a relation word reads forward (its name, contains) and those it reads backward (an inverse)
std::vector<const RefDecl*> RuleFacts::refsOf(const std::string& relation, std::vector<const RefDecl*>& inverted) const {
  std::vector<const RefDecl*> forward;
  for (const RefDecl& r : model_.refs()) {
    if (r.name == relation || (relation == "contains" && r.base == "contains")) forward.push_back(&r);
    if (r.inverse == relation) inverted.push_back(&r);
  }
  return forward;
}

bool RuleFacts::joins(const std::string& relation, const std::string& kind, bool from) const {
  const auto named = kinds_.find(kind);
  if (named == kinds_.end()) return true;
  std::vector<const RefDecl*> inverted;
  for (const RefDecl* r : refsOf(relation, inverted))
    if (stands(*r, named->second, from)) return true;
  for (const RefDecl* r : inverted)  // read backward: it leaves what the ref reaches
    if (stands(*r, named->second, !from)) return true;
  return false;
}

// the kinds an entity of `kind`'s kinds can be of, and those it is of: derived and base kinds both (a range over a base
// kind binds its derived kinds' entities)
std::set<int> RuleFacts::related(const std::vector<int>& kind) const {
  std::set<int> out;
  for (const int k : kind)
    for (int d = 0; d < model_.kindCount(); ++d)
      if (model_.isA(d, k) || model_.isA(k, d)) out.insert(d);
  return out;
}

bool RuleFacts::stands(const RefDecl& ref, const std::vector<int>& kind, bool declaring) const {
  if (!declaring && ref.anyKind) return true;
  const auto has = declaring_.find(ref.id);
  for (const int d : related(kind)) {
    if (!declaring && model_.targets(ref, d)) return true;
    if (declaring && has != declaring_.end() && std::find(has->second.begin(), has->second.end(), d) != has->second.end()) return true;
  }
  return false;
}

store::rules::FieldSpec RuleFacts::field(const std::string& name) const {
  store::rules::FieldSpec spec;
  spec.closed = true;
  for (int k = 0; k < model_.kindCount(); ++k) {
    const AttributeDecl* a = model_.attributeOf(k, name);
    if (!a) continue;
    spec.declared = true;
    const bool closed = a->type.form == FieldType::Form::Enumeration && a->type.enumeration >= 0;
    spec.closed = spec.closed && closed;
    if (closed)
      for (const std::string& v : model_.enumAt(a->type.enumeration).values) spec.values.insert(v);
  }
  spec.closed = spec.closed && spec.declared;
  return spec;
}

std::string RuleFacts::kindOf(const std::string& id) const {
  const auto it = instances_.find(id);
  if (it == instances_.end()) return "";
  const int k = workspace_.instance(it->second).kind;
  return k < 0 ? "" : shortName(model_.kind(k).name);
}

bool RuleFacts::written(const std::string& field, const std::string& value) const {
  const auto it = written_.find(field);
  return it != written_.end() && it->second.count(value) > 0;
}

std::set<std::string> RuleFacts::writtenFields() const {
  std::set<std::string> out;
  for (const auto& w : written_) out.insert(w.first);
  return out;
}

}  // namespace dd
}  // namespace drift
