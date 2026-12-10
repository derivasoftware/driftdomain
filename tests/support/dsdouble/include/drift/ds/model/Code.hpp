// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_CODE_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_CODE_HPP

namespace drift {
namespace ds {
namespace model {

/// The codes the generated checks report: the artefact checks', and DS-1028's.
enum class Code { W_REQ_NO_VERIFICATION, W_VER_NO_TEST, W_PARENT_IGNORED, W_DEFINITION_NO_CASE };

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
