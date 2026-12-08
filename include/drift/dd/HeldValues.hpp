#ifndef DRIFTDOMAIN_DD_HELDVALUES_HPP
#define DRIFTDOMAIN_DD_HELDVALUES_HPP

#include <string>
#include <vector>

#include "drift/dd/Model.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// The values of held attributes (DS-962): an instance that writes none holds the one its nearest container writes, up
/// the containment tree (the refs whose base is `contains`, holder to held), stopping at a cycle. Only a container whose
/// kind declares the attribute, of the same name and type, gives its value; one that does not is passed through. Filled
/// once per run, after the free checks have filled what each instance writes and the relations: one walk per held
/// attribute, each instance settled once, so the pass is linear in the instances.
class HeldValues {
 public:
  HeldValues(const Model& model, Workspace& workspace) : model_(model), workspace_(workspace) {}
  void run();

 private:
  static constexpr int kUnsettled = -2;  ///< an instance not asked yet
  static constexpr int kAsking = -3;     ///< on the way up: met again, the tree has a cycle there

  /// The instance nearest `id` up the tree, itself included, that writes `held` (its name and type); -1 when none.
  int writer(int id, const AttributeDecl& held, std::vector<int>& settled, const std::vector<int>& container) const;
  /// Whether the instance's kind declares the attribute with the same name and type, and it writes it, well typed.
  bool writes(int id, const AttributeDecl& held) const;

  const Model& model_;
  Workspace& workspace_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_HELDVALUES_HPP
