#include "drift/dd/DomainCheck.hpp"

#include <algorithm>
#include <tuple>
#include <utility>

#include "drift/dd/IrLoader.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/OneName.hpp"

namespace drift {
namespace dd {

std::vector<std::string> DomainCheck::of(const Json& document) {
  Model model;
  IrLoader(model).declare(document);
  DomainCheck check(model);
  for (const RuleDecl& rule : model.rules()) check.typed(rule, rule.located, rule.location);
  for (const CheckDecl& one : model.checks()) check.typed(one, one.located, one.location);
  for (const auto& predicate : model.predicates()) check.typed(predicate.second, false, {});
  for (DomainError& one : OneName::of(model)) check.errors_.push_back(std::move(one));
  std::stable_sort(check.errors_.begin(), check.errors_.end(), [](const DomainError& a, const DomainError& b) {
    return std::tie(a.location.file, a.location.line) < std::tie(b.location.file, b.location.line);
  });
  std::vector<std::string> out;
  for (const DomainError& e : check.errors_) {
    const std::string at = e.location.file.empty() ? "" : e.location.file + ":" + std::to_string(e.location.line) + ": ";
    if (std::find(out.begin(), out.end(), at + e.said) == out.end()) out.push_back(at + e.said);  // a name read twice, once
  }
  return out;
}

template <class Typed>
void DomainCheck::typed(const Typed& declared, bool located, const drift::core::finding::Location& location) {
  std::vector<std::string> unknown;
  const ExpressionTyper typer(model_, &unknown);
  try {
    typer.check(declared);
  } catch (const LoadError& error) {
    unknown.push_back(error.what());
  }
  for (const std::string& said : unknown) errors_.push_back({located ? location : drift::core::finding::Location{}, said});
}

}  // namespace dd
}  // namespace drift
