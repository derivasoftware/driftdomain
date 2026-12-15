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

/// Makes a finding from a code, as ds's Metamodel::finding does through its catalogue, says which fields a kind declares,
/// as ds's Metamodel::fieldOf does, and names a kind, as its nameOf does: the kinds the double has, each with the fields
/// ds at DS_VERSION declares for it (its export's metamodel, tests/fixtures/engine/driftspec/ds/shop.export.json; DS-1187).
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
                                                       {Code::W_USECASE_UNREALISED, "W-USECASE-UNREALISED"},
                                                       {Code::W_FIELD_UNKNOWN, "W-FIELD-UNKNOWN"},
                                                       {Code::W_LANGUAGE_UNKNOWN, "W-LANGUAGE-UNKNOWN"},
                                                       {Code::W_WALK_EMPTY, "W-WALK-EMPTY"},
                                                       {Code::E_DATACLASS_ABSTRACT, "E-DATACLASS-ABSTRACT"},
                                                       {Code::E_REFINES_CYCLE, "E-REFINES-CYCLE"},
                                                       {Code::E_INHERITANCE_CYCLE, "E-INHERITANCE-CYCLE"},
                                                       {Code::E_MSG_ARITY, "E-MSG-ARITY"},
                                                       {Code::W_CST_NO_VERIFICATION, "W-CST-NO-VERIFICATION"},
                                                       {Code::W_DIAGRAM_NEIGHBOURS, "W-DIAGRAM-NEIGHBOURS"},
                                                       {Code::W_OPERATION_NO_BEHAVIOUR, "W-OPERATION-NO-BEHAVIOUR"},
                                                       {Code::W_INTERFACE_SIGNATURE, "W-INTERFACE-SIGNATURE"},
                                                       {Code::W_FIELD_VALUE, "W-FIELD-VALUE"}};
    return {kNames.at(code), drift::core::finding::SeverityId(0), std::move(message), std::move(location), std::move(subject)};
  }

  /// The word a message names `kind` by, as ds's Metamodel::nameOf writes it: its keyword (Metamodel::buildNames, DS-1031).
  const std::string& nameOf(Kind kind) const {
    static const std::map<Kind, std::string> kNames = {{Kind::Package, "package"},
                                                       {Kind::Requirement, "requirement"},
                                                       {Kind::Verification, "verification"},
                                                       {Kind::Constraint, "constraint"},
                                                       {Kind::Definition, "definition"},
                                                       {Kind::Rule, "rule"},
                                                       {Kind::Diagram, "diagram"},
                                                       {Kind::UseCase, "usecase"},
                                                       {Kind::Outcome, "outcome"},
                                                       {Kind::View, "view"},
                                                       {Kind::Sequence, "sequence"},
                                                       {Kind::Message, "message"},
                                                       {Kind::Frame, "frame"},
                                                       {Kind::State, "state"},
                                                       {Kind::Step, "step"},
                                                       {Kind::Module, "module"},
                                                       {Kind::Interface, "interface"},
                                                       {Kind::Operation, "operation"},
                                                       {Kind::Class, "class"},
                                                       {Kind::Enum, "enum"},
                                                       {Kind::Function, "function"},
                                                       {Kind::Method, "method"},
                                                       {Kind::Attribute, "attribute"},
                                                       {Kind::Operator, "operator"},
                                                       {Kind::Deployment, "deployment"}};
    return kNames.at(kind);
  }

  /// The field `key` declares on `kind`, or nullptr when it declares none; a name ending in * is a family, matching
  /// suffix of one character or more (local.* takes local.x, not local.), as ds's Metamodel::matches.
  const FieldSpec* fieldOf(Kind kind, const std::string& key) const {
    static const std::map<Kind, std::set<std::string>> kDeclared = {
        {Kind::Requirement, {"title", "status", "text", "rationale", "tags", "owner", "parent", "note"}},
        {Kind::Verification,
         {"title", "status", "text", "rationale", "tags", "owner", "method", "tests", "test", "evidence", "level", "precondition",
          "postcondition", "note"}},
        {Kind::Constraint, {"title", "status", "text", "rationale", "tags", "owner", "category", "bok", "note"}},
        {Kind::UseCase,
         {"title", "status", "text", "rationale", "tags", "owner", "operation", "params", "returns", "escapes", "escape.*", "note"}},
        {Kind::Package, {"title", "owner", "language", "note"}},
        {Kind::Module, {"visibility", "language", "note"}},
        {Kind::Interface, {"kind", "transport", "encoding", "note"}},
        {Kind::Operation, {"params", "returns", "fails", "escapes", "escape.*", "command", "stdout", "stderr", "exit *", "types", "note"}},
        {Kind::Class, {"visibility", "note", "stereotypes", "params", "operators", "bound.*", "bases"}},
        {Kind::Enum, {"visibility", "values", "note"}},
        {Kind::Function, {"params", "returns", "visibility", "note", "fails", "escapes", "escape.*", "template", "types"}},
        {Kind::Method, {"params", "returns", "visibility", "note", "fails", "escapes", "escape.*", "template", "types"}},
        {Kind::Attribute, {"type", "visibility", "default", "types", "note"}},
        {Kind::Operator, {"symbol", "params", "returns", "types", "note"}},
        {Kind::Definition, {"title", "parameters", "if", "rationale", "note"}},
        {Kind::Outcome, {"text", "returns", "fails", "note"}},
        {Kind::View, {"text", "note"}},
        {Kind::Sequence, {"subject", "scenario", "local.*", "types", "note"}},
        {Kind::Message,
         {"from", "to", "op", "args", "argc", "result", "return", "fails", "scenario", "type", "from-type", "result_type", "result_scope",
          "expands", "expands-path", "from-outside", "note"}},
        {Kind::Frame, {"kind", "condition", "failure", "scenario", "story", "over", "story-scenario", "expands", "lanes", "note"}},
        {Kind::State, {"initial", "final", "transitions", "rules", "note"}},
        {Kind::Rule, {"title", "for", "where", "holds", "never", "verified-by", "rationale", "severity", "note"}},
        {Kind::Diagram,
         {"kind", "title", "include", "exclude", "open", "close", "cut", "depth", "unfold", "fold", "show", "hide", "neighbours", "for",
          "where", "note"}},
        {Kind::Step, {"show", "scenario", "focus", "highlight", "at", "text", "note"}},
        {Kind::Deployment, {"kind", "version", "title", "note"}}};  // ds's DS-950
    static std::map<std::string, FieldSpec> specs;
    const auto declared = kDeclared.find(kind);
    if (declared == kDeclared.end()) return nullptr;
    for (const std::string& name : declared->second) {
      const bool family = !name.empty() && name.back() == '*';
      if (family ? key.compare(0, name.size() - 1, name, 0, name.size() - 1) == 0 && key.size() >= name.size() : key == name)
        return &specs.emplace(name, FieldSpec{name}).first->second;
    }
    return nullptr;
  }
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
