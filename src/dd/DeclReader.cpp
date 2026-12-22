#include "drift/dd/DeclReader.hpp"

#include <algorithm>

#include "drift/dd/JsonFields.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/TypeParser.hpp"

namespace drift {
namespace dd {

void DeclReader::trait(const Json& written, int domain) {
  TraitDecl decl;
  decl.name = JsonFields::text(written, "name", "trait");
  decl.domain = domain;
  const std::string where = "trait " + decl.name;
  const int id = model_.addTrait(decl);
  enums(written, id, where);
  std::vector<int> rules;
  for (const Json& a : JsonFields::optionalArray(written, "attributes", where)) {
    model_.trait(id).attributes.push_back(attribute(a, id, domain, where));
    this->rules(a, decl.name, domain, where, rules);
  }
  transitions(written, id, where);
  traitRefs(written, id, domain, rules);
  this->rules(written, decl.name, domain, where, rules);
  for (const int r : rules) model_.rule(r).scopeTrait = id;
  model_.trait(id).rules = rules;
}

void DeclReader::enums(const Json& written, int trait, const std::string& where) {
  for (const Json& e : JsonFields::optionalArray(written, "enums", where)) {
    Enumeration enumeration{JsonFields::text(e, "name", where + " enum"), {}};
    for (const Json& v : JsonFields::array(e, "values", where + " enum " + enumeration.name)) enumeration.values.push_back(v.get<std::string>());
    model_.trait(trait).enums.push_back(model_.addEnum(enumeration));
  }
}

void DeclReader::transitions(const Json& written, int trait, const std::string& where) {
  for (const Json& x : JsonFields::optionalArray(written, "transitions", where)) {
    Transitions moves;
    moves.attribute = JsonFields::text(x, "attribute", where + " transitions");
    for (const Json& e : JsonFields::array(x, "edges", where + " transitions")) {
      if (!e.is_array() || e.size() != 2) throw LoadError(where + ": an edge is not a pair");
      moves.edges.emplace(e[0].get<std::string>(), e[1].get<std::string>());
    }
    model_.trait(trait).transitions.push_back(moves);
  }
}

// a trait's refs: declared once here; every kind using the trait gets the same decl, its target resolved when the
// kinds merge, once every kind is registered
void DeclReader::traitRefs(const Json& written, int trait, int domain, std::vector<int>& rules) {
  const std::string name = model_.trait(trait).name;
  const std::string where = "trait " + name;
  for (const Json& r : JsonFields::optionalArray(written, "refs", where)) {
    const int id = model_.addRef(ref(r, domain, where));
    model_.trait(trait).refs.push_back(id);
    this->rules(r, name, domain, where, rules);
  }
}

AttributeDecl DeclReader::attribute(const Json& written, int trait, int domain, const std::string& where) const {
  AttributeDecl decl;
  decl.name = JsonFields::text(written, "name", where + " attribute");
  decl.type = TypeParser(model_).parse(JsonFields::member(written, "type", where + " attribute " + decl.name), trait, domain);
  decl.optional = written.value("optional", false);
  decl.held = written.value("held", false);
  decl.source = written.value("source", std::string());  // syntax or derived; absent: written (DS-1044)
  decl.clause = written.value("clause", std::string());  // syntax(<clause>): the rule language's (DS-960)
  if (written.contains("default")) {
    decl.hasDefault = true;
    decl.fallback = written.at("default");
  }
  return decl;
}

void DeclReader::target(const Json& target, int domain, const std::string& where, RefDecl& decl) {
  if (target.is_string() && target.get_ref<const std::string&>() == "*") {
    decl.anyKind = true;
    decl.targetText = "*";
    decl.domain = domain;
    return;
  }
  const auto kind = [&](const Json& written) {
    if (!written.is_string()) throw LoadError(where + ": ref " + decl.name + " names a target that is not a kind's name");
    const std::string& text = written.get_ref<const std::string&>();
    const std::size_t colon = text.find(':');
    if (domain < 0 && colon == std::string::npos)
      throw LoadError(where + ": ref " + decl.name + " of a trait outside any domain names a qualified target");
    if (!decl.targets.empty()) decl.targetText += '|';
    RefTarget t;
    t.from = decl.targetText.size();
    if (colon == std::string::npos) {
      t.domain = domain;
      decl.targetText += model_.domain(domain).name;
      decl.targetText += ':';
    } else {
      t.domain = model_.internDomain(text.substr(0, colon));
    }
    decl.targetText += text;
    t.size = decl.targetText.size() - t.from;
    decl.targets.push_back(t);
  };
  if (!target.is_array()) return kind(target);
  if (target.empty()) throw LoadError(where + ": ref " + decl.name + " names no target");
  decl.targets.reserve(target.size());
  for (const Json& written : target) kind(written);
}

RefDecl DeclReader::ref(const Json& written, int domain, const std::string& where) {
  RefDecl decl;
  decl.name = JsonFields::text(written, "name", where + " ref");
  target(JsonFields::member(written, "target", where + " ref " + decl.name), domain, where, decl);
  if (!JsonFields::member(written, "min", where).is_number_integer()) throw LoadError(where + ": min is not an integer");
  decl.min = written.at("min").get<int>();
  const Json& max = JsonFields::member(written, "max", where);
  if (!max.is_null() && !max.is_number_integer()) throw LoadError(where + ": max is not an integer or null");
  decl.max = max.is_null() ? -1 : max.get<int>();
  decl.base = JsonFields::text(written, "base", where + " ref " + decl.name);
  if (written.contains("inverse") && !written.at("inverse").is_null()) decl.inverse = JsonFields::text(written, "inverse", where);
  if (decl.anyKind && !decl.inverse.empty())  // no kind carries it, so nothing could navigate it (DS-956)
    throw LoadError(where + ": ref " + decl.name + " names any kind, so it has no inverse " + decl.inverse);
  decl.ordered = written.value("ordered", false);
  if (decl.ordered && decl.base != "contains")  // only what a ref holds has a place among its siblings (DS-1044)
    throw LoadError(where + ": ref " + decl.name + " is ordered but does not contain");
  decl.derived = written.value("derived", false);
  // derived is a ref's mark: a ref or a base named so would read as the mark where the name is left out (DS-1084)
  if (decl.name == "derived") throw LoadError(where + ": a ref is named derived, which is a ref's mark");
  if (decl.base == "derived") throw LoadError(where + ": ref " + decl.name + " has the base derived, which is a ref's mark");
  return decl;
}

int DeclReader::rule(const Json& written, const std::string& owner, int domain) {
  const std::string where = "rule of " + owner;
  RuleDecl decl;
  if (written.contains("name")) decl.name = JsonFields::text(written, "name", where);
  if (written.contains("code")) decl.code = JsonFields::text(written, "code", where);
  if (decl.name.empty() && decl.code.empty()) throw LoadError(where + ": a rule needs a name or a code");
  decl.severity = JsonFields::text(written, "severity", where);
  if (!JsonFields::isSeverity(decl.severity)) throw LoadError(where + ": bad severity " + decl.severity);
  decl.expr = JsonFields::member(written, "expr", where);
  if (written.contains("message")) {
    decl.message = JsonFields::text(written, "message", where);
    decl.hasMessage = true;
  }
  decl.owner = owner;
  decl.domain = domain;
  const Json at = written.value("location", Json());  // where it is written (DS-1328); a document may say nothing
  if (at.is_object() && at.contains("file") && at.at("file").is_string() && at.contains("line") && at.at("line").is_number_integer()) {
    decl.located = true;
    decl.location.file = at.at("file").get<std::string>();
    decl.location.line = at.at("line").get<int>();
  }
  return model_.addRule(decl);
}

void DeclReader::rules(const Json& written, const std::string& owner, int domain, const std::string& where, std::vector<int>& ids) {
  for (const Json& r : JsonFields::optionalArray(written, "rules", where)) ids.push_back(rule(r, owner, domain));
}

}  // namespace dd
}  // namespace drift
