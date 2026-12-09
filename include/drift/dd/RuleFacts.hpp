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

  std::vector<std::string> members(const std::string& kind) const override { return listed(members_, kind); }
  std::vector<std::string> targets(const std::string& relation, const std::string& from) const override;
  std::vector<std::string> sources(const std::string& relation, const std::string& to) const override;
  std::vector<std::string> holdersOf(const std::string& relation) const override;
  std::string parentOf(const std::string& id) const override;
  std::vector<std::string> children(const std::string& id) const override { return listed(children_, id); }
  std::string fieldOf(const std::string& id, const std::string& field) const override;
  std::string propertyOf(const std::string& id, const std::string& property) const override;
  bool flagged(const std::string& id, const std::string& flag) const override;
  std::vector<std::pair<std::string, std::string>> argsTo(const std::string& call) const override;
  /// The names of a callable's parameters, from its params ("msg: int, tag: string", or one "name: type" each).
  static std::vector<std::string> parameterNames(const Json& params);

  /// An entity's name as ds names it, from its id: what follows the last ::, else the last @ (shop@store::Cart -> Cart,
  /// shop@store -> store, shop -> shop).
  static std::string entityName(const std::string& id);

  /// A kind's short name: logic.rule -> rule.
  static std::string shortName(const std::string& name);
  /// An attribute's value as a rule reads it: a text as it is, anything else as JSON writes it.
  static std::string text(const Json& value);

 private:
  // whether an entity of the kinds `kind` names can stand at the end of `ref` (`declaring`: the end that declares it)
  bool stands(const RefDecl& ref, const std::vector<int>& kind, bool declaring) const;
  std::set<int> related(const std::vector<int>& kind) const;
  std::vector<const RefDecl*> refsOf(const std::string& relation, std::vector<const RefDecl*>& inverted) const;
  /// Every relation word's pairs, each from an instance's refs in the order it writes them.
  void link(int instance);
  void edge(const std::string& word, const std::string& from, const std::string& to);
  static std::vector<std::string> listed(const std::map<std::string, std::vector<std::string>>& by, const std::string& key);
  const Instance* find(const std::string& id) const;

  const Workspace& workspace_;
  const Model& model_;
  std::map<std::string, std::vector<int>> kinds_;  // short name -> kind ids
  std::set<std::string> flags_;
  std::set<std::string> fields_;
  std::map<int, std::vector<int>> declaring_;  // ref id -> the kinds that have it
  std::map<std::string, int> instances_;       // name -> instance
  std::map<std::string, std::set<std::string>> written_;  // field -> the values written
  std::map<std::string, std::vector<std::string>> members_;  // short kind -> its instances, by name
  std::map<std::string, std::map<std::string, std::vector<std::string>>> forward_;   // word -> from -> to, as written
  std::map<std::string, std::map<std::string, std::vector<std::string>>> backward_;  // word -> to -> from
  std::map<std::string, std::string> parent_;                // held -> its holder, the first
  std::map<std::string, std::vector<std::string>> children_;  // holder -> what it holds, as written
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RULEFACTS_HPP
