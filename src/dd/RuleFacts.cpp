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
  for (const auto& [name, i] : instances_) {
    const std::string kind = kindOf(name);
    if (!kind.empty()) members_[kind].push_back(name);
  }
  for (int i = 0; i < workspace_.count(); ++i) link(i);
}

// each ref the instance writes, its targets in the order written: its name, contains when its base is, its inverse back
void RuleFacts::link(int i) {
  const Instance& in = workspace_.instance(i);
  if (in.kind < 0 || !in.refs.is_object()) return;
  for (const auto& written : in.refs.items()) {
    const RefDecl* r = model_.refOf(in.kind, written.key());
    const std::vector<int>* to = r ? workspace_.relation(r->id).forward(i) : nullptr;
    if (!to) continue;
    for (const int t : *to) {
      const std::string& target = workspace_.instance(t).name;
      edge(r->name, in.name, target);
      if (!r->inverse.empty()) edge(r->inverse, target, in.name);
      if (r->base != "contains") continue;
      edge("contains", in.name, target);
      parent_.emplace(target, in.name);
      children_[in.name].push_back(target);
    }
  }
}

void RuleFacts::edge(const std::string& word, const std::string& from, const std::string& to) {
  forward_[word][from].push_back(to);
  backward_[word][to].push_back(from);
}

std::vector<std::string> RuleFacts::listed(const std::map<std::string, std::vector<std::string>>& by, const std::string& key) {
  const auto it = by.find(key);
  return it == by.end() ? std::vector<std::string>() : it->second;
}

std::vector<std::string> RuleFacts::targets(const std::string& relation, const std::string& from) const {
  const auto it = forward_.find(relation);
  return it == forward_.end() ? std::vector<std::string>() : listed(it->second, from);
}

std::vector<std::string> RuleFacts::sources(const std::string& relation, const std::string& to) const {
  const auto it = backward_.find(relation);
  return it == backward_.end() ? std::vector<std::string>() : listed(it->second, to);
}

std::vector<std::string> RuleFacts::holdersOf(const std::string& relation) const {
  std::vector<std::string> out;
  const auto it = forward_.find(relation);
  if (it != forward_.end())
    for (const auto& from : it->second) out.push_back(from.first);  // a map: in the order of their names
  return out;
}

std::string RuleFacts::parentOf(const std::string& id) const {
  const auto it = parent_.find(id);
  return it == parent_.end() ? "" : it->second;
}

const Instance* RuleFacts::find(const std::string& id) const {
  const auto it = instances_.find(id);
  return it == instances_.end() ? nullptr : &workspace_.instance(it->second);
}

std::string RuleFacts::entityName(const std::string& id) {
  const std::size_t colons = id.rfind("::");
  if (colons != std::string::npos) return id.substr(colons + 2);
  std::string trimmed = id;
  while (!trimmed.empty() && (trimmed.back() == '@' || trimmed.back() == ':')) trimmed.pop_back();
  const std::size_t at = trimmed.rfind('@');
  return at == std::string::npos ? trimmed : trimmed.substr(at + 1);
}

// what ds's Entity::field gives: the text written, a list's members joined by ", "; "" for one not written
std::string RuleFacts::fieldOf(const std::string& id, const std::string& field) const {
  const Instance* in = find(id);
  if (!in) return "";
  if (field == "name") return entityName(id);
  if (field == "id") return id;
  if (!in->attributes.is_object() || !in->attributes.contains(field)) return "";
  const Json& value = in->attributes.at(field);
  if (!value.is_array()) return text(value);
  std::string out;
  for (const Json& member : value) out += (out.empty() ? "" : ", ") + text(member);
  return out;
}

std::string RuleFacts::propertyOf(const std::string& id, const std::string& property) const {
  if (!find(id)) return "";
  if (property == "kind") return kindOf(id);
  return property == "name" ? entityName(id) : id;
}

// what ds's Facts::argsTo gives: the first thing the call calls, its parameters by name, each with the argument written
// in its place
std::vector<std::pair<std::string, std::string>> RuleFacts::argsTo(const std::string& call) const {
  std::vector<std::pair<std::string, std::string>> out;
  const std::vector<std::string> called = targets("calls", call);
  const Instance* message = find(call);
  const Instance* op = called.empty() ? nullptr : find(called.front());
  if (!message || !op || !message->attributes.is_object() || !op->attributes.is_object()) return out;
  const std::vector<std::string> names = parameterNames(op->attributes.contains("params") ? op->attributes.at("params") : Json());
  const Json args = message->attributes.contains("args") ? message->attributes.at("args") : Json::array();
  for (std::size_t i = 0; i < names.size() && args.is_array() && i < args.size(); ++i) out.push_back({names[i], text(args[i])});
  return out;
}

std::vector<std::string> RuleFacts::parameterNames(const Json& params) {
  std::vector<std::string> written;
  if (params.is_array()) {
    for (const Json& p : params) written.push_back(text(p));
  } else if (params.is_string()) {
    const std::string all = params.get<std::string>();
    for (std::size_t from = 0; from < all.size();) {
      const std::size_t comma = all.find(',', from);
      written.push_back(all.substr(from, comma == std::string::npos ? std::string::npos : comma - from));
      from = comma == std::string::npos ? all.size() : comma + 1;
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

bool RuleFacts::flagged(const std::string& id, const std::string& flag) const {
  const Instance* in = find(id);
  return in && in->attributes.is_object() && in->attributes.contains(flag) && in->attributes.at(flag) == true;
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
