#include "drift/dd/Model.hpp"

#include <algorithm>

#include <utility>

#include "drift/core/kind/KindTable.hpp"
#include "drift/core/workspace/QualifiedNames.hpp"
#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

// the bases are the core's, written once in its CoreBases (DS-1203): a fresh table holds them and nothing else
bool Model::isBase(const std::string& name) {
  static const drift::core::kind::KindTable bases = drift::core::kind::KindTable::entities();
  return bases.idOf(name).has_value();
}

Json Model::bases() {
  const auto names = [](const drift::core::kind::KindTable& table) {
    Json out = Json::array();
    for (drift::core::kind::KindId k = 0; k < table.size(); ++k) out.push_back(table.nameOf(k));
    return out;
  };
  return Json::object({{"entities", names(drift::core::kind::KindTable::entities())},
                       {"relations", names(drift::core::kind::KindTable::relations())}});
}

std::string Model::qualify(const std::string& written, const std::string& domain) {
  // qualified when it has a domain prefix by the one split rule, so a path's :: is no domain (DS-957)
  return drift::core::workspace::QualifiedNames::split(written).root.empty() ? domain + ":" + written : written;
}

int Model::internDomain(const std::string& name) {
  const auto found = domainIds_.find(name);
  if (found != domainIds_.end()) return found->second;
  const int id = static_cast<int>(domains_.size());
  domains_.push_back(DomainDecl{name, {}, {}, {}, {}});
  domainIds_[name] = id;
  return id;
}

void Model::nameExternal(const std::string& name) {
  if (std::find(externals_.begin(), externals_.end(), name) == externals_.end()) externals_.push_back(name);
}

int Model::domainId(const std::string& name) const {
  const auto found = domainIds_.find(name);
  return found == domainIds_.end() ? -1 : found->second;
}

int Model::addEnum(Enumeration enumeration) {
  enums_.push_back(std::move(enumeration));
  return static_cast<int>(enums_.size()) - 1;
}

int Model::addTrait(TraitDecl trait) {
  const int id = static_cast<int>(traits_.size());
  if (trait.domain >= 0)
    domain(trait.domain).traits.push_back(id);
  else
    globalTraits_.push_back(id);
  traits_.push_back(std::move(trait));
  return id;
}

int Model::addKind(KindDecl kind) {
  if (kindIds_.count(kind.qualified)) throw LoadError("entity " + kind.qualified + " declared twice");
  const int id = static_cast<int>(kinds_.size());
  kindIds_[kind.qualified] = id;
  kinds_.push_back(std::move(kind));
  return id;
}

int Model::kindId(const std::string& qualified) const {
  const auto found = kindIds_.find(qualified);
  return found == kindIds_.end() ? -1 : found->second;
}

int Model::addRef(RefDecl ref) {
  // a ref's name is one relation kind in the facts, made or written, not both (DS-1084): the first ref of a name
  // marks it, looked up by name and not by every ref before it (DS-1277)
  const auto [named, first] = refDerived_.try_emplace(ref.name, ref.derived);
  if (!first && named->second != ref.derived)
    throw LoadError("ref " + ref.name + " is derived in one kind and written in another: a relation is one or the other");
  ref.id = static_cast<int>(refs_.size());
  refs_.push_back(std::move(ref));
  return refs_.back().id;
}

int Model::addRule(RuleDecl rule) {
  rule.id = static_cast<int>(rules_.size());
  rules_.push_back(std::move(rule));
  return rules_.back().id;
}

void Model::addPredicate(PredicateDecl predicate) {
  const std::string name = predicate.name;
  predicates_[name] = std::move(predicate);
}

const PredicateDecl* Model::predicate(const std::string& name) const {
  const auto found = predicates_.find(name);
  return found == predicates_.end() ? nullptr : &found->second;
}

int Model::findKind(const std::string& written, int domain) const {
  return kindId(qualify(written, domain >= 0 ? domains_[static_cast<std::size_t>(domain)].name : ""));
}

int Model::traitIn(const std::vector<int>& traits, const std::string& name) const {
  for (const int t : traits)
    if (traits_[static_cast<std::size_t>(t)].name == name) return t;
  return -1;
}

int Model::findTrait(const std::string& written, int domain) const {
  const auto colon = written.find(':');
  if (colon != std::string::npos) {
    const int other = domainId(written.substr(0, colon));
    return other < 0 ? -1 : traitIn(this->domain(other).traits, written.substr(colon + 1));
  }
  const int own = domain >= 0 ? traitIn(this->domain(domain).traits, written) : -1;
  return own >= 0 ? own : traitIn(globalTraits_, written);
}

int Model::enumIn(const std::vector<int>& enums, const std::string& name) const {
  for (const int e : enums)
    if (enums_[static_cast<std::size_t>(e)].name == name) return e;
  return -1;
}

int Model::findEnum(const std::string& name, int trait, int domain) const {
  if (trait >= 0 && enumIn(this->trait(trait).enums, name) >= 0) return enumIn(this->trait(trait).enums, name);
  if (domain >= 0 && enumIn(this->domain(domain).enums, name) >= 0) return enumIn(this->domain(domain).enums, name);
  for (const int t : globalTraits_)
    if (enumIn(this->trait(t).enums, name) >= 0) return enumIn(this->trait(t).enums, name);
  return -1;
}

bool Model::isA(int kind, int ancestor) const {
  for (int k = kind; k >= 0; k = this->kind(k).parent)
    if (k == ancestor) return true;
  return false;
}

bool Model::accepts(const RefDecl& ref, int kind, const std::string& kindText) const {
  if (ref.anyKind) return true;
  for (const RefTarget& t : ref.targets) {
    if (t.kind >= 0) {
      if (kind >= 0 && isA(kind, t.kind)) return true;
      continue;
    }
    // open: nothing loaded says what descends from it, so it takes an unloaded kind of its own domain
    const std::string& domain = this->domain(t.domain).name;
    if (kind < 0 && kindText.size() > domain.size() && kindText[domain.size()] == ':' && kindText.compare(0, domain.size(), domain) == 0)
      return true;
  }
  return false;
}

bool Model::targets(const RefDecl& ref, int kind) const {
  for (const RefTarget& t : ref.targets)
    if (t.kind >= 0 && isA(kind, t.kind)) return true;
  return false;
}

void Model::resolveTargets(RefDecl& ref, int domain) const {
  for (std::size_t k = 0; k < ref.targets.size(); ++k)
    if (ref.targets[k].kind < 0) ref.targets[k].kind = findKind(ref.kindText(k), domain);
}

int Model::throughRef(const Json& in, const std::vector<std::pair<std::string, int>>& vars) const {
  if (!in.is_object() || !in.contains("path")) return -1;
  const Json& p = in.at("path");
  if (!p.is_array() || p.size() != 2 || !p[0].is_string() || !p[1].is_string()) return -1;
  for (const auto& var : vars) {
    if (var.first != p[0].get_ref<const std::string&>()) continue;
    if (var.second < 0) return -1;
    const RefDecl* r = refOf(var.second, p[1].get_ref<const std::string&>());
    return r && (r->anyKind || r->targets.size() > 1) ? r->id : -1;
  }
  return -1;
}

const AttributeDecl* Model::attributeOf(int kind, const std::string& name) const {
  for (const AttributeDecl& a : this->kind(kind).attributes)
    if (a.name == name) return &a;
  return nullptr;
}

const RefDecl* Model::refOf(int kind, const std::string& name) const {
  for (const int r : this->kind(kind).refs)
    if (refs_[static_cast<std::size_t>(r)].name == name) return &refs_[static_cast<std::size_t>(r)];
  return nullptr;
}

bool Model::hasInverse(int kind, const std::string& name) const {
  for (const RefDecl& r : refs_)
    if (r.inverse == name)
      for (const RefTarget& t : r.targets)
        if (t.kind >= 0 && (isA(kind, t.kind) || isA(t.kind, kind))) return true;
  return false;
}

}  // namespace dd
}  // namespace drift
