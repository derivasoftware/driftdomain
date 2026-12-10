// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_CODE_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_CODE_HPP

namespace drift {
namespace ds {
namespace model {

/// The codes the generated checks report: the artefact checks', and those of DS-1028 and DS-1029.
enum class Code { W_REQ_NO_VERIFICATION, W_VER_NO_TEST, W_PARENT_IGNORED, W_DEFINITION_NO_CASE,
                  W_RULE_NO_CLAIM, W_DIAGRAM_DEPTH };

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
