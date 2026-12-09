#ifndef DRIFTDOMAIN_TESTS_LOADEDDOMAIN_HPP
#define DRIFTDOMAIN_TESTS_LOADEDDOMAIN_HPP

#include <memory>
#include <set>
#include <string>

#include "drift/dd/Codes.hpp"
#include "drift/dd/Evaluator.hpp"
#include "drift/dd/Findings.hpp"
#include "drift/dd/FreeChecks.hpp"
#include "drift/dd/UnreadDomains.hpp"
#include "drift/dd/InstanceLoader.hpp"
#include "drift/dd/IrLoader.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Model.hpp"
#include "drift/dd/Workspace.hpp"

/// A small domain for a test: d's req entity (a status enum, an optional int n, a list of text tags, a parent ref
/// with its inverse children) and its instances loaded, the free checks run so values and relations are filled.
class LoadedDomain {
 public:
  static std::string ir(const std::string& extra = "") {
    return R"({"ir": "dd-ir/0", "domains": [{"name": "d",
      "enums": [{"name": "status", "values": ["draft", "approved"]}],
      "entities": [{"name": "req", "parent": "static", "name_pattern": "^R",
        "attributes": [{"name": "status", "type": {"enum": "status"}}, {"name": "n", "type": "int", "optional": true},
                       {"name": "tags", "type": "list<text>", "default": []}],
        "refs": [{"name": "parent", "target": "req", "min": 0, "max": 1, "base": "about", "inverse": "children"}]},
        {"name": "sub", "parent": "req"}])" +
           extra + "}]}";
  }
  static std::string instances() {
    return R"({"ir": "dd-ir/0", "instances": [
      {"kind": "d:req", "name": "R1", "attributes": {"status": "approved", "n": 2, "tags": ["a", "b"]}, "refs": {"parent": ["R2"]},
       "location": {"file": "x/y/r1.dd", "line": 3}},
      {"kind": "d:req", "name": "R2", "attributes": {"status": "draft"}},
      {"kind": "d:sub", "name": "R3", "attributes": {"status": "draft"}, "refs": {"parent": ["R2"]}}]})";
  }

  explicit LoadedDomain(const std::string& domain = ir(), const std::string& written = instances()) : workspace(model), unread(model) {
    drift::dd::IrLoader(model).load(drift::dd::Json::parse(domain));
    drift::dd::InstanceLoader(model, workspace).load(drift::dd::Json::parse(written));
    codes = std::make_unique<drift::dd::Codes>(model);
    findings = std::make_unique<drift::dd::Findings>(model, *codes);
    drift::dd::FreeChecks(model, workspace, *findings, unread).run();
  }

  drift::dd::Evaluator evaluator() { return drift::dd::Evaluator(workspace, inProgress); }
  drift::dd::Value eval(const std::string& expr, int self = -1) {
    drift::dd::Evaluator ev = evaluator();
    ev.self = self;
    return ev.eval(drift::dd::Json::parse(expr));
  }
  int id(const std::string& name) const { return workspace.idOf("d:" + name); }

  drift::dd::Model model;
  drift::dd::Workspace workspace;
  drift::dd::UnreadDomains unread;  ///< the domains the instances name and the document does not declare (DS-1004)
  std::unique_ptr<drift::dd::Codes> codes;
  std::unique_ptr<drift::dd::Findings> findings;
  std::set<std::string> inProgress;
};

#endif  // DRIFTDOMAIN_TESTS_LOADEDDOMAIN_HPP
