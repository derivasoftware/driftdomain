#ifndef DRIFTDOMAIN_DD_ADDEDATTRIBUTE_HPP
#define DRIFTDOMAIN_DD_ADDEDATTRIBUTE_HPP

#include <string>

namespace drift {
namespace dd {

/// An attribute a layer's extension adds to an entity of another domain, and where it is written (DS-1004).
struct AddedAttribute {
  std::string domain;
  std::string entity;     ///< the entity extended, its name in `domain`
  std::string attribute;
  std::string place;      ///< file:line:column of the attribute's name
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_ADDEDATTRIBUTE_HPP
