#ifndef DRIFTDOMAIN_TESTS_FACTSDOMAIN_HPP
#define DRIFTDOMAIN_TESTS_FACTSDOMAIN_HPP

#include <string>
#include <vector>

#include "drift/dd/Engine.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reported.hpp"

/// A small domain for the facts tests (DS-1044): d's box (static, a text note, a derived size, a contains ref holds and
/// a ref uses), step (dynamic), rule (logic) and chart (view); A holds B and C, C held by B too, A uses B then C, D is of
/// a kind no domain declares, B writes a field box does not declare, E is written twice (its writings add up), and C writes its note null.
class FactsDomain {
 public:
  static std::string ir() {
    return R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
      {"name": "box", "parent": "static",
       "attributes": [{"name": "note", "type": "text", "optional": true},
                      {"name": "size", "type": "int", "optional": true, "source": "derived"}],
       "refs": [{"name": "holds", "target": "box", "min": 0, "max": null, "base": "contains"},
                {"name": "uses", "target": "box", "min": 0, "max": null, "base": "about"}]},
      {"name": "step", "parent": "dynamic"}, {"name": "rule", "parent": "logic"}, {"name": "chart", "parent": "view"}]}]})";
  }
  static std::string instances() {
    return R"({"ir": "dd-ir/0", "instances": [
      {"kind": "d:box", "name": "A", "attributes": {"note": "the top"}, "refs": {"holds": ["B", "C"], "uses": ["B", "C"]},
       "location": {"file": "a.dd", "line": 2}},
      {"kind": "d:box", "name": "B", "attributes": {"colour": "red"}, "refs": {"holds": ["C"]}},
      {"kind": "d:box", "name": "C", "attributes": {"size": 3, "note": null}},
      {"kind": "d:widget", "name": "D"},
      {"kind": "d:box", "name": "E", "attributes": {"note": "first"}},
      {"kind": "d:box", "name": "E", "attributes": {"note": "second"}, "refs": {"uses": ["A"]}}]})";
  }
  /// The engine run over them, and its findings.
  static std::vector<drift::dd::Reported> run(drift::dd::Engine& engine) {
    engine.loadIr(drift::dd::Json::parse(ir()));
    engine.loadInstances(drift::dd::Json::parse(instances()));
    return engine.run();
  }
};

#endif  // DRIFTDOMAIN_TESTS_FACTSDOMAIN_HPP
