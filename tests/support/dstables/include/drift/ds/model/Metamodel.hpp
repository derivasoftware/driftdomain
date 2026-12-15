// A double of ds's include/drift/ds/model/Metamodel.hpp at driftspec 62456d72 (ds 0.3.44): its FieldType, FieldSource,
// FieldSpec and KindSpec, kept to ds's names and member order, and the builders the generated tables call, as ds declares
// them; build() calls every module's append, so the five generated files link into one program (w2:pC on !42).
// DS-1189: a field's identity and a kind's top, as ds declares them, and appendKinds, ds's whole table in one file.
#ifndef DRIFTDOMAIN_DSTABLES_MODEL_METAMODEL_HPP
#define DRIFTDOMAIN_DSTABLES_MODEL_METAMODEL_HPP

#include <string>
#include <utility>
#include <vector>

#include "drift/ds/model/Kind.hpp"

namespace drift {
namespace ds {
namespace model {

enum class FieldType { Text, Name, Names, Type, Params, Number, Status, Patterns, Records };

enum class FieldSource { Written, Syntax, Derived };

struct FieldSpec {
  std::string name;
  FieldType type = FieldType::Text;
  FieldSource source = FieldSource::Written;
  std::string meaning;
  std::vector<std::string> values = {};
  bool identity = false;
};

struct KindSpec {
  Kind kind = Kind::Package;
  std::string meaning;
  std::vector<FieldSpec> fields;
  std::vector<std::string> flags;
  std::vector<Kind> parents;
  bool top = false;
};

class Metamodel {
 public:
  /// Every kind, each module's appended in turn (defined by the test that links them).
  static std::vector<KindSpec> build();

 private:
  static FieldSpec writtenField(const std::string& name, FieldType type, const std::string& meaning) {
    return {name, type, FieldSource::Written, meaning};
  }
  static FieldSpec syntax(const std::string& name, FieldType type, const std::string& meaning) {
    return {name, type, FieldSource::Syntax, meaning};
  }
  static FieldSpec derived(const std::string& name, FieldType type, const std::string& meaning) {
    return {name, type, FieldSource::Derived, meaning};
  }
  static FieldSpec closed(const std::string& name, FieldType type, const std::string& meaning, std::vector<std::string> values) {
    return {name, type, FieldSource::Written, meaning, std::move(values)};
  }
  static FieldSpec holdingIdentity(FieldSpec field) {
    field.identity = true;
    return field;
  }
  static std::vector<FieldSpec> plus(std::vector<FieldSpec> base, const std::vector<FieldSpec>& more) {
    base.insert(base.end(), more.begin(), more.end());
    return base;
  }
  static std::vector<FieldSpec> artefact();
  static void appendArtefacts(std::vector<KindSpec>& k);
  static void appendStructure(std::vector<KindSpec>& k);
  static void appendBehaviour(std::vector<KindSpec>& k);
  static void appendLogic(std::vector<KindSpec>& k);
  static void appendViews(std::vector<KindSpec>& k);
  static void appendKinds(std::vector<KindSpec>& k);
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
