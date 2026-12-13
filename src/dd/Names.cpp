#include "drift/dd/Names.hpp"

namespace drift {
namespace dd {

Names::Names(const std::vector<SyntaxTree>& trees) {
  for (const SyntaxTree& tree : trees) SyntaxTree::walk(tree.root(), [&](TSNode node) { gather(tree, node); });
  for (const SyntaxTree& tree : trees) {
    for (const TSNode node : SyntaxTree::named(tree.root(), {"domain"})) {
      const std::string domain = tree.text(SyntaxTree::field(node, "name"));
      std::set<std::string>& refs = refs_[domain];
      SyntaxTree::walk(node, [&](TSNode kind) {  // a trait's refs are its entities' refs
        const std::string t = SyntaxTree::type(kind);
        if (t != "entity" && t != "trait") return;
        for (const TSNode r : SyntaxTree::named(kind, {"ref"})) refs.insert(tree.text(SyntaxTree::field(r, "name")));
      });
      declare(tree, node, domain, {});
    }
  }
}

void Names::gather(const SyntaxTree& tree, TSNode node) {
  const std::string t = SyntaxTree::type(node);
  if (t == "attribute" || t == "ref") paths_.insert(tree.text(SyntaxTree::field(node, "name")));
  if (t != "enum") return;
  const TSNode family = SyntaxTree::field(node, "family");
  const std::vector<TSNode> names = SyntaxTree::named(node, {"name"});
  enumNames_.insert(tree.text(names[0]));
  for (std::size_t i = 1; i < names.size(); ++i)
    if (SyntaxTree::absent(family) || !ts_node_eq(names[i], family)) enumValues_.insert(tree.text(names[i]));
}

void Names::declare(const SyntaxTree& tree, TSNode node, const std::string& domain, const std::vector<std::string>& modules) {
  const Scope scope(domain, modules);
  for (const TSNode item : SyntaxTree::named(node)) {
    const std::string t = SyntaxTree::type(item);
    if (t == "module") {
      declare(tree, item, domain, scope.within(tree.text(SyntaxTree::field(item, "name"))).modules());
    } else if (t == "entity" || t == "trait" || t == "enum") {
      const TSNode name = t == "enum" ? SyntaxTree::named(item, {"name"})[0] : SyntaxTree::field(item, "name");
      declared_[domain][scope.canonical(tree.text(name))] = t;
    }
  }
}

std::string Names::resolve(const std::string& text, const std::string& kind, const Scope& scope) const {
  const std::string* found = lookup(text, kind, scope);
  return found ? *found : text;
}

bool Names::declares(const std::string& text, const std::string& kind, const Scope& scope) const {
  return lookup(text, kind, scope) != nullptr;
}

const std::string* Names::lookup(const std::string& text, const std::string& kind, const Scope& scope) const {
  if (!scope.inDomain() || text.find(':') != std::string::npos) return nullptr;
  const auto found = declared_.find(scope.domain());
  if (found == declared_.end()) return nullptr;
  for (std::size_t depth = scope.modules().size() + 1; depth-- > 0;) {
    const auto hit = found->second.find(scope.at(depth, text));
    if (hit != found->second.end() && hit->second == kind) return &hit->first;
  }
  return nullptr;
}

const std::set<std::string>& Names::refsOf(const std::string& domain) const {
  static const std::set<std::string> kNone;
  const auto found = refs_.find(domain);
  return found == refs_.end() ? kNone : found->second;
}

}  // namespace dd
}  // namespace drift
