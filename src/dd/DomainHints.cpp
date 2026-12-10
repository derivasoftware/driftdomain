#include "drift/dd/DomainHints.hpp"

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

}  // namespace dd
}  // namespace drift
