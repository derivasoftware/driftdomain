// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_MODEL_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_MODEL_HPP

#include <map>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "drift/ds/model/Entity.hpp"
#include "drift/ds/model/Index.hpp"
#include "drift/ds/model/Relation.hpp"

namespace drift {
namespace ds {
namespace model {

/// The entities by identity and the relations, as the generated checks reach them.
class Model {
 public:
  void declare(Entity entity) {
    const std::string id = entity.id;
    entities_.emplace(id, std::move(entity));
  }
  void relate(Relation relation) { relations_.push_back(std::move(relation)); }

  const std::map<std::string, Entity>& entities() const { return entities_; }
  /// The entity of `id`, or none, as ds's Model::find (DS-1049).
  const Entity* find(std::string_view id) const {
    const auto found = entities_.find(std::string(id));
    return found == entities_.end() ? nullptr : &found->second;
  }
  Index index() const { return Index(relations_); }

 private:
  std::map<std::string, Entity> entities_;
  std::vector<Relation> relations_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
