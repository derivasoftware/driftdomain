#ifndef DRIFTDOMAIN_DD_FACTSJSON_HPP
#define DRIFTDOMAIN_DD_FACTSJSON_HPP

#include <map>
#include <string>
#include <string_view>

#include "drift/core/facts/FactBase.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// A fact base as `dd facts` writes it (DS-1044): its frame; the kinds with their perspective and children's shape; the
/// relation kinds with their derived mark; the fields by kind with their class; the entities in the order written,
/// each with its kind, its parent's key, its values and, when its name revises a base, that base; the relations and
/// the findings in the order written. Every word is the tool's, as the base holds it.
class FactsJson {
 public:
  static Json of(const drift::core::facts::FactBase& facts, const std::map<std::string, std::string>& lineage);

 private:
  static const char* perspectiveName(drift::core::facts::Perspective perspective);
  static const char* className(drift::core::facts::FieldClass fieldClass);
  static std::string str(std::string_view text);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_FACTSJSON_HPP
