#ifndef DRIFTDOMAIN_DD_WORKSPACE_HPP
#define DRIFTDOMAIN_DD_WORKSPACE_HPP

#include <string>
#include <unordered_map>
#include <vector>

#include "drift/dd/Instance.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/Relation.hpp"

namespace drift {
namespace dd {

/// The instances loaded onto a model, each by an id in load order, with one relation table per ref and the
/// navigation the checks read: a ref's targets, or the instances whose ref an inverse names.
class Workspace {
 public:
  explicit Workspace(const Model& model) : model_(model) {}

  /// An instance added; the first of a qualified name is the one its name finds.
  int add(Instance instance);
  /// The instance of an id; an id that names none throws std::out_of_range rather than reading past the instances (DS-987).
  Instance& instance(int id) { return instances_.at(static_cast<std::size_t>(id)); }
  const Instance& instance(int id) const { return instances_.at(static_cast<std::size_t>(id)); }
  int count() const { return static_cast<int>(instances_.size()); }
  /// The id of the instance a qualified name names, the first added of that name; -1 when none.
  int idOf(const std::string& qualified) const;
  /// Every instance a qualified name names, in the order added: instances of different kinds may share a name, as a
  /// spec shares its top package's (DS-957). Empty when none.
  const std::vector<int>& idsOf(const std::string& qualified) const;
  /// Every instance's effective values cleared and a relation table made empty for every ref of the model.
  void reset();
  Relation& relation(int ref) { return relations_[static_cast<std::size_t>(ref)]; }
  const Relation& relation(int ref) const { return relations_[static_cast<std::size_t>(ref)]; }
  /// What a ref of the instance reaches, or the instances whose ref the name is the inverse of; sorted, each once.
  std::vector<int> navigate(int instance, const std::string& ref) const;
  /// The instance that holds `instance` through a ref whose base is `contains` (holder to held, as ds's contains),
  /// the first in load order when several do; -1 when none does (DS-962).
  int containerOf(int instance) const;
  /// The instances `instance` holds through any ref whose base is `contains`, sorted, each once (DS-958).
  std::vector<int> members(int instance) const;
  /// What `instance` reaches by a ref it declares, in the order it was written, each once at its first place: the
  /// order ds's Resolver climbs a type's bases in, which navigate's sorted ids lose (DS-958); a ref it does not
  /// declare, as navigate.
  std::vector<int> written(int instance, const std::string& ref) const;
  /// An instance as a message names it: by its name in its own domain, else qualified.
  std::string display(int instance, int domain) const;
  const Model& model() const { return model_; }

 private:
  void inverse(int instance, const std::string& name, std::vector<int>& out) const;

  const Model& model_;
  std::vector<Instance> instances_;
  std::unordered_map<std::string, std::vector<int>> ids_;
  std::vector<int> none_;  ///< what idsOf gives for a name no instance has
  std::vector<Relation> relations_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_WORKSPACE_HPP
