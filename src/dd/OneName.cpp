#include "drift/dd/OneName.hpp"

#include <algorithm>
#include <cctype>

#include "drift/dd/JsonFields.hpp"

namespace drift {
namespace dd {

std::vector<DomainError> OneName::of(const Model& model) {
  OneName check(model);
  check.types();
  check.members();
  check.values();
  return check.errors_;
}

std::string OneName::generated(const std::string& name) {
  std::string out = name;
  for (char& c : out)
    if (!std::isalnum(static_cast<unsigned char>(c))) c = '_';
  return out;
}

std::string OneName::said(int domain, const std::string& name) const {
  return model_.domainCount() > 1 && domain >= 0 ? model_.domain(domain).name + ":" + name : name;
}

void OneName::meet(const std::vector<Named>& named, const std::string& of, bool caseless) {
  std::map<std::string, const Named*> first;
  for (const Named& one : named) {
    const std::string name = generated(one.name);
    std::string key = name.substr(0, name.find_last_not_of('_') + 1);
    if (caseless) std::transform(key.begin(), key.end(), key.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    const Named& other = *first.emplace(key, &one).first->second;
    if (other.what == one.what || !told_.insert(std::minmax(one.what, other.what)).second) continue;
    const std::string at = other.location.file.empty() ? "" : " (" + other.location.file + ":" + std::to_string(other.location.line) + ")";
    const std::string had = generated(other.name);
    errors_.push_back({one.location, "one-name: " + one.what + " and " + other.what + at + of +
                                         (name == had ? " are both " + name : " are " + name + " and " + had + ", too alike,") +
                                         " in the generated code; rename one"});
  }
}

void OneName::types() {
  std::vector<Named> named;
  const auto last = [](const std::string& name) { return name.substr(name.rfind('.') + 1); };  // without its modules
  for (int k = 0; k < model_.kindCount(); ++k) {
    const KindDecl& kind = model_.kind(k);
    named.push_back({"entity " + said(kind.domain, kind.name), last(kind.name), JsonFields::location(kind.source)});
  }
  for (int e = 0; e < model_.enumCount(); ++e) {
    const Enumeration& one = model_.enumAt(e);
    named.push_back(
        {"enum " + said(one.domain, one.name) + (one.trait.empty() ? "" : " of trait " + one.trait), last(one.name), one.location});
  }
  meet(named, "", true);
}

std::vector<OneName::Named> OneName::membersOf(int kind) const {
  std::vector<Named> out;
  for (const AttributeDecl& a : model_.kind(kind).attributes) out.push_back({"attribute " + a.name, a.name, a.location});
  for (const int r : model_.kind(kind).refs) out.push_back({"ref " + model_.ref(r).name, model_.ref(r).name, model_.ref(r).location});
  for (const RefDecl& r : model_.refs())
    if (!r.inverse.empty() && model_.targets(r, kind)) out.push_back({"inverse " + r.inverse, r.inverse, r.location});
  return out;
}

void OneName::members() {
  std::map<char, std::vector<Named>> roles;  // by the letter each opens with: attribute, inverse, ref
  std::vector<std::vector<Named>> kinds;
  for (int k = 0; k < model_.kindCount(); ++k) {
    kinds.push_back(membersOf(k));
    for (const Named& one : kinds.back()) roles[one.what.front()].push_back(one);
  }
  for (const auto& role : roles) meet(role.second, "");
  for (int k = 0; k < model_.kindCount(); ++k)
    meet(kinds[static_cast<std::size_t>(k)], " of entity " + said(model_.kind(k).domain, model_.kind(k).name));
}

void OneName::values() {
  for (int e = 0; e < model_.enumCount(); ++e) {
    const Enumeration& one = model_.enumAt(e);
    std::vector<Named> named;
    for (const std::string& value : one.values) named.push_back({"value " + value, value, one.location});
    told_.clear();  // another enum's values are others
    meet(named, " of enum " + said(one.domain, one.name));
  }
}

}  // namespace dd
}  // namespace drift
