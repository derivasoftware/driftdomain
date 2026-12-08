#ifndef DRIFTDOMAIN_DD_ATTRIBUTEDECL_HPP
#define DRIFTDOMAIN_DD_ATTRIBUTEDECL_HPP

#include <string>
#include "drift/dd/FieldType.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// An attribute an entity or a trait declares.
struct AttributeDecl {
  std::string name;
  FieldType type;
  bool optional = false;
  bool hasDefault = false;
  bool held = false;  ///< an instance that writes none holds its container's, up the containment tree (DS-962)
  Json fallback;  ///< the default, when it has one
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_ATTRIBUTEDECL_HPP
