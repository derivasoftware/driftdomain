#ifndef DRIFTDOMAIN_DD_ENGINE_HPP
#define DRIFTDOMAIN_DD_ENGINE_HPP

#include <memory>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/Codes.hpp"
#include "drift/dd/Findings.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/UnreadDomains.hpp"
#include "drift/dd/Reported.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// The metadomain's engine, moved from the PoC (spike/dd-engine): a dd-ir/0 domain document loaded at run time,
/// instances loaded onto it, and the free checks, the rules and the domain's checks run into findings made by
/// driftcore's catalogue of the codes the domain declares.
class Engine {
 public:
  Engine() : workspace_(model_), unread_(model_) {}

  /// LoadError when the document breaks the contract, or prints one code with two severities.
  void loadIr(const Json& ir);
  /// LoadError when the document breaks the contract; after loadIr.
  void loadInstances(const Json& document);
  /// The same, the document's instances moved into the workspace, not copied (DS-1133).
  void loadInstances(Json&& document);
  /// The findings, sorted, each once.
  std::vector<Reported> run();
  /// {"findings": [...]} as the PoC's engine writes it, and `not_read`: the domains the run named and did not load,
  /// first named first, when there is one (DS-1004).
  std::string written(const std::vector<Reported>& findings) const;
  /// Whether a finding's severity fails the check: a generated dd_check exits 1 (DS-963).
  bool fails(const std::vector<Reported>& findings) const;
  const Model& model() const { return model_; }
  /// The instances and their relations the last run read (DS-1044).
  const Workspace& workspace() const { return workspace_; }
  /// A finding's severity by the name the domain gives it (DS-1044).
  std::string severityName(const Reported& reported) const;

 private:
  Model model_;
  Workspace workspace_;
  std::unique_ptr<Codes> codes_;
  std::unique_ptr<Findings> findings_;
  std::set<std::string> inProgress_;
  UnreadDomains unread_;  ///< the domains the last run named and did not load (DS-1004)
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_ENGINE_HPP
