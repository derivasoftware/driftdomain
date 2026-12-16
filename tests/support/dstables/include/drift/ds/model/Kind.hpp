// A double of ds's model for its Metamodel tables (DS-1026): the generated modules are compiled and linked against it,
// since driftdomain does not build ds. Kept to ds's names and signatures (driftspec 62456d72).
#ifndef DRIFTDOMAIN_DSTABLES_MODEL_KIND_HPP
#define DRIFTDOMAIN_DSTABLES_MODEL_KIND_HPP

namespace drift {
namespace ds {
namespace model {

/// Every kind of ds, in the order of their identities (driftspec's mappings/driftspec.json).
enum class Kind { Package, Module, Requirement, Verification, Interface, Operation, View, Constraint, Class, Enum, Function, Method, Attribute, Operator, Sequence, Message, Frame, State, Diagram, UseCase, Outcome, Rule, Definition, Step, Deployment };

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
