#include "drift/dd/DesignInstances.hpp"

#include <algorithm>
#include <utility>

#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

DesignInstances::DesignInstances(const std::vector<SyntaxTree>& trees, const Json& language) : trees_(trees), names_(trees) {
  if (!language.contains("domains") || language.at("domains").size() != 1) throw ReadError("dd: read --as takes one domain, which describes the language");
  const Json& domain = language.at("domains").front();
  domain_ = domain.at("name").get<std::string>();
  for (const Json& kind : domain.at("entities")) kinds_[bare(kind.at("name").get<std::string>())] = kind;
  for (const Json& type : domain.value("types", Json::array())) types_[type.at("name").get<std::string>()] = type.at("base").get<std::string>();
  for (const Json& base : language.at("bases").at("entities")) bases_.push_back(base.get<std::string>());
  outside_.insert(bases_.begin(), bases_.end());
  for (const SyntaxTree& tree : trees)
    for (const TSNode trait : SyntaxTree::named(tree.root(), {"trait"})) outside_.insert(tree.text(SyntaxTree::field(trait, "name")));
}

Json DesignInstances::document() {
  // the core's bases, which every domain stands on and none declares, so an entity whose base is one names something
  const Json* entity = kindOf("entity");
  for (const std::string& base : bases_)
    if (entity != nullptr)
      instances_.push_back(Json::object({{"kind", domain_ + ":" + entity->at("name").get<std::string>()}, {"name", base},
                                         {"attributes", Json::object({{naming(*entity), base}})}, {"refs", Json::object()}}));
  for (const SyntaxTree& tree : trees_) instance(tree, tree.root(), Scope(), "");
  return Json::object({{"ir", "dd-ir/0"}, {"workspace", trees_.size() == 1 ? trees_.front().source() : std::string()}, {"instances", std::move(instances_)}});
}

std::size_t DesignInstances::instance(const SyntaxTree& tree, TSNode node, const Scope& scope, const std::string& container) {
  const std::string construct = kindName(SyntaxTree::type(node));
  const Json* kind = kindOf(construct);
  if (kind == nullptr) refuse(tree, node, "has no kind " + construct);
  const std::string by = naming(*kind);
  const TSNode name = by.empty() ? TSNode{} : SyntaxTree::field(node, by.c_str());
  const std::string called = SyntaxTree::absent(name) ? (container.empty() ? tree.source() : std::string()) : written(tree, name);
  const std::string id = identity(construct, called, scope, container);
  const bool reopens = construct == "domain" || construct == "module";  // a domain or a module reopened is one
  const auto already = open_.find(id);
  const bool again = reopens && already != open_.end();
  const std::size_t at = again ? already->second : instances_.size();
  if (!again) {
    instances_.push_back(Json::object({{"kind", domain_ + ":" + kind->at("name").get<std::string>()}, {"name", id}, {"attributes", Json::object()},
                                       {"refs", Json::object()},
                                       {"location", Json::object({{"file", tree.source()}, {"line", ts_node_start_point(node).row + 1}})}}));
    if (reopens) open_.emplace(id, at);
  }
  const Scope inside = construct == "domain" ? Scope(called, {}) : construct == "module" ? scope.within(called) : scope;
  around_.emplace_back(at, kind);
  if (ts_node_child_count(node) == 0 && !container.empty()) {  // one piece of text between its braces, read by another
    const Json* text = member(*kind, "attributes", "text");
    if (text == nullptr) refuse(tree, node, "gives " + construct + " no text");
    const std::string whole = tree.text(node);
    value(at, *text, whole.size() < 2 ? std::string() : whole.substr(1, whole.size() - 2));
  } else {
    members(tree, node, inside, at, *kind);
  }
  around_.pop_back();
  return at;
}

void DesignInstances::members(const SyntaxTree& tree, TSNode node, const Scope& scope, std::size_t at, const Json& kind) {
  const std::uint32_t count = ts_node_child_count(node);
  for (std::uint32_t i = 0; i < count; ++i) {
    const TSNode child = ts_node_child(node, i);
    const char* name = ts_node_field_name_for_child(node, i);
    if (SyntaxTree::type(child) == "comment") continue;
    if (name != nullptr) {
      field(tree, child, name, scope, at, kind);
    } else if (ts_node_is_named(child)) {
      held(tree, child, scope, at, kind);
    }
  }
}

void DesignInstances::field(const SyntaxTree& tree, TSNode child, const std::string& name, const Scope& scope, std::size_t at, const Json& kind) {
  if (const Json* ref = member(kind, "refs", name)) {
    if (!takes(*ref, kindName(SyntaxTree::type(child)))) return link(tree, child, *ref, scope, at);
    const std::string container = instances_[at].at("name").get<std::string>();
    const std::size_t inner = instance(tree, child, scope, container);
    instances_[at]["refs"][name].push_back(domain_ + ":" + instances_[inner].at("name").get<std::string>());
    return;
  }
  const Json* attribute = member(kind, "attributes", name);
  if (attribute == nullptr) refuse(tree, child, "gives " + kind.at("name").get<std::string>() + " no " + name);
  value(at, *attribute, written(tree, child));
  ranges(tree, child, scope);
}

void DesignInstances::held(const SyntaxTree& tree, TSNode child, const Scope& scope, std::size_t at, const Json& kind) {
  const std::string construct = kindName(SyntaxTree::type(child));
  for (const Json& ref : kind.at("refs")) {
    if (!takes(ref, construct)) continue;
    const std::string container = instances_[at].at("name").get<std::string>();
    const std::size_t inner = instance(tree, child, scope, container);
    const std::string to = domain_ + ":" + instances_[inner].at("name").get<std::string>();
    Json& targets = instances_[at]["refs"][ref.at("name").get<std::string>()];
    if (std::find(targets.begin(), targets.end(), Json(to)) == targets.end()) targets.push_back(to);  // reopened: once
    return;
  }
  if (ts_node_child_count(child) > 1) {
    std::string word = tree.text(ts_node_child(child, 0));
    if (!word.empty() && word.back() == ':') word.pop_back();
    if (const Json* attribute = member(kind, "attributes", word)) {
      const std::uint32_t from = ts_node_start_byte(ts_node_child(child, 1)) - ts_node_start_byte(child);
      value(at, *attribute, tree.text(child).substr(from));
      return ranges(tree, child, scope);
    }
  }
  refuse(tree, child, "has no place for " + construct + " in " + kind.at("name").get<std::string>());
}

void DesignInstances::link(const SyntaxTree& tree, TSNode child, const Json& ref, const Scope& scope, std::size_t at) {
  const std::string type = SyntaxTree::type(child);
  if (type == "union") {
    for (const TSNode one : SyntaxTree::kids(child)) link(tree, one, ref, scope, at);
    return;
  }
  if (type == "any_kind") {  // no instance to name: the kind says it apart
    const Json* any = member(*around_.back().second, "attributes", kindName(type));
    if (any == nullptr) refuse(tree, child, "has no " + kindName(type) + " in " + around_.back().second->at("name").get<std::string>());
    return value(at, *any, "");
  }
  instances_[at]["refs"][ref.at("name").get<std::string>()].push_back(named(tree.text(child), ref, scope));
}

void DesignInstances::value(std::size_t at, const Json& attribute, const std::string& text) {
  Json& held = instances_[at]["attributes"][attribute.at("name").get<std::string>()];
  if (attribute.at("type") == "bool")
    held = true;  // the word is written
  else if (many(attribute))
    held.push_back(text);
  else
    held = held.is_string() ? held.get<std::string>() + "\n" + text : text;  // a clause written several times, a line each
}

void DesignInstances::ranges(const SyntaxTree& tree, TSNode node, const Scope& scope) {
  const Json* ref = nullptr;
  std::size_t at = 0;
  for (auto one = around_.rbegin(); one != around_.rend() && ref == nullptr; ++one) {
    ref = member(*one->second, "refs", "ranges");
    at = one->first;
  }
  if (ref == nullptr) return;  // its text still says them
  SyntaxTree::walk(node, [&](TSNode inner) {
    if (SyntaxTree::type(inner) != "any" && SyntaxTree::type(inner) != "all") return;
    const TSNode kind = SyntaxTree::field(inner, "kind");
    if (SyntaxTree::absent(kind)) return;
    const std::string to = named(tree.text(kind), *ref, scope);
    Json& targets = instances_[at]["refs"]["ranges"];
    if (std::find(targets.begin(), targets.end(), Json(to)) == targets.end()) targets.push_back(to);
  });
}

// what a module gives a name to is named through its modules, as the reader names it; anything else is of what holds it, and what a
// module holds and gives no name to (a tag, a relation, a diagnostic) is the domain's
std::string DesignInstances::identity(const std::string& construct, const std::string& name, const Scope& scope,
                                      const std::string& container) {
  if (construct == "domain" || container.empty()) return name;
  const bool declared = construct == "entity" || construct == "trait" || (construct == "enum" && !around_.empty() && around_.back().second != kindOf("trait"));
  if (declared) return scope.inDomain() ? scope.domain() + ":" + scope.canonical(name) : name;
  const Json* around = around_.empty() ? nullptr : around_.back().second;
  const bool domains = scope.inDomain() && (around == kindOf("module") || around == kindOf("domain"));
  std::string id = (domains ? scope.domain() : container) + "#" + construct;
  if (construct == "module") return id + "." + scope.canonical(name);
  if (!name.empty()) id += "." + name;
  const int before = repeated_[id]++;
  return before == 0 ? id : id + "." + std::to_string(before + 1);
}

std::string DesignInstances::named(const std::string& name, const Json& ref, const Scope& scope) const {
  const std::string mine = domain_ + ":";
  if (name.find(':') != std::string::npos) return mine + name;
  const std::vector<std::string> kinds = targets(ref);
  for (const std::string& kind : kinds)
    if (names_.declares(name, kind, scope)) return mine + scope.domain() + ":" + names_.resolve(name, kind, scope);
  if (outside_.count(name) || !scope.inDomain()) return mine + name;
  const std::string& kind = kinds.front();
  return mine + scope.domain() + (kind == "entity" || kind == "trait" ? ":" : "#" + kind + ".") + name;
}

const Json* DesignInstances::kindOf(const std::string& construct) const {
  const auto found = kinds_.find(construct);
  return found == kinds_.end() ? nullptr : &found->second;
}

std::string DesignInstances::naming(const Json& kind) {
  for (const Json& a : kind.at("attributes"))
    if (a.at("type") == "name" && !a.value("optional", false)) return a.at("name").get<std::string>();
  return "";
}

const Json* DesignInstances::member(const Json& kind, const char* group, const std::string& name) {
  for (const Json& one : kind.at(group))
    if (one.at("name") == name) return &one;
  return nullptr;
}

bool DesignInstances::takes(const Json& ref, const std::string& construct) {
  const std::vector<std::string> kinds = targets(ref);
  return ref.value("base", "") == "contains" && std::find(kinds.begin(), kinds.end(), construct) != kinds.end();
}

std::vector<std::string> DesignInstances::targets(const Json& ref) {
  const Json& to = ref.at("target");
  std::vector<std::string> out;
  for (const Json& one : to.is_array() ? to : Json::array({to})) out.push_back(bare(one.get<std::string>()));
  return out;
}

std::string DesignInstances::bare(const std::string& name) { return name.substr(name.find_last_of(".:") + 1); }

std::string DesignInstances::kindName(std::string construct) {
  std::replace(construct.begin(), construct.end(), '_', '-');
  return construct;
}

std::string DesignInstances::written(const SyntaxTree& tree, TSNode value) {
  const std::string type = SyntaxTree::type(value);
  if (type == "doc") return tree.meaning(value);
  if (type == "string") return tree.string(value);
  if (type == "key") return tree.key(value);
  return tree.text(value);
}

bool DesignInstances::many(const Json& attribute) const {
  if (!attribute.at("type").is_string()) return false;
  std::string type = attribute.at("type").get<std::string>();
  const auto family = types_.find(type);
  if (family != types_.end()) type = family->second;
  return type.rfind("list<", 0) == 0 || type.rfind("set<", 0) == 0;
}

void DesignInstances::refuse(const SyntaxTree& tree, TSNode node, const std::string& what) const {
  throw ReadError(tree.place(node) + ": the domain " + domain_ + " " + what);
}

}  // namespace dd
}  // namespace drift
