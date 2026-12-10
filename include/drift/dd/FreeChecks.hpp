#ifndef DRIFTDOMAIN_DD_FREECHECKS_HPP
#define DRIFTDOMAIN_DD_FREECHECKS_HPP

#include <string>

#include "drift/dd/Findings.hpp"
#include "drift/dd/Instance.hpp"
#include "drift/dd/KindDecl.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/Revisions.hpp"
#include "drift/dd/UnreadDomains.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// The checks every domain has without writing them, over each instance: its kind known, its name of its kind's
/// pattern, each attribute declared and of its type (else its default, else missing unless optional), each ref
/// declared, within its multiplicity and naming instances of its target, and each move of its history allowed. They
/// fill the instances' effective values and the relation tables the rules and checks then read.
class FreeChecks {
 public:
  FreeChecks(const Model& model, Workspace& workspace, Findings& findings, UnreadDomains& unread)
      : model_(model), workspace_(workspace), findings_(findings), unread_(unread) {}

  void run();
  /// After HeldValues: a required held attribute an instance neither writes nor holds from a container, E-ATTR-MISSING
  /// (DS-1061, REQ-00940-1); run() leaves those to it, a held value being settled only then.
  void heldMissing();

 private:
  void instance(int id);
  void attributes(Instance& instance, const KindDecl& kind);
  void defaults(Instance& instance, const KindDecl& kind);
  void refs(int id, const KindDecl& kind);
  void targets(int id, const RefDecl& ref, const Json& written);
  int resolved(const RefDecl& ref, const std::string& name) const;
  /// Of the instances `qualified` names, the first of a kind `ref` takes, else the first; -1 when none (DS-957).
  int named(const RefDecl& ref, const std::string& qualified) const;
  bool revisioned(int id, const RefDecl& ref, const std::string& name);
  int latest(const RefDecl& ref, const std::string& base) const;
  void transitions(const Instance& instance, const KindDecl& kind);

  const Model& model_;
  Workspace& workspace_;
  Findings& findings_;
  UnreadDomains& unread_;  ///< the domains named and not loaded (DS-1004)
  const Revisions* revisions_ = nullptr;  ///< while run() runs
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_FREECHECKS_HPP
