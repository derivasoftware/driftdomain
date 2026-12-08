// A double of ds's model, only what the generated checks read (DS-968): they are compiled against it to count how their
// cost grows with the model, since driftdomain does not build ds. Kept to ds's names and signatures (driftspec 99817a3d).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_KIND_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_KIND_HPP

namespace drift {
namespace ds {
namespace model {

/// The kinds the generated artefact checks switch on.
enum class Kind { Package, Requirement, Verification };

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
