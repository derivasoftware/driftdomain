#ifndef DRIFTDOMAIN_DD_MEANINGJSON_HPP
#define DRIFTDOMAIN_DD_MEANINGJSON_HPP

#include <vector>

#include "drift/dd/DomainChange.hpp"
#include "drift/dd/InstanceHit.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/NewFinding.hpp"

namespace drift {
namespace dd {

/// What `dd meaning` writes (DS-1045): "matching" (how the two versions are paired: "ladder", driftcore's matching
/// ladder), each change of the domain with its verdict (a moved one with the key it came from and the ladder's rule), the verdicts counted, the predicted hits, the instances a
/// change reaches without breaking them, the observed new findings with their cause, and "counts": instances predicted and observed, findings by schema (of them by_fallback, put down to
/// what reaches the subject or its first hit, no hit's code naming theirs) and by check, and those
/// put down to nothing ("unattributed") and the predictions no finding shows ("unobserved"), listed apart too.
class MeaningJson {
 public:
  static Json of(const std::vector<DomainChange>& changes, const std::vector<InstanceHit>& hits,
                 const std::vector<InstanceHit>& reached, const std::vector<NewFinding>& found,
                 const std::vector<InstanceHit>& unobserved);

 private:
  static Json hit(const InstanceHit& h);
};

}  // namespace dd
}  // namespace drift

#endif
