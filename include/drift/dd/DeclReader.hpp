#ifndef DRIFTDOMAIN_DD_DECLREADER_HPP
#define DRIFTDOMAIN_DD_DECLREADER_HPP

#include <string>
#include <vector>

#include "drift/dd/AttributeDecl.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/RefDecl.hpp"

namespace drift {
namespace dd {

/// The declarations an entity and a trait share, read from the IR into the model: attributes, refs, rules and
/// transitions; and a whole trait.
class DeclReader {
 public:
  explicit DeclReader(Model& model) : model_(model) {}

  /// A trait of `domain` (-1: outside any domain), its enums visible to its own attributes.
  void trait(const Json& written, int domain);
  /// An attribute, its type read in `trait` (or none, -1) and `domain`.
  AttributeDecl attribute(const Json& written, int trait, int domain, const std::string& where) const;
  /// A ref whose target is written qualified as `target`: its multiplicity, base and inverse checked.
  /// A ref as written: its target is a kind, several kinds (an array) or any kind ("*"), each qualified from
  /// `domain`; outside any domain (-1) each kind must be written qualified.
  RefDecl ref(const Json& written, int domain, const std::string& where);
  /// A ref's written target into `decl`: one kind, several (an array) or any ("*"), each qualified from `domain`.
  void target(const Json& target, int domain, const std::string& where, RefDecl& decl);
  /// A rule of `owner` added to the model; its id.
  int rule(const Json& written, const std::string& owner, int domain);
  /// The rules written under `rules` of `written`, each added; their ids appended to `ids`.
  void rules(const Json& written, const std::string& owner, int domain, const std::string& where, std::vector<int>& ids);

 private:
  void enums(const Json& written, int trait, const std::string& where);
  void transitions(const Json& written, int trait, const std::string& where);
  void traitRefs(const Json& written, int trait, int domain, std::vector<int>& rules);

  Model& model_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DECLREADER_HPP
