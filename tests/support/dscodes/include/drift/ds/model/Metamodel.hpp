// A double of ds's include/drift/ds/model/Metamodel.hpp at driftspec 9486f958 (ds 0.3.128): the two builders of its
// catalogue, as ds declares them, so the generated Code.hpp and Codes.cpp compile and link as in ds (DS-1183).
#ifndef DRIFTDOMAIN_DSCODES_MODEL_METAMODEL_HPP
#define DRIFTDOMAIN_DSCODES_MODEL_METAMODEL_HPP

#include <vector>

#include "drift/core/finding/CodeRow.hpp"
#include "drift/core/finding/SeverityRow.hpp"
#include "drift/ds/model/Code.hpp"
#include "drift/ds/model/Severity.hpp"

namespace drift {
namespace ds {
namespace model {

class Metamodel {
 public:
  /// The catalogue of finding codes (Codes.cpp), checked to hold one row per Code in its order.
  static std::vector<drift::core::finding::CodeRow<drift::ds::model::Code>> buildCodes();
  /// The severity table (Codes.cpp), checked to hold one row per Severity in its order.
  static std::vector<drift::core::finding::SeverityRow> buildSeverities();
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif  // DRIFTDOMAIN_DSCODES_MODEL_METAMODEL_HPP
