#ifndef DRIFTDOMAIN_DD_DOMAINHINTS_HPP
#define DRIFTDOMAIN_DD_DOMAINHINTS_HPP

#include <string>
#include <string_view>

#include "drift/core/delta/IMatchHints.hpp"
#include "drift/core/facts/FactBase.hpp"

namespace drift {
namespace dd {

/// What only dd knows when the ladder pairs two versions of a domain (DS-1045): a declaration's name is the last part
/// of its key, what stays when it moves (structure.box.language and structure.module.language are both language, a
/// check's key its code); nothing carries a lineage; a kind is related to itself. Given the version after, a kind derives
/// from the kinds up its "inherits" chain, so a member moved up to one of them is lifted (DS-1064).
class DomainHints : public drift::core::delta::IMatchHints {
 public:
  DomainHints() = default;
  explicit DomainHints(const drift::core::facts::FactBase& after) : after_(&after) {}
  std::string name(std::string_view key, std::string_view kind) const override;
  std::string lineage(std::string_view key, std::string_view kind) const override;
  bool related(std::string_view kindBefore, std::string_view kindAfter) const override;
  bool inheritsFrom(std::string_view child, std::string_view ancestor) const override;

 private:
  const drift::core::facts::FactBase* after_ = nullptr;  // none: nothing derives from anything
};

}  // namespace dd
}  // namespace drift

#endif
