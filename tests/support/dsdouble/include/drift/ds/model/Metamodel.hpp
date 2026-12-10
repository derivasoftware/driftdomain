// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_METAMODEL_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_METAMODEL_HPP

#include <map>
#include <set>
#include <string>
#include <utility>

#include "drift/core/finding/Finding.hpp"
#include "drift/ds/model/Code.hpp"
#include "drift/ds/model/Kind.hpp"

namespace drift {
namespace ds {
namespace model {

/// A field a kind declares, as ds's Metamodel::fieldOf hands it: here its name alone.
struct FieldSpec {
  std::string name;
};

/// Makes a finding from a code, as ds's Metamodel::finding does through its catalogue, and says which fields a kind
/// declares, as ds's Metamodel::fieldOf does: the fields of the kinds the double has, from ds's tables (driftspec
/// 62456d72, include/drift/ds/model/Metamodel.hpp and the artefact and logic tables).
class Metamodel {
 public:
  drift::core::finding::Finding finding(Code code, std::string message, drift::core::finding::Location location,
                                        std::string subject) const {
    static const std::map<Code, std::string> kNames = {{Code::W_REQ_NO_VERIFICATION, "W-REQ-NO-VERIFICATION"},
                                                       {Code::W_VER_NO_TEST, "W-VER-NO-TEST"},
                                                       {Code::W_PARENT_IGNORED, "W-PARENT-IGNORED"},
                                                       {Code::W_DEFINITION_NO_CASE, "W-DEFINITION-NO-CASE"},
                                                       {Code::W_RULE_NO_CLAIM, "W-RULE-NO-CLAIM"},
                                                       {Code::W_DIAGRAM_DEPTH, "W-DIAGRAM-DEPTH"},
                                                       {Code::W_USECASE_UNREALISED, "W-USECASE-UNREALISED"}};
    return {kNames.at(code), drift::core::finding::SeverityId(0), std::move(message), std::move(location),
            std::move(subject)};
  }

  /// The field `key` declares on `kind`, or nullptr when it declares none.
  const FieldSpec* fieldOf(Kind kind, const std::string& key) const {
    static const std::map<Kind, std::set<std::string>> kDeclared = {
        {Kind::Requirement, {"title", "status", "text", "rationale", "tags", "owner", "parent"}},
        {Kind::Verification,
         {"title", "status", "text", "rationale", "tags", "owner", "method", "tests", "test", "evidence", "level", "precondition",
          "postcondition"}},
        {Kind::Constraint, {"title", "status", "text", "rationale", "tags", "owner", "category", "bok"}},
        {Kind::Definition, {"title", "parameters", "if", "rationale"}}};
    static std::map<std::string, FieldSpec> specs;
    const auto declared = kDeclared.find(kind);
    if (declared == kDeclared.end() || declared->second.count(key) == 0) return nullptr;
    return &specs.emplace(key, FieldSpec{key}).first->second;
  }
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
