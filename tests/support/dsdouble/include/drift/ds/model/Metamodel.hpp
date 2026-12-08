// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_METAMODEL_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_METAMODEL_HPP

#include <string>
#include <utility>

#include "drift/core/finding/Finding.hpp"
#include "drift/ds/model/Code.hpp"

namespace drift {
namespace ds {
namespace model {

/// Makes a finding from a code, as ds's Metamodel::finding does through its catalogue.
class Metamodel {
 public:
  drift::core::finding::Finding finding(Code code, std::string message, drift::core::finding::Location location,
                                        std::string subject) const {
    return {code == Code::W_REQ_NO_VERIFICATION ? "W-REQ-NO-VERIFICATION" : "W-VER-NO-TEST",
            drift::core::finding::SeverityId(0), std::move(message), std::move(location), std::move(subject)};
  }
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
