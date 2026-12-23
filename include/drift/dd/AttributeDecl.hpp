#ifndef DRIFTDOMAIN_DD_ATTRIBUTEDECL_HPP
#define DRIFTDOMAIN_DD_ATTRIBUTEDECL_HPP

#include <string>
#include "drift/core/finding/Location.hpp"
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
  std::string source;  ///< who sets it: syntax or derived (DS-1044); empty: written
  std::string clause;  ///< syntax(<clause>): its text is that clause of a rule or a definition (DS-960); empty: none
  Json fallback;  ///< the default, when it has one
  drift::core::finding::Location location;  ///< where it is written; no file when the document does not say
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_ATTRIBUTEDECL_HPP
