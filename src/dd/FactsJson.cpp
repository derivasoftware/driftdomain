#include "drift/dd/FactsJson.hpp"

#include <string>

namespace drift {
namespace dd {

using drift::core::facts::Containment;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;

const char* FactsJson::perspectiveName(Perspective p) {
  switch (p) {
    case Perspective::Dynamic:
      return "dynamic";
    case Perspective::Logic:
      return "logic";
    case Perspective::View:
      return "view";
    case Perspective::Static:
      break;
  }
  return "static";
}

const char* FactsJson::className(FieldClass c) {
  switch (c) {
    case FieldClass::Prose:
      return "prose";
    case FieldClass::Cosmetic:
      return "cosmetic";
    case FieldClass::Derived:
      return "derived";
    case FieldClass::Restated:  // another field told again item by item (DS-1206)
      return "restated";
    case FieldClass::Semantic:
      break;
  }
  return "semantic";
}

std::string FactsJson::str(std::string_view s) { return std::string(s); }

Json FactsJson::of(const FactBase& facts, const std::map<std::string, std::string>& lineage) {
  Json out = Json::object();
  const auto& frame = facts.frame();
  out["frame"] = {{"tool", frame.tool}, {"engine", frame.engine}, {"revision", frame.revision}, {"roots", frame.roots}};
  Json kinds = Json::array();
  for (std::uint32_t k = 0; k < facts.kinds(); ++k)
    kinds.push_back({{"name", str(facts.kindName(k))},
                     {"perspective", perspectiveName(facts.perspectiveOf(k))},
                     {"children", facts.childrenOf(k) == Containment::Ordered ? "ordered" : "keyed"}});
  out["kinds"] = kinds;
  Json relationKinds = Json::array();
  for (std::uint32_t r = 0; r < facts.relationKinds(); ++r)
    relationKinds.push_back({{"name", str(facts.relationKindName(r))}, {"derived", facts.derived(r)}});
  out["relation_kinds"] = relationKinds;
  Json fields = Json::array();
  for (std::uint32_t f = 0; f < facts.fields(); ++f)
    fields.push_back({{"kind", str(facts.kindName(facts.fieldKindOf(f)))},
                      {"name", str(facts.fieldName(f))},
                      {"class", className(facts.classOf(f))}});
  out["fields"] = fields;
  Json entities = Json::array();
  for (std::uint32_t e = 0; e < facts.entities(); ++e) {
    Json values = Json::object();
    for (const auto& [field, text] : facts.values(e)) values[str(facts.fieldName(field))] = str(text);
    Json one = {{"key", str(facts.key(e))},
                {"kind", str(facts.kindName(facts.kindOf(e)))},
                {"parent", str(facts.parentKey(e))},
                {"values", values}};
    const auto base = lineage.find(str(facts.key(e)));
    if (base != lineage.end()) one["lineage"] = base->second;
    entities.push_back(std::move(one));
  }
  out["entities"] = entities;
  Json relations = Json::array();
  for (std::uint32_t r = 0; r < facts.relations(); ++r)
    relations.push_back({{"kind", str(facts.relationKindName(facts.relationKindOf(r)))},
                         {"from", str(facts.from(r))},
                         {"to", str(facts.to(r))},
                         {"qualifier", str(facts.qualifier(r))}});
  out["relations"] = relations;
  Json findings = Json::array();
  for (std::uint32_t f = 0; f < facts.findings(); ++f) {
    Json bound = Json::array();
    for (const std::string_view key : facts.boundKeys(f)) bound.push_back(str(key));
    findings.push_back({{"code", str(facts.code(f))},
                        {"severity", str(facts.severity(f))},
                        {"subject", str(facts.subject(f))},
                        {"bound", bound},
                        {"message", str(facts.message(f))},
                        {"place", str(facts.place(f))}});
  }
  out["findings"] = findings;
  return out;
}

}  // namespace dd
}  // namespace drift
