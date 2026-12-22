#include "drift/dd/DiagnosticUses.hpp"

namespace drift {
namespace dd {

std::vector<std::string> DiagnosticUses::refused(const std::vector<SyntaxTree>& trees) {
  DiagnosticUses uses;
  std::map<std::string, DeclaredCodes> domains;
  for (const SyntaxTree& tree : trees)
    for (const TSNode node : SyntaxTree::named(tree.root(), {"domain"}))
      uses.declared(tree, node, domains[tree.text(SyntaxTree::field(node, "name"))]);
  for (auto& [name, has] : domains)
    if (has.severities.empty()) has.severities = {"error", "info", "warning"};
  for (const SyntaxTree& tree : trees)
    for (const TSNode node : SyntaxTree::named(tree.root(), {"domain"})) {
      const std::string name = tree.text(SyntaxTree::field(node, "name"));
      uses.used(tree, node, name, domains[name]);
    }
  return uses.errors_;
}

// a module holds what a domain does; no entity, trait or enum writes a code or a severity
void DiagnosticUses::items(TSNode holder, const std::function<void(TSNode)>& visit) {
  for (const TSNode item : SyntaxTree::named(holder)) {
    visit(item);
    if (SyntaxTree::type(item) == "module") items(item, visit);
  }
}

void DiagnosticUses::declared(const SyntaxTree& tree, TSNode domain, DeclaredCodes& into) {
  items(domain, [&](TSNode node) {
    const std::string type = SyntaxTree::type(node);
    if (type == "severity_row") {
      into.severities.insert(tree.text(SyntaxTree::field(node, "name")));
    } else if (type == "code" || (type == "diagnostic" && !SyntaxTree::absent(SyntaxTree::field(node, "severity")))) {
      into.codes.insert(tree.text(SyntaxTree::field(node, "code")));
    }
  });
}

void DiagnosticUses::used(const SyntaxTree& tree, TSNode domain, const std::string& name, const DeclaredCodes& has) {
  static const std::set<std::string> kWriters = {"diagnostic", "code", "check", "rename"};
  items(domain, [&](TSNode node) {
    const std::string type = SyntaxTree::type(node);
    if (!kWriters.count(type)) return;
    const TSNode written = SyntaxTree::field(node, "severity");
    if (!SyntaxTree::absent(written)) return severity(tree, written, name, has);
    if (type != "diagnostic") return;
    const TSNode code = SyntaxTree::field(node, "code");
    if (!has.codes.count(tree.text(code)))
      errors_.push_back(tree.place(code) + ": diagnostic " + tree.text(code) + " is declared nowhere in domain " + name +
                        "; declare it once with its severity: diagnostic " + tree.text(code) + " : warning \"what it means\"");
  });
}

void DiagnosticUses::severity(const SyntaxTree& tree, TSNode written, const std::string& domain, const DeclaredCodes& has) {
  if (has.severities.count(tree.text(written))) return;
  std::string known;
  for (const std::string& s : has.severities) known += (known.empty() ? "" : ", ") + s;
  errors_.push_back(tree.place(written) + ": domain " + domain + " has no severity " + tree.text(written) + "; it has " + known);
}

}  // namespace dd
}  // namespace drift
