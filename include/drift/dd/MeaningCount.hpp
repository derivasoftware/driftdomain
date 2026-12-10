#ifndef DRIFTDOMAIN_DD_MEANINGCOUNT_HPP
#define DRIFTDOMAIN_DD_MEANINGCOUNT_HPP

#include <map>
#include <regex>
#include <string>
#include <vector>

#include "drift/dd/DomainChange.hpp"
#include "drift/dd/Engine.hpp"
#include "drift/dd/InstanceHit.hpp"
#include "drift/dd/NewFinding.hpp"
#include "drift/dd/Reported.hpp"

namespace drift {
namespace dd {

/// The instances a domain's change breaks, counted two ways (DS-1045, REQ-01490-1). Predicted: each instance of the
/// earlier version's workspace held to the later version's kind of its name, member by member, against the earlier
/// one, so only what the change refuses counts (a retyped attribute breaks the values the new type refuses, not the
/// others). Observed: the findings the later version reports and the earlier does not, over the same document, by
/// code and subject. Each observed finding is put down to one change: to a check or a code of its code the delta adds
/// or changes, else to a change on its subject, predicted to break it or reaching it (a value judged anew: refused before and
/// accepted after, or read as a clause); none is left over, and each predicted instance shows a new finding. The changes
/// come paired by driftcore's ladder, a member moved found by the key it came from.
class MeaningCount {
 public:
  /// `after` run: a required held attribute breaks the instances that hold none from a container once its values settle.
  static std::vector<InstanceHit> predicted(const Engine& before, const Engine& after, const std::vector<DomainChange>& changes);
  /// The findings `is` holds more of than `was`, by code and subject, each once per time more: a message reworded is
  /// how the domain tells it (prose), not a finding more.
  static std::vector<NewFinding> observed(const std::vector<Reported>& was, const std::vector<Reported>& is);
  /// The instances a change reaches without breaking them, a value it has judged anew: one the earlier version
  /// refused and the later accepts, so the checks now read it (its E-ATTR-TYPE goes, what a check says of it may come),
  /// or one the later version reads as a clause of the rule language, as it did not (DS-960), so the rules it writes
  /// are now validated.
  static std::vector<InstanceHit> reached(const Engine& before, const Engine& after, const std::vector<DomainChange>& changes);
  /// `found` with its cause and key set: "check" for a check's or a code's change of its code, else "schema" for a
  /// predicted or a reached instance as its subject, the key of the hit its code says (E-ATTR-TYPE a value refused,
  /// E-MULTIPLICITY a ref's bounds…), else of what reaches it (a check reading a value judged anew), else of its first.
  static void attribute(std::vector<NewFinding>& found, const std::vector<InstanceHit>& hits,
                        const std::vector<InstanceHit>& reached, const std::vector<DomainChange>& changes);
  /// The predicted hits whose instance shows no new finding.
  static std::vector<InstanceHit> unobserved(const std::vector<InstanceHit>& hits, const std::vector<NewFinding>& found);

 private:
  static void attributes(const Engine& before, const Engine& after, const Instance& in, int now,
                         const std::vector<std::string>& lineage, const std::vector<DomainChange>& changes,
                         std::vector<InstanceHit>& out);
  static void refs(const Engine& before, const Engine& after, int id, int now, const std::vector<std::string>& lineage,
                   const std::vector<DomainChange>& changes, std::vector<InstanceHit>& out);
  /// The keys that may declare a member of `kind`: it, its ancestors and their traits.
  static std::vector<std::string> lineage(const Model& model, int kind);
  /// The change of `member` declared in the lineage, else of the lineage itself; "" when none.
  static std::string keyOf(const std::vector<DomainChange>& changes, const std::vector<std::string>& lineage,
                           const std::string& member);
  /// The change of `member` declared in the lineage, a moved one found by the key it came from; "" when none.
  static std::string memberKey(const std::vector<DomainChange>& changes, const std::vector<std::string>& lineage,
                               const std::string& member);
  static bool required(const AttributeDecl* attribute);
  /// Whether the instance of that name holds a value of the attribute in the run of `after`, written or held.
  static bool holds(const Engine& after, const std::string& qualified, const std::string& attribute);
  /// `pattern` compiled, once per run: kept in `outPatterns`, which it fills.
  static const std::regex& compiled(std::map<std::string, std::regex>& outPatterns, const std::string& pattern);
  /// Whether a finding of `code` is what a hit of `why` makes the engine report.
  static bool says(const std::string& code, const std::string& why);
};

}  // namespace dd
}  // namespace drift

#endif
