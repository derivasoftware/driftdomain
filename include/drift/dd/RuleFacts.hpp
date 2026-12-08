#ifndef DRIFTDOMAIN_DD_RULEFACTS_HPP
#define DRIFTDOMAIN_DD_RULEFACTS_HPP

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/Model.hpp"
#include "drift/dd/Workspace.hpp"
#include "drift/dd/store/rules/Facts.hpp"

namespace drift {
namespace dd {

/// What the rules a document writes read (DS-960), from the loaded domains and the workspace's instances. The words are
/// the domain's: a kind by its short name (logic.rule: rule), a relation by a ref's name or its inverse's, `contains` for
/// every ref whose base is contains, a flag a bool attribute, a field an attribute; an entity by its instance's name.
class RuleFacts : public store::rules::Facts {
 public:
  explicit RuleFacts(const Workspace& workspace);

  bool kind(const std::string& word) const override { return kinds_.count(word) > 0; }
  std::vector<std::string> kinds() const override;
  bool flag(const std::string& word) const override { return flags_.count(word) > 0; }
  bool relation(const std::string& word) const override;
  bool joins(const std::string& relation, const std::string& kind, bool from) const override;
  store::rules::FieldSpec field(const std::string& name) const override;
  std::set<std::string> fields() const override { return fields_; }

  bool declared(const std::string& id) const override { return instances_.count(id) > 0; }
  std::string kindOf(const std::string& id) const override;
  bool written(const std::string& field) const override { return written_.count(field) > 0; }
  bool written(const std::string& field, const std::string& value) const override;
  std::set<std::string> writtenFields() const override;

  /// A kind's short name: logic.rule -> rule.
  static std::string shortName(const std::string& name);
  /// An attribute's value as a rule reads it: a text as it is, anything else as JSON writes it.
  static std::string text(const Json& value);

 private:
  // whether an entity of the kinds `kind` names can stand at the end of `ref` (`declaring`: the end that declares it)
  bool stands(const RefDecl& ref, const std::vector<int>& kind, bool declaring) const;
  std::set<int> related(const std::vector<int>& kind) const;
  std::vector<const RefDecl*> refsOf(const std::string& relation, std::vector<const RefDecl*>& inverted) const;

  const Workspace& workspace_;
  const Model& model_;
  std::map<std::string, std::vector<int>> kinds_;  // short name -> kind ids
  std::set<std::string> flags_;
  std::set<std::string> fields_;
  std::map<int, std::vector<int>> declaring_;  // ref id -> the kinds that have it
  std::map<std::string, int> instances_;       // name -> instance
  std::map<std::string, std::set<std::string>> written_;  // field -> the values written
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RULEFACTS_HPP
