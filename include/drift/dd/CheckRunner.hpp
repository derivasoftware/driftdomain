#ifndef DRIFTDOMAIN_DD_CHECKRUNNER_HPP
#define DRIFTDOMAIN_DD_CHECKRUNNER_HPP

#include <set>
#include <string>
#include <vector>

#include "drift/dd/CheckDecl.hpp"
#include "drift/dd/Evaluator.hpp"
#include "drift/dd/Findings.hpp"
#include "drift/dd/Value.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// Each domain check over every binding of its variables (a kind's instances, a group, a cycle, the members an
/// element binding ranges over): a binding that passes where and breaks the assertion (or every one that passes,
/// with no assertion) is a finding about its subject. A binding that reads an absent is skipped.
class CheckRunner {
 public:
  CheckRunner(const Workspace& workspace, Findings& findings, std::set<std::string>& inProgress)
      : workspace_(workspace), findings_(findings), inProgress_(inProgress) {}

  void run();

 private:
  void bind(std::size_t n);
  void bindOver(std::size_t n, const std::vector<Value>& members);
  /// An evaluator with the first `upto` variables bound.
  Evaluator evaluator(std::size_t upto) const;
  void finding();
  /// Whether the bound check reports: it passes where and breaks its assertion, and its values read.
  bool reports(Evaluator& ev) const;
  /// The instance it reports about; -1 when the subject reads an absent or names no entity.
  int subject(Evaluator& ev) const;
  /// The finding, where `place at` puts it, else at its subject (DS-1048).
  void place(Evaluator& ev, const Instance& about, const std::string& message, const std::vector<std::string>& bound) const;
  /// The other instances this binding holds, by key, each once: those its check's binds names, in that order
  /// (DS-1126), else every variable's, in their order (DS-1083): what an instance variable picked and what an element
  /// variable holds when it is an entity.
  std::vector<std::string> bound(int about) const;
  static drift::core::finding::Location location(const Json& written);

  const Workspace& workspace_;
  Findings& findings_;
  std::set<std::string>& inProgress_;
  const CheckDecl* check_ = nullptr;
  std::vector<std::vector<int>> instances_;
  std::vector<int> pick_;
  std::vector<Value> element_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_CHECKRUNNER_HPP
