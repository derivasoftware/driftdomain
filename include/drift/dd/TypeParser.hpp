#ifndef DRIFTDOMAIN_DD_TYPEPARSER_HPP
#define DRIFTDOMAIN_DD_TYPEPARSER_HPP

#include <string>

#include "drift/dd/FieldType.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"

namespace drift {
namespace dd {

/// An attribute's type as the IR writes it, read against the model: an enum by its name through the trait and the
/// domain, a type family of the domain as its base, a primitive, a quantity, or a list, set or map over primitives.
class TypeParser {
 public:
  explicit TypeParser(const Model& model) : model_(model) {}

  /// LoadError when it is none of those.
  FieldType parse(const Json& written, int trait, int domain) const;

 private:
  FieldType enumeration(const Json& written, int trait, int domain) const;
  /// A type family of the domain read as its base, a few hops at most.
  std::string base(std::string text, int domain) const;
  FieldType collection(FieldType type, int trait, int domain) const;
  FieldType map(FieldType type, int domain) const;
  static std::string trimmed(std::string text);

  const Model& model_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_TYPEPARSER_HPP
