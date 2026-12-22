#ifndef DRIFTDOMAIN_DD_IRLOADER_HPP
#define DRIFTDOMAIN_DD_IRLOADER_HPP

#include <string>

#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"

namespace drift {
namespace dd {

/// A dd-ir/0 domain document loaded into a model, in passes: the top traits; every domain's enums, type families,
/// traits and entities registered, so foreign and forward names resolve; each entity's descent, a cycle refused; the
/// kinds merged; the layers' relations added as refs of their from entity and its descendants; the checks; and
/// every rule, check and predicate typed.
class IrLoader {
 public:
  explicit IrLoader(Model& model) : model_(model) {}

  /// LoadError when the document breaks the contract.
  void load(const Json& ir);
  /// The same, no expression typed: for who types them one by one (DS-1379).
  void declare(const Json& ir);

 private:
  void domain(const Json& written);
  void entities(const Json& written, int domain, const std::string& where);
  void descend();
  /// Each kind's core base, its parents' cycle refused.
  void bases();
  /// Every held attribute's kind is held by some ref whose base is contains; a LoadError names the first that is not.
  void heldHaveATree() const;
  void layer(const Json& written);

  Model& model_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_IRLOADER_HPP
