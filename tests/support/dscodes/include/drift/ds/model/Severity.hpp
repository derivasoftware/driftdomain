// A double of ds's include/drift/ds/model/Severity.hpp at driftspec 9486f958 (ds 0.3.128), kept to ds's text: the
// severities the generated Codes.cpp names (DS-1183).
#ifndef DRIFTDOMAIN_DSCODES_MODEL_SEVERITY_HPP
#define DRIFTDOMAIN_DSCODES_MODEL_SEVERITY_HPP

#include <cstddef>

#include "drift/core/finding/SeverityId.hpp"

namespace drift {
namespace ds {
namespace model {

/// How much a finding weighs (DS-379). What each one means, its printed name, whether it fails the check, whether it
/// is kept apart and what an editor shows it as, is a row of the metamodel's severity table: a new severity is one
/// value here and one row there, and every reader asks the row.
/// driftspec's three severities, as places in the severity table the metamodel hands driftcore's catalogue (DS-604).
struct Severity {
  static constexpr drift::core::finding::SeverityId error{0};
  static constexpr drift::core::finding::SeverityId warning{1};
  static constexpr drift::core::finding::SeverityId coverage{2};  ///< something not yet written: answered when asked, kept apart (DS-216)
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTDOMAIN_DSCODES_MODEL_SEVERITY_HPP
