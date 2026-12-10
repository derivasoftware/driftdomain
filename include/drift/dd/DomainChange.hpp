#ifndef DRIFTDOMAIN_DD_DOMAINCHANGE_HPP
#define DRIFTDOMAIN_DD_DOMAINCHANGE_HPP

#include <string>
#include <vector>

#include "drift/dd/Verdict.hpp"

namespace drift {
namespace dd {

/// One declaration of a domain that changed between two versions (DS-1045), keyed as DomainFacts keys it: its kind
/// (entity, attribute, ref, check…), how it changed (added, removed, changed with the fields that changed, or moved:
/// the ladder paired it with `from`, a key of the earlier version, by `rule`), what that means, and for a check or a
/// code the code it reports.
struct DomainChange {
  std::string key;
  std::string kind;
  std::string change;
  std::vector<std::string> fields;
  Verdict verdict = Verdict::Neutral;
  std::string code;
  std::string from;
  std::string rule;
};

}  // namespace dd
}  // namespace drift

#endif
