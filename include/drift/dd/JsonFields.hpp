#ifndef DRIFTDOMAIN_DD_JSONFIELDS_HPP
#define DRIFTDOMAIN_DD_JSONFIELDS_HPP

#include <string>

#include "drift/core/finding/Location.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// The fields of an IR object as the contract wants them, each refused with a LoadError that says where.
class JsonFields {
 public:
  static const Json& member(const Json& object, const char* key, const std::string& where);
  static std::string text(const Json& object, const char* key, const std::string& where);
  static const Json& array(const Json& object, const char* key, const std::string& where);
  /// An array that may be left out: empty when it is.
  static const Json& optionalArray(const Json& object, const char* key, const std::string& where);
  /// A severity is a name the domain gives: lower-case letters and dashes (error, warning, note, coverage...).
  static bool isSeverity(const std::string& name);
  /// Where a declaration is written (DS-1328); no file when the document does not say.
  static drift::core::finding::Location location(const Json& declared);
  static bool isPrimitive(const std::string& name);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_JSONFIELDS_HPP
