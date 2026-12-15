// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_CODE_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_CODE_HPP

namespace drift {
namespace ds {
namespace model {

/// The codes the generated checks report: the artefact checks', and those of DS-1028 to DS-1033, DS-1047, DS-1049, DS-1109.
enum class Code { W_REQ_NO_VERIFICATION, W_VER_NO_TEST, W_PARENT_IGNORED, W_DEFINITION_NO_CASE,
                  W_RULE_NO_CLAIM, W_DIAGRAM_DEPTH, W_USECASE_UNREALISED, W_FIELD_UNKNOWN, W_LANGUAGE_UNKNOWN, W_WALK_EMPTY,
                  E_DATACLASS_ABSTRACT, E_REFINES_CYCLE, E_INHERITANCE_CYCLE, E_MSG_ARITY, W_CST_NO_VERIFICATION, W_DIAGRAM_NEIGHBOURS,
                  W_OPERATION_NO_BEHAVIOUR, W_INTERFACE_SIGNATURE, W_FIELD_VALUE };

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
