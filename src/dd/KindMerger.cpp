#include "drift/dd/KindMerger.hpp"

#include <algorithm>

#include "drift/dd/JsonFields.hpp"
#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

void KindMerger::merge(int kind) {
  if (model_.kind(kind).merged) return;
  model_.kind(kind).merged = true;  // a cycle in parents is refused before merging
  const std::string where = "entity " + model_.kind(kind).qualified;
  inherit(kind);
  traits(kind, where);
  const Json& source = model_.kind(kind).source;
  if (source.contains("name_pattern")) model_.kind(kind).pattern = JsonFields::text(source, "name_pattern", where);
  if (source.contains("revision")) model_.kind(kind).revision = JsonFields::text(source, "revision", where);
  if (model_.kind(kind).revision && !model_.kind(kind).pattern)  // the shape a pinned name has (DS-961)
    throw LoadError(where + ": its names carry a revision, so it says what they look like with name matches");
  std::vector<int> own;
  attributes(kind, where, own);
  refs(kind, where, own);
  decls_.rules(source, model_.kind(kind).name, model_.kind(kind).domain, where, own);
  for (const int r : own) {
    model_.rule(r).scopeKind = kind;
    putRule(kind, r);
  }
}

void KindMerger::inherit(int kind) {
  const int parent = model_.kind(kind).parent;
  if (parent < 0) return;
  merge(parent);
  const KindDecl& from = model_.kind(parent);
  KindDecl& to = model_.kind(kind);
  to.pattern = from.pattern;
  to.revision = from.revision;
  to.attributes = from.attributes;
  to.refs = from.refs;
  to.rules = from.rules;
  to.transitions = from.transitions;
}

void KindMerger::traits(int kind, const std::string& where) {
  for (const Json& written : JsonFields::optionalArray(model_.kind(kind).source, "traits", where)) {
    const int t = model_.findTrait(written.get<std::string>(), model_.kind(kind).domain);
    if (t < 0) throw LoadError(where + ": unknown trait " + written.get<std::string>());
    for (const AttributeDecl& a : model_.trait(t).attributes) putAttribute(kind, a);
    for (const int r : model_.trait(t).refs) {  // the trait's own decl, once, whichever kinds use it
      model_.resolveTargets(model_.ref(r), model_.kind(kind).domain);
      std::vector<int>& refs = model_.kind(kind).refs;
      if (std::find(refs.begin(), refs.end(), r) == refs.end()) refs.push_back(r);
    }
    for (const Transitions& moves : model_.trait(t).transitions) model_.kind(kind).transitions.push_back(moves);
    for (const int r : model_.trait(t).rules) putRule(kind, r);
  }
}

void KindMerger::attributes(int kind, const std::string& where, std::vector<int>& rules) {
  const int domain = model_.kind(kind).domain;
  for (const Json& a : JsonFields::optionalArray(model_.kind(kind).source, "attributes", where)) {
    putAttribute(kind, decls_.attribute(a, -1, domain, where));
    decls_.rules(a, model_.kind(kind).name, domain, where, rules);
  }
}

void KindMerger::refs(int kind, const std::string& where, std::vector<int>& rules) {
  const int domain = model_.kind(kind).domain;
  for (const Json& r : JsonFields::optionalArray(model_.kind(kind).source, "refs", where)) {
    RefDecl decl = decls_.ref(r, domain, where);
    model_.resolveTargets(decl, domain);
    model_.kind(kind).refs.push_back(model_.addRef(decl));
    decls_.rules(r, model_.kind(kind).name, domain, where, rules);
  }
}

void KindMerger::putAttribute(int kind, const AttributeDecl& attribute) {
  for (AttributeDecl& had : model_.kind(kind).attributes)
    if (had.name == attribute.name) {
      had = attribute;
      return;
    }
  model_.kind(kind).attributes.push_back(attribute);
}

void KindMerger::putRule(int kind, int rule) {
  std::vector<int>& rules = model_.kind(kind).rules;
  if (std::find(rules.begin(), rules.end(), rule) == rules.end()) rules.push_back(rule);
}

}  // namespace dd
}  // namespace drift
