#include "drift/dd/DomainHints.hpp"

#include <set>

namespace drift {
namespace dd {

std::string DomainHints::name(std::string_view key, std::string_view) const {
  std::string_view n = key.substr(key.rfind(':') == std::string_view::npos ? 0 : key.rfind(':') + 1);
  const std::string_view::size_type dot = n.rfind('.');
  if (dot != std::string_view::npos) n = n.substr(dot + 1);
  return std::string(n);
}

std::string DomainHints::lineage(std::string_view, std::string_view) const { return ""; }

bool DomainHints::related(std::string_view kindBefore, std::string_view kindAfter) const { return kindBefore == kindAfter; }

bool DomainHints::inheritsFrom(std::string_view child, std::string_view ancestor) const {
  using drift::core::facts::FactBase;
  if (!after_) return false;
  const std::uint32_t inherits = after_->relationKindNamed("inherits");
  if (inherits == FactBase::none() || after_->entityOf(child) == FactBase::none()) return false;
  std::set<std::string> seen;  // a cycle in a domain being edited ends the walk
  for (std::string k(child); !k.empty() && seen.insert(k).second;) {
    std::string up;
    for (const std::uint32_t row : after_->outgoing(inherits, k)) up = std::string(after_->to(row));
    if (up == ancestor) return true;
    k = up;
  }
  return false;
}

}  // namespace dd
}  // namespace drift
