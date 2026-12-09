#include "drift/dd/ExtensionClashes.hpp"

#include "drift/core/workspace/QualifiedNames.hpp"
#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

void ExtensionClashes::check(const std::vector<SyntaxTree>& trees, const Json& document) {
  ExtensionClashes clashes(document);
  for (const SyntaxTree& tree : trees)
    for (const TSNode layer : SyntaxTree::named(tree.root(), {"layer"}))
      for (const TSNode extension : SyntaxTree::named(layer, {"extension"})) clashes.extension(tree, extension);
  if (clashes.errors_.empty()) return;
  std::string message;
  for (const std::string& error : clashes.errors_) message += (message.empty() ? "" : "\n") + error;
  throw ReadError(message);
}

void ExtensionClashes::extension(const SyntaxTree& tree, TSNode node) {
  const TSNode named = SyntaxTree::field(node, "entity");
  const std::string written = tree.text(named);
  const auto split = drift::core::workspace::QualifiedNames::split(written);
  if (split.root.empty()) {  // a layer extends another domain's entity, named domain:entity
    errors_.push_back(tree.place(named) + ": extend " + written + " names no domain; a layer extends another domain's entity, domain:entity");
    return;
  }
  const std::string& domain = split.root;
  const std::string& entity = split.local;
  if (!read(domain)) return;  // a domain not read: an external dependency, nothing to clash with (DS-947)
  if (!find(domain, "entities", entity)) {
    errors_.push_back(tree.place(named) + ": extend " + written + " names no entity of " + domain + ", which is read");
    return;
  }
  for (const TSNode attribute : SyntaxTree::named(node, {"attribute"})) {
    const TSNode name = SyntaxTree::field(attribute, "name");
    const std::string said = tree.text(name);
    std::string had = declarer(domain, entity, said, 0);
    if (had.empty()) had = descendant(domain, entity, said);
    for (const AddedAttribute& a : added_)
      if (had.empty() && a.domain == domain && a.attribute == said &&
          (derives(domain, entity, a.entity, 0) || derives(domain, a.entity, entity, 0)))
        had = "extend " + domain + ":" + a.entity + " at " + a.place;
    if (!had.empty())
      errors_.push_back(tree.place(name) + ": extend " + written + " declares " + said + ", which " + written +
                        " already has from " + had + "; an extension adds, it never changes the entity");
    else
      added_.push_back({domain, entity, said, tree.place(name)});
  }
}

std::string ExtensionClashes::declarer(const std::string& domain, const std::string& entity, const std::string& attribute,
                                       int depth) const {
  const Json* e = find(domain, "entities", entity);
  if (!e || depth > 64) return "";
  for (const Json& a : (*e)["attributes"])
    if (a.value("name", "") == attribute) return "entity " + domain + ":" + entity;
  for (const Json& t : (*e)["traits"]) {
    const std::string trait = t.get<std::string>();
    const Json* found = find(domain, "traits", trait);
    if (!found)
      for (const Json& top : document_["traits"])
        if (top.value("name", "") == trait) found = &top;
    if (found)
      for (const Json& a : (*found)["attributes"])
        if (a.value("name", "") == attribute) return "trait " + trait;
  }
  const std::string parent = e->value("parent", "");
  return parent.empty() ? "" : declarer(domain, parent, attribute, depth + 1);  // static, logic... are no entity
}

std::string ExtensionClashes::descendant(const std::string& domain, const std::string& entity,
                                          const std::string& attribute) const {
  for (const Json& d : document_["domains"]) {
    if (d.value("name", "") != domain || !d.contains("entities")) continue;
    for (const Json& e : d["entities"]) {
      const std::string name = e.value("name", "");
      if (name == entity || !derives(domain, name, entity, 0)) continue;
      for (const Json& a : e["attributes"])
        if (a.value("name", "") == attribute) return "entity " + domain + ":" + name;
    }
  }
  return "";
}

bool ExtensionClashes::derives(const std::string& domain, const std::string& entity, const std::string& from, int depth) const {
  if (entity == from) return true;
  const Json* e = find(domain, "entities", entity);
  if (!e || depth > 64) return false;
  const std::string parent = e->value("parent", "");
  return !parent.empty() && derives(domain, parent, from, depth + 1);
}

bool ExtensionClashes::read(const std::string& domain) const {
  for (const Json& d : document_["domains"])
    if (d.value("name", "") == domain) return true;
  return false;
}

const Json* ExtensionClashes::find(const std::string& domain, const char* key, const std::string& name) const {
  for (const Json& d : document_["domains"]) {
    if (d.value("name", "") != domain || !d.contains(key)) continue;
    for (const Json& item : d[key])
      if (item.value("name", "") == name) return &item;
  }
  return nullptr;
}

}  // namespace dd
}  // namespace drift
