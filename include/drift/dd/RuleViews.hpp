#ifndef DRIFTDOMAIN_DD_RULEVIEWS_HPP
#define DRIFTDOMAIN_DD_RULEVIEWS_HPP

#include <map>
#include <string>
#include <vector>

#include "drift/core/scene/RuleView.hpp"
#include "drift/dd/DesignRules.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Lineage.hpp"
#include "drift/dd/Reported.hpp"

namespace drift {
namespace dd {

/// A domain's rules and diagnostics as the scene's logic layer (DS-1076, DS-1379). A rule speaks of the design: it carries
/// what dd check decided of it, on the boxes it speaks of, the metadomain's rules among them where they speak of one. A
/// diagnostic speaks of the data and says nothing until it is run over some: each case is written in its module, titled by
/// what its code means, its severity, its clauses and its fix as lines, covering the kinds it binds, a trait among them; a
/// code with no case is there too, as the tool's to tell (REQ-01828-1). Each says the kinds it applies to (DS-1375), those that inherit it with the base or trait they have it from. What a
/// run of them found is a breach of the rule of its code, on the kind of the instance it is about.
class RuleViews {
 public:
  /// The rules and the diagnostics of every domain of an IR document; `run`: whether there are instances to run them over.
  RuleViews(const Json& ir, bool run);
  /// Each finding of `found` as a breach of its rule, the instances of `instances` telling each one's kind.
  void breach(const std::vector<Reported>& found, const Json& instances);
  const std::vector<drift::core::scene::RuleView>& rules() const;

 private:
  void checks(const Json& domain, const Lineage& lineage, bool run);
  /// A diagnostic of the domain, as its code says it: its name, what it means, its severity and how an editor marks it.
  static drift::core::scene::RuleView diagnostic(const Json& domain, const Json& code, const std::string& id);
  /// The codes of the domain no case tells: the tool's own (REQ-01828-1).
  void told(const Json& domain, bool run);
  /// A rule as decided over the design, for the boxes of `domain` it speaks of.
  void rule(const DecidedRule& decided, const std::string& domain);
  /// The kinds a rule written for `bound` applies to: each of them, and every kind with one above it, from the nearest.
  static std::vector<drift::core::scene::RuleReach> reach(const std::vector<std::string>& bound, const Lineage& lineage);
  /// How an editor marks a severity of the domain: as the domain declares it, else error and warning as themselves and
  /// any other as information.
  static std::string level(const Json& domain, const std::string& severity);
  /// Where a rule is written, as the document says (DS-1328).
  static void place(const Json& written, drift::core::scene::RuleView& out_rule);
  /// The rule a finding of `code` about an instance on node `node` breaks: the first of its code that applies to the
  /// node, else the first of its code; null when no rule has the code.
  drift::core::scene::RuleView* of(const std::string& code, const std::string& node);
  std::vector<drift::core::scene::RuleView> rules_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RULEVIEWS_HPP
