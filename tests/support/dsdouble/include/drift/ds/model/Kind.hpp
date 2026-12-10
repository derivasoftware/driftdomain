// A double of ds's model, only what the generated checks read (DS-968): they are compiled against it to count how their
// cost grows with the model, since driftdomain does not build ds. Kept to ds's names and signatures (driftspec 99817a3d).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_KIND_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_KIND_HPP

namespace drift {
namespace ds {
namespace model {

/// The kinds the generated checks switch on: the artefact checks', and those of DS-1028 to DS-1032.
enum class Kind {
  Package, Requirement, Verification, Constraint, Definition, Rule, Diagram, UseCase,
  Outcome, View, Sequence, Message, Frame, State, Step,
  Module, Interface, Operation, Class, Enum, Function, Method, Attribute, Operator
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
