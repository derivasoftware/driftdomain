#ifndef DRIFTDOMAIN_DD_RULEVIEWS_HPP
#define DRIFTDOMAIN_DD_RULEVIEWS_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/core/scene/RuleView.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reported.hpp"

namespace drift {
namespace dd {

/// A domain's checks as the scene's logic layer (DS-1076): each check a rule, written in its module, its clauses as
/// lines, covering the kinds it binds; and what a run of dd check found, each finding a breach of the check of its
/// code, on the kind of the instance it is about.
class RuleViews {
 public:
  /// The checks of every domain of an IR document.
  explicit RuleViews(const Json& ir);
  /// Each finding of `found` as a breach of its rule, the instances of `instances` telling each one's kind.
  void breach(const std::vector<Reported>& found, const Json& instances);
  const std::vector<drift::core::scene::RuleView>& rules() const;

 private:
  /// The rule a finding of `code` about an instance on node `node` breaks: the first of its code that covers the
  /// node, else the first of its code; null when no rule has the code.
  drift::core::scene::RuleView* of(const std::string& code, const std::string& node);
  std::vector<drift::core::scene::RuleView> rules_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RULEVIEWS_HPP
