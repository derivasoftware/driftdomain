#include "drift/dd/ExtensionClashes.hpp"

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
  const std::string written = tree.text(SyntaxTree::field(node, "entity"));
  const std::size_t colon = written.find(':');
  if (colon == std::string::npos) return;  // a layer names other domains' entities qualified
  const std::string domain = written.substr(0, colon), entity = written.substr(colon + 1);
  if (!find(domain, "entities", entity)) return;  // a domain not read, or no such entity: nothing to clash with
  for (const TSNode attribute : SyntaxTree::named(node, {"attribute"})) {
    const TSNode name = SyntaxTree::field(attribute, "name");
    const std::string had = declarer(domain, entity, tree.text(name), 0);
    if (!had.empty())
      errors_.push_back(tree.place(name) + ": extend " + written + " declares " + tree.text(name) + ", which " + written +
                        " already has from " + had + "; an extension adds, it never changes the entity");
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
