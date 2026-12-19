#include "drift/dd/CheckLoader.hpp"

#include "drift/dd/JsonFields.hpp"
#include "drift/dd/LoadError.hpp"

namespace drift {
namespace dd {

void CheckLoader::load(const Json& domain, int id) {
  const std::string where = "domain " + model_.domain(id).name;
  for (const Json& r : JsonFields::optionalArray(domain, "renames", where))
    model_.domain(id).renames[JsonFields::text(r, "core", "rename")] = {JsonFields::text(r, "code", "rename"), JsonFields::text(r, "severity", "rename")};
  for (const Json& s : JsonFields::optionalArray(domain, "severities", where)) severity(s, id);
  for (const Json& p : JsonFields::optionalArray(domain, "predicates", where)) predicate(p, id);
  for (const Json& c : JsonFields::optionalArray(domain, "checks", where)) check(c, id);
}

// a severity the domain declares, as its row (DS-963): `severity coverage kept-apart editor information`
void CheckLoader::severity(const Json& written, int domain) {
  const std::string name = JsonFields::text(written, "name", "severity");
  const std::string where = "severity " + name;
  if (!JsonFields::isSeverity(name)) throw LoadError(where + ": bad name");
  const auto flag = [&](const char* key) {
    if (!written.contains(key)) return false;
    if (!written[key].is_boolean()) throw LoadError(where + ": " + key + " is not a bool");
    return written[key].get<bool>();
  };
  const std::string editor = written.contains("editor") ? JsonFields::text(written, "editor", where) : std::string("information");
  model_.domain(domain).severities.push_back({name, flag("fails"), flag("kept_apart"), editor});
}

void CheckLoader::predicate(const Json& written, int domain) {
  PredicateDecl decl;
  decl.name = JsonFields::text(written, "name", "predicate");
  const std::string where = "predicate " + decl.name;
  for (const Json& v : JsonFields::array(written, "params", where)) {
    const int kind = model_.findKind(JsonFields::text(v, "entity", where), domain);
    if (kind < 0) throw LoadError(where + ": unknown entity");
    decl.params.emplace_back(JsonFields::text(v, "var", where), kind);
  }
  decl.expr = JsonFields::member(written, "expr", where);
  resolveQuantifiers(decl.expr, domain, where);
  model_.addPredicate(decl);
}

void CheckLoader::check(const Json& written, int domain) {
  CheckDecl decl;
  decl.code = JsonFields::text(written, "code", "check");
  const std::string where = "check " + decl.code;
  decl.severity = JsonFields::text(written, "severity", where);
  if (!JsonFields::isSeverity(decl.severity)) throw LoadError(where + ": bad severity");
  decl.message = JsonFields::text(written, "message", where);
  decl.domain = domain;
  const Json at = written.value("location", Json());  // where it is written (DS-1328); a document may say nothing
  if (at.is_object() && at.contains("file") && at.at("file").is_string() && at.contains("line") &&
      at.at("line").is_number_integer()) {
    decl.located = true;
    decl.location.file = at.at("file").get<std::string>();
    decl.location.line = at.at("line").get<int>();
  }
  for (const Json& v : JsonFields::array(written, "for", where)) binding(v, domain, where, decl);
  if (written.contains("where") && !written.at("where").is_null()) {
    decl.hasWhere = true;
    decl.where = written.at("where");
    resolveQuantifiers(decl.where, domain, where);
  }
  assertion(written, domain, where, decl);
  if (written.contains("subject")) {
    decl.hasSubject = true;
    decl.subject = written.at("subject");
    resolveQuantifiers(decl.subject, domain, where);
  }
  if (written.contains("place")) {
    decl.hasPlace = true;
    decl.place = written.at("place");
    resolveQuantifiers(decl.place, domain, where);
  }
  if (written.contains("binds"))
    for (const Json& name : written.at("binds")) {  // binds E, ...: the variables, by name (DS-1126)
      if (!name.is_string()) throw LoadError(where + " binds: a variable's name");
      decl.binds.push_back(name.get<std::string>());
    }
  values(written, domain, where, decl);
  model_.addCheck(decl);
}

// a group or a cycle may be the first binding; an element binding ranges over what the bindings before it give
void CheckLoader::binding(const Json& written, int domain, const std::string& where, CheckDecl& check) const {
  const std::string var = JsonFields::text(written, "var", where);
  if (written.contains("groups") || written.contains("cycles")) {
    check.vars.emplace_back(var, -1);
    check.ins.push_back(overKind(written, written.contains("groups") ? "groups" : "cycles", domain, where));
    return;
  }
  if (written.contains("in")) {
    if (check.vars.empty()) throw LoadError(where + ": the first binding is an entity's");
    Json in = written.at("in");
    resolveQuantifiers(in, domain, where);
    const int through = model_.throughRef(in, check.vars);
    if (through >= 0) {  // kept only where a variable ranges through one: every other is -1 past its end
      check.through.resize(check.vars.size(), -1);
      check.through.push_back(through);
    }
    check.vars.emplace_back(var, -1);
    check.ins.push_back(in);
    return;
  }
  const std::string entity = JsonFields::text(written, "entity", where);
  const int kind = model_.findKind(entity, domain);
  if (kind < 0) throw LoadError(where + ": unknown entity " + entity);
  check.vars.emplace_back(var, kind);
  check.ins.push_back(nullptr);
}

Json CheckLoader::overKind(const Json& written, const char* key, int domain, const std::string& where) const {
  Json over = written.at(key);
  const int kind = model_.findKind(JsonFields::text(over, "entity", where), domain);
  if (kind < 0) throw LoadError(where + ": unknown entity " + over.at("entity").get<std::string>());
  over["_kind"] = kind;
  if (over.contains("by")) resolveQuantifiers(over.at("by"), domain, where);
  return Json{{key, over}};
}

void CheckLoader::assertion(const Json& written, int domain, const std::string& where, CheckDecl& check) const {
  if (!written.contains("assert")) {
    check.hasAssert = false;
    return;
  }
  const Json& assertion = JsonFields::member(written, "assert", where);
  const std::string mode = JsonFields::text(assertion, "mode", where);
  if (mode != "always" && mode != "never") throw LoadError(where + ": bad assert mode " + mode);
  check.never = mode == "never";
  check.expr = JsonFields::member(assertion, "expr", where);
  resolveQuantifiers(check.expr, domain, where);
}

void CheckLoader::values(const Json& written, int domain, const std::string& where, CheckDecl& check) const {
  if (!written.contains("values")) return;
  if (!written.at("values").is_object()) throw LoadError(where + ": values is not an object");
  for (const auto& entry : written.at("values").items()) {
    Json expr = entry.value();
    resolveQuantifiers(expr, domain, where);
    check.values.emplace_back(entry.key(), expr);
  }
}

void CheckLoader::resolveQuantifiers(Json& expr, int domain, const std::string& where) const {
  if (expr.is_array())
    for (Json& item : expr) resolveQuantifiers(item, domain, where);
  if (!expr.is_object()) return;
  if (expr.contains("quant")) {
    const std::string quant = expr.at("quant").get<std::string>();
    if (quant != "any" && quant != "all" && quant != "first" && quant != "count") throw LoadError(where + ": unknown quantifier");
    if ((quant == "first" || quant == "count") && !expr.contains("in"))
      throw LoadError(where + ": " + quant + " takes a collection: " + quant + "(k in c where e)");
    if (!expr.contains("in")) {  // any over a collection: no kind to resolve
      const std::string entity = expr.at("entity").get<std::string>();
      const int kind = model_.findKind(entity, domain);
      if (kind < 0) throw LoadError(where + ": unknown entity " + entity);
      expr["_kind"] = kind;
    }
  }
  // members(e): the enum e's values, in the order declared, resolved here once (DS-973)
  if (expr.contains("call") && expr.at("call") == "members") {
    const Json& args = expr.at("args");
    if (args.size() != 1 || !args[0].contains("path") || args[0].at("path").size() != 1)
      throw LoadError(where + ": members takes the name of an enum");
    const std::string name = args[0].at("path")[0].get<std::string>();
    const int e = model_.findEnum(name, -1, domain);
    if (e < 0) throw LoadError(where + ": members names " + name + ", which is no enum");
    expr = Json::object({{"lit", model_.enumAt(e).values}});
    return;
  }
  for (auto& item : expr.items()) resolveQuantifiers(item.value(), domain, where);
}

}  // namespace dd
}  // namespace drift
