#ifndef DRIFTDOMAIN_DD_SCENEOPTIONS_HPP
#define DRIFTDOMAIN_DD_SCENEOPTIONS_HPP

#include <string>
#include <vector>

#include "drift/core/format/Format.hpp"
#include "drift/core/scene/SceneDocument.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// What `dd scene` is asked (DS-1076): the domain's files, the instances, the format, and the boxes a page opens framed
/// on (--focus, code-f3's review), each named by its node or by its name in a domain of the scene.
class SceneOptions {
 public:
  /// The words after `scene`: [--instances PATH [--findings PATH]] [-f json|html] [--focus NAME]... DOMAIN...
  explicit SceneOptions(const std::vector<std::string>& named);
  /// Why the call is refused; empty when it is not.
  const std::string& refused() const;
  const std::vector<std::string>& domains() const;
  /// The instance document's path; empty when none is given.
  const std::string& instances() const;
  /// The document of what the domain's wheel found in those instances, as its findings_json writes it; empty when none is given,
  /// and the diagnostics are then said not to have been run (DS-1379).
  const std::string& findings() const;
  /// Whether it writes the viewer's page, rather than the scene in JSON.
  bool page() const;
  /// The page's options: titled after the IR's first domain, framed on what --focus names. LoadError for a name
  /// that is no box of the scene.
  drift::core::format::FormatOptions options(const Json& ir, const drift::core::scene::SceneDocument& scene) const;

 private:
  /// An option and its value, read.
  void read(const std::string& option, const std::string& value);
  /// Why the options read are refused; empty when they are not.
  std::string refusal() const;
  /// The node `name` stands for in `scene`: itself, or domain:name in a domain of the IR; "" when neither is a node.
  /// Throws LoadError when the name is a box in more than one domain.
  static std::string node(const std::string& name, const Json& ir, const drift::core::scene::SceneDocument& scene);
  std::vector<std::string> domains_;
  std::string instances_;
  std::string findings_;
  std::string format_ = "json";
  std::vector<std::string> focus_;
  std::string dangling_;  ///< an option written last, with no value
  std::string refused_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_SCENEOPTIONS_HPP
