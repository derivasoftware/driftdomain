#ifndef DRIFTDOMAIN_DD_EVALUATOR_HPP
#define DRIFTDOMAIN_DD_EVALUATOR_HPP

#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Value.hpp"
#include "drift/dd/Workspace.hpp"

namespace drift {
namespace dd {

/// An expression evaluated over the workspace: in a rule the instance is the context (`self`), in a check the
/// variables are bound to instances (`vars`) or to members (`vals`). Reading an absent optional throws Absent, and
/// the rule or the check is skipped for that binding. Both sides of an operation are evaluated.
class Evaluator {
 public:
  /// `inProgress`: the predicate calls being evaluated, shared by every evaluator of a run.
  Evaluator(const Workspace& workspace, std::set<std::string>& inProgress) : workspace_(workspace), inProgress_(inProgress) {}

  /// An evaluator with the same bindings, one more element bound.
  Evaluator with(const std::string& var, const Value& member) const;
  /// An evaluator with the same bindings, one more instance bound.
  Evaluator withInstance(const std::string& var, int instance) const;

  Value eval(const Json& expr);
  /// The members an element binding ranges over: a ref's written targets (an entity when resolved, else its text),
  /// an inverse's entities, a collection's members.
  std::vector<Value> elements(const Json& expr);
  /// An instance's member: its name, an attribute's effective value, or a ref's or an inverse's targets.
  Value attributeValue(int instance, const std::string& member) const;
  /// A path as (instance, member); member empty when the path is the entity itself. A first name that is no variable
  /// is a member of `self`; with no `self` (a check), it is absent.
  std::pair<int, std::string> locate(const Json& path) const;
  Value path(const Json& path);
  /// The instance a variable is bound to, or -1.
  int var(const std::string& name) const;
  /// The member an element variable is bound to, or nullptr.
  const Value* val(const std::string& name) const;
  /// The text a template placeholder gives.
  std::string text(const Value& value, int domain) const;

  const Workspace& workspace() const { return workspace_; }
  std::set<std::string>& inProgress() const { return inProgress_; }

  int self = -1;
  std::vector<std::pair<std::string, int>> vars;
  std::vector<std::pair<std::string, Value>> vals;

 private:
  std::vector<Value> refTargets(int instance, const std::string& ref) const;
  Value all(const Json& expr);
  Value anyIn(const Json& expr);
  Value firstIn(const Json& expr);
  Value countIn(const Json& expr);
  Value anyOf(const Json& expr);
  Value operation(const Json& expr);
  Value among(const Value& l, const Value& r) const;
  /// Whether `where` holds for an evaluator; one that reads an absent: does not.
  static bool passes(Evaluator& inner, const Json& expr);
  Value elementMember(const Value& bound, const Json& path) const;
  Value enumValue(const AttributeDecl& attribute, const Json& written) const;

  const Workspace& workspace_;
  std::set<std::string>& inProgress_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_EVALUATOR_HPP
