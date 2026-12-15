#include "drift/dd/DomainReader.hpp"

#include <set>

namespace drift {
namespace dd {

DomainReader::DomainReader(const Names& names)
    : names_(names),
      kinds_(names),
      checks_(names, kinds_),
      items_{{"module", &DomainReader::module},         {"entity", &DomainReader::entity},     {"enum", &DomainReader::enumeration},
             {"trait", &DomainReader::trait},           {"check", &DomainReader::check},       {"relation", &DomainReader::relationItem},
             {"type_alias", &DomainReader::typeAlias},  {"rename", &DomainReader::rename},     {"predicate", &DomainReader::predicate},
             {"severity_row", &DomainReader::severity}, {"order", &DomainReader::order},       {"code", &DomainReader::code},
             {"words", &DomainReader::words},           {"notation", &DomainReader::notation}, {"palette", &DomainReader::palette}} {}

Json DomainReader::domain(const SyntaxTree& tree, TSNode node) {
  const std::string name = tree.text(SyntaxTree::field(node, "name"));
  Json out = Json::object();
  out["name"] = name;
  out["uses"] = Json::array();
  for (const char* key : {"enums", "traits", "entities", "checks"}) out[key] = Json::array();
  for (const char* key : {"words", "notation", "palette"}) out[key] = Json::object();
  for (const char* key : {"relations", "types", "codes", "severities"}) out[key] = Json::array();
  items(tree, node, out, Scope(name, {}));
  for (const char* key : {"relations", "types", "codes", "severities"})  // PROVISIONAL: only written when declared
    if (out[key].empty()) out.erase(key);
  std::set<std::string> foreign;  // the other domains it names, by the qualified names written in it
  SyntaxTree::walk(node, [&](TSNode n) {
    if (SyntaxTree::type(n) == "qualified_name") foreign.insert(tree.text(n).substr(0, tree.text(n).find(':')));
  });
  foreign.erase(name);
  out["uses"] = Json(std::vector<std::string>(foreign.begin(), foreign.end()));
  return out;
}

Json DomainReader::layer(const SyntaxTree& tree, TSNode node) const {
  const std::vector<TSNode> names = SyntaxTree::named(node, {"name"});
  Json uses = Json::array();
  for (std::size_t i = 1; i < names.size(); ++i) uses.push_back(tree.text(names[i]));
  Json relations = Json::array();
  for (const TSNode r : SyntaxTree::named(node, {"relation"})) relations.push_back(relation(tree, r, Scope(), false));
  Json out = Json::object({{"name", tree.text(names[0])}, {"uses", uses}, {"relations", relations}});
  // DS-1004: `extend domain:entity { attribute ... }`, its attributes read as an entity's
  for (const TSNode e : SyntaxTree::named(node, {"extension"})) {
    Json attributes = Json::array();
    for (const TSNode a : SyntaxTree::named(e, {"attribute"})) attributes.push_back(kinds_.attribute(tree, a, Scope()));
    out["extensions"].push_back(Json::object({{"entity", tree.text(SyntaxTree::field(e, "entity"))}, {"attributes", attributes}}));
  }
  return out;
}

void DomainReader::items(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  for (const TSNode item : SyntaxTree::named(node)) {
    const auto read = items_.find(SyntaxTree::type(item));
    if (read != items_.end()) (this->*read->second)(tree, item, out, scope);
  }
}

void DomainReader::module(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  items(tree, node, out, scope.within(tree.text(SyntaxTree::field(node, "name"))));
}

void DomainReader::entity(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  out["entities"].push_back(kinds_.entity(tree, node, scope));
}

void DomainReader::enumeration(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  Json e = kinds_.enumeration(tree, node);
  e["name"] = scope.canonical(e["name"].get<std::string>());
  out["enums"].push_back(e);
}

void DomainReader::trait(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  Json t = kinds_.trait(tree, node, scope);
  t["name"] = scope.canonical(t["name"].get<std::string>());
  out["traits"].push_back(t);
}

void DomainReader::check(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  out["checks"].push_back(checks_.check(tree, node, scope));
}

void DomainReader::relationItem(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  out["relations"].push_back(relation(tree, node, scope, true));
}

void DomainReader::typeAlias(const SyntaxTree& tree, TSNode node, Json& out, const Scope&) {
  out["types"].push_back(Json::object(
      {{"name", tree.text(SyntaxTree::field(node, "name"))}, {"base", kinds_.typeText(tree, SyntaxTree::field(node, "base"))}}));
}

void DomainReader::rename(const SyntaxTree& tree, TSNode node, Json& out, const Scope&) {
  append(out, "renames",
         Json::object({{"core", tree.text(SyntaxTree::field(node, "core"))},
                       {"code", tree.text(SyntaxTree::field(node, "code"))},
                       {"severity", tree.text(SyntaxTree::field(node, "severity"))}}));
}

void DomainReader::predicate(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  append(out, "predicates", checks_.predicate(tree, node, scope));
}

void DomainReader::severity(const SyntaxTree& tree, TSNode node, Json& out, const Scope&) {
  std::set<std::string> flags;
  for (const TSNode f : SyntaxTree::fields(node, "flag")) flags.insert(tree.text(f));
  out["severities"].push_back(Json::object({{"name", tree.text(SyntaxTree::field(node, "name"))},
                                            {"fails", flags.count("fails") > 0},
                                            {"kept_apart", flags.count("kept-apart") > 0},
                                            {"editor", tree.text(SyntaxTree::field(node, "editor"))}}));
}

void DomainReader::order(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  std::vector<std::pair<std::string, std::string>>& listed = orders_[out["name"].get<std::string>()];
  for (const TSNode n : SyntaxTree::kids(node)) listed.emplace_back(names_.resolve(tree.text(n), "entity", scope), tree.place(n));
}

void DomainReader::code(const SyntaxTree& tree, TSNode node, Json& out, const Scope&) {
  Json c =
      Json::object({{"code", tree.text(SyntaxTree::field(node, "code"))}, {"severity", tree.text(SyntaxTree::field(node, "severity"))}});
  if (!SyntaxTree::absent(SyntaxTree::field(node, "meaning"))) c["meaning"] = tree.meaning(SyntaxTree::field(node, "meaning"));
  if (!SyntaxTree::absent(SyntaxTree::field(node, "fix"))) c["fix"] = tree.meaning(SyntaxTree::field(node, "fix"));
  if (!SyntaxTree::absent(SyntaxTree::field(node, "note"))) c["note"] = tree.meaning(SyntaxTree::field(node, "note"));  // DS-1183
  out["codes"].push_back(c);
}

void DomainReader::words(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  for (const TSNode e : SyntaxTree::named(node, {"word_entry"}))
    out["words"][key(tree, e, scope)] = tree.string(SyntaxTree::field(e, "text"));
}

// a ref's entry draws a line (its shape and flags joined by '-'); an entity's, a shape, keyed by its name through the modules
void DomainReader::notation(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  const std::set<std::string>& refs = names_.refsOf(out["name"].get<std::string>());
  for (const TSNode e : SyntaxTree::named(node, {"notation_entry"})) {
    const std::string written = tree.key(SyntaxTree::field(e, "key"));
    const bool isRef = refs.count(written) > 0;
    std::string line = tree.text(SyntaxTree::field(e, "shape"));
    for (const TSNode flag : SyntaxTree::named(e, {"flag"})) line += "-" + tree.text(flag);
    Json entry = Json::object();
    entry[isRef ? "line" : "shape"] = isRef ? line : tree.text(SyntaxTree::field(e, "shape"));
    for (const TSNode badge : SyntaxTree::named(e, {"badge"})) entry["badge"] = tree.string(SyntaxTree::field(badge, "text"));
    for (const TSNode tip : SyntaxTree::named(e, {"tip"})) entry["tip"] = tree.text(SyntaxTree::field(tip, "style"));
    out["notation"][isRef ? written : names_.resolve(written, "entity", scope)] = entry;
  }
}

void DomainReader::palette(const SyntaxTree& tree, TSNode node, Json& out, const Scope& scope) {
  for (const TSNode e : SyntaxTree::named(node, {"palette_entry"}))
    out["palette"][key(tree, e, scope)] = tree.text(SyntaxTree::field(e, "colour"));
}

Json DomainReader::relation(const SyntaxTree& tree, TSNode node, const Scope& scope, bool ownBase) const {
  std::map<std::string, Json> ends;  // none: a relation kind with its meaning only (its pairs come from the refs of that base)
  for (const TSNode e : SyntaxTree::named(node, {"relation_end"})) {
    Json end = Json::object({{"entity", kinds_.target(tree, SyntaxTree::field(e, "kind"), scope)}});
    const TSNode cardinality = SyntaxTree::field(e, "cardinality");
    if (!SyntaxTree::absent(cardinality)) end["many"] = tree.text(cardinality) == "many";
    ends[tree.text(SyntaxTree::field(e, "side"))] = end;
  }
  const std::string name = tree.text(SyntaxTree::field(node, "name"));
  const TSNode base = SyntaxTree::field(node, "base");
  Json out = Json::object();
  out["name"] = name;
  out["base"] = !SyntaxTree::absent(base) ? tree.text(base) : (ownBase ? name : std::string("about"));
  if (!SyntaxTree::absent(SyntaxTree::field(node, "meaning"))) out["meaning"] = tree.meaning(SyntaxTree::field(node, "meaning"));
  if (!ends.empty()) {
    out["from"] = ends["from"];
    out["to"] = ends["to"];
  }
  return out;
}

std::string DomainReader::key(const SyntaxTree& tree, TSNode entry, const Scope& scope) const {
  return names_.resolve(tree.key(SyntaxTree::field(entry, "key")), "entity", scope);
}

void DomainReader::append(Json& out, const char* key, Json item) {
  if (!out.contains(key)) out[key] = Json::array();
  out[key].push_back(std::move(item));
}

}  // namespace dd
}  // namespace drift
