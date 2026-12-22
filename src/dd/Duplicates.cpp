#include "drift/dd/Duplicates.hpp"

#include "drift/dd/ReadError.hpp"
#include "drift/dd/Scope.hpp"

namespace drift {
namespace dd {

void Duplicates::check(const std::vector<SyntaxTree>& trees) {
  Duplicates duplicates;
  for (const SyntaxTree& tree : trees)
    for (const TSNode node : SyntaxTree::named(tree.root())) duplicates.top(tree, node);
  if (duplicates.errors_.empty()) return;
  std::string message;
  for (const std::string& error : duplicates.errors_) message += (message.empty() ? "" : "\n") + error;
  throw ReadError(message);
}

void Duplicates::top(const SyntaxTree& tree, TSNode node) {
  const std::string t = SyntaxTree::type(node);
  if (t == "domain") {
    scope(tree, node, tree.text(SyntaxTree::field(node, "name")), {});
  } else if (t == "trait" || t == "layer") {
    const TSNode name = SyntaxTree::field(node, "name");
    declare(t + "\x1f" + tree.text(name), t + " " + tree.text(name), tree, name);
  }
}

// names through the modules: two `class` in two modules are two
void Duplicates::scope(const SyntaxTree& tree, TSNode node, const std::string& domain, const std::vector<std::string>& modules) {
  const Scope here(domain, modules);
  for (const TSNode item : SyntaxTree::named(node)) {
    const std::string t = SyntaxTree::type(item);
    if (t == "module") {
      scope(tree, item, domain, here.within(tree.text(SyntaxTree::field(item, "name"))).modules());
    } else if (t == "enum" || t == "trait" || t == "entity") {
      const TSNode name = t == "enum" ? SyntaxTree::named(item, {"name"})[0] : SyntaxTree::field(item, "name");
      const std::string full = here.canonical(tree.text(name));
      declare(domain + "\x1f" + t + "\x1f" + full, t + " " + full + " in domain " + domain, tree, name);
    } else if (t == "tag") {  // a group is the domain's, whatever module it is written in (DS-1376)
      const TSNode name = SyntaxTree::field(item, "name");
      declare(domain + "\x1f" + t + "\x1f" + tree.text(name), "tag " + tree.text(name) + " in domain " + domain, tree, name);
    } else if (t == "code" || (t == "diagnostic" && !SyntaxTree::absent(SyntaxTree::field(item, "severity")))) {
      const TSNode code = SyntaxTree::field(item, "code");  // a code is the domain's, by either construct (DS-1379)
      declare(domain + "\x1f" "code" "\x1f" + tree.text(code), "code " + tree.text(code) + " in domain " + domain, tree, code);
    } else if (t == "domain_rule" || t == "definition") {
      const TSNode name = SyntaxTree::field(item, "name");  // a rule is the domain's too (DS-1379)
      declare(domain + "\x1f" + t + "\x1f" + tree.text(name), (t == "definition" ? "definition " : "rule ") + tree.text(name) + " in domain " + domain, tree, name);
    } else if (t == "words") {
      entries(tree, item, domain, modules);
    }
  }
}

void Duplicates::entries(const SyntaxTree& tree, TSNode item, const std::string& domain, const std::vector<std::string>& modules) {
  const std::string t = SyntaxTree::type(item);
  const Scope here(domain, modules);
  for (const TSNode entry : SyntaxTree::named(item)) {
    const TSNode key = SyntaxTree::field(entry, "key");
    if (SyntaxTree::absent(key)) continue;
    const std::string full = here.canonical(tree.key(key));
    declare(domain + "\x1f" + t + "\x1f" + full, t + " entry " + full + " in domain " + domain, tree, key);
  }
}

void Duplicates::declare(const std::string& key, const std::string& what, const SyntaxTree& tree, TSNode node) {
  const auto first = seen_.find(key);
  if (first == seen_.end()) {
    seen_[key] = tree.place(node);
    return;
  }
  errors_.push_back(tree.place(node) + ": duplicate " + what + "; first declared at " + first->second);
  errors_.push_back(first->second + ": " + what + " declared again at " + tree.place(node));
}

}  // namespace dd
}  // namespace drift
