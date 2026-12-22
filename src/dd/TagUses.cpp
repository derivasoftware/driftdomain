#include "drift/dd/TagUses.hpp"

#include "drift/dd/SceneWords.hpp"

namespace drift {
namespace dd {

std::vector<std::string> TagUses::refused(const std::vector<SyntaxTree>& trees) {
  TagUses uses;
  for (const SyntaxTree& tree : trees)
    for (const TSNode node : SyntaxTree::named(tree.root(), {"domain"}))
      uses.declared(tree, node, tree.text(SyntaxTree::field(node, "name")));
  for (const SyntaxTree& tree : trees)
    for (const TSNode node : SyntaxTree::named(tree.root(), {"domain"})) uses.used(tree, node, tree.text(SyntaxTree::field(node, "name")));
  return uses.errors_;
}

void TagUses::declared(const SyntaxTree& tree, TSNode node, const std::string& domain) {
  for (const TSNode module : SyntaxTree::named(node, {"module"})) declared(tree, module, domain);
  for (const TSNode tag : SyntaxTree::named(node, {"tag"})) {
    const TSNode name = SyntaxTree::field(tag, "name");
    const std::string said = tree.text(name);
    tags_[domain].insert(said);
    if (SceneWords::reserved().count(said))
      errors_.push_back(tree.place(name) + ": tag " + said + ": dd marks its scene with that word; name the group otherwise");
  }
}

void TagUses::used(const SyntaxTree& tree, TSNode node, const std::string& domain) {
  for (const TSNode item : SyntaxTree::named(node, {"module", "entity"})) {
    if (SyntaxTree::type(item) == "module")
      used(tree, item, domain);
    else
      entity(tree, item, domain);
  }
}

void TagUses::entity(const SyntaxTree& tree, TSNode node, const std::string& domain) {
  const std::string name = tree.text(SyntaxTree::field(node, "name"));
  std::set<std::string> seen;
  for (const TSNode line : SyntaxTree::named(node, {"tagged"}))
    for (const TSNode tag : SyntaxTree::fields(line, "tag")) {
      const std::string said = tree.text(tag);
      if (!tags_[domain].count(said))
        errors_.push_back(tree.place(tag) + ": tags of " + name + ": no tag " + said + " is declared in domain " + domain +
                          "; declare it once: tag " + said + " \"what it groups\"");
      else if (!seen.insert(said).second)
        errors_.push_back(tree.place(tag) + ": tags of " + name + ": " + said + " is written twice");
    }
}

}  // namespace dd
}  // namespace drift
