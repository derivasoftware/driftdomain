// The checks the ds generator writes say what ds reports. Generated at build time from domains/driftspec and compiled
// against a double of ds's model (tests/support/dsdouble), they run on the conformance case's workspace
// (tests/fixtures/engine/driftspec/ds: shop.instances.json, named by shop.names.json as ds names it) and give, word for
// word and at the same line, the findings of their codes ds 0.3.44 recorded in shop.ds.json:
// - a code of several checks, and a field a kind does not declare (DS-1028): W-PARENT-IGNORED (a requirement's parent:,
//   and a verification's or a constraint's undeclared one) and W-DEFINITION-NO-CASE (no if, or an empty one);
// - the text forms (DS-1029): W-RULE-NO-CLAIM (if, count, split, > over numbers) and W-DIAGRAM-DEPTH (matches);
// - any over a closure (DS-1030): W-USECASE-UNREALISED (realised, or a use case specialising it at any depth is).
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include <nlohmann/json.hpp>

#include "drift/ds/check/ArtefactChecks.hpp"
#include "drift/ds/check/LogicChecks.hpp"
#include "drift/ds/check/ViewChecks.hpp"

namespace fs = std::filesystem;
namespace model = drift::ds::model;
using drift::ds::check::Context;
using Json = nlohmann::json;
using Seen = std::set<std::tuple<std::string, std::string, std::string, int>>;  // code, subject, message, line

class TestDsGeneratedChecks : public ::testing::Test {
 public:
  static Json read(const std::string& name) { return Json::parse(std::ifstream(fs::path(DS_CASE) / name)); }

  /// A field as ds holds it: text as written, a list joined as ds writes it, a number as text; a flag is no field.
  static bool field(const Json& value, std::string& out) {
    if (value.is_boolean()) return false;
    if (value.is_string()) {
      out = value.get<std::string>();
    } else if (value.is_array()) {
      out.clear();
      for (const auto& item : value) out += (out.empty() ? "" : ", ") + item.get<std::string>();
    } else {
      out = value.dump();
    }
    return true;
  }

  /// The workspace's entities of the kinds the double has, each by ds's id, with its fields and its line; every
  /// instance's refs as ds's relations of that name, from it to each it names (DS-1030).
  static model::Model workspace() {
    static const std::map<std::string, model::Kind> kKinds = {
        {"driftspec:artefacts.requirement", model::Kind::Requirement},
        {"driftspec:artefacts.verification", model::Kind::Verification},
        {"driftspec:artefacts.constraint", model::Kind::Constraint},
        {"driftspec:logic.definition", model::Kind::Definition},
        {"driftspec:logic.rule", model::Kind::Rule},
        {"driftspec:views.diagram", model::Kind::Diagram},
        {"driftspec:artefacts.usecase", model::Kind::UseCase}};
    std::map<std::string, std::string> idOf;
    const Json names = read("shop.names.json");
    for (const auto& [id, name] : names.items()) idOf[name.get<std::string>()] = id;
    const Json instances = read("shop.instances.json");
    model::Model m;
    for (const auto& i : instances["instances"]) {
      const auto kind = kKinds.find(i["kind"].get<std::string>());
      if (kind == kKinds.end()) continue;
      model::Entity e{kind->second, idOf.at(i["name"].get<std::string>()), {}, {}, false, i["name"].get<std::string>()};
      e.location.line = i["location"]["line"].get<int>();
      std::string text;
      for (const auto& [key, value] : i["attributes"].items())
        if (field(value, text)) e.fields[key] = text;
      m.declare(e);
    }
    for (const auto& i : instances["instances"]) {
      const std::string from = idOf.at(i["name"].get<std::string>());
      for (const auto& [ref, names] : i["refs"].items())
        for (const auto& name : names) m.relate({ref, from, idOf.at(name.get<std::string>())});
    }
    return m;
  }

  /// What the generated checks give on the workspace, of the codes asked.
  static Seen given(const std::set<std::string>& codes) {
    const model::Model m = workspace();
    std::vector<drift::core::finding::Finding> found;
    drift::ds::check::ArtefactChecks::run(Context(m), found);
    drift::ds::check::LogicChecks::run(Context(m), found);
    drift::ds::check::ViewChecks::run(Context(m), found);
    Seen out;
    for (const auto& f : found)
      if (codes.count(f.code)) out.insert({f.code, f.subject, f.message, static_cast<int>(f.location.line)});
    return out;
  }

  /// What ds 0.3.44 recorded on the workspace, of the codes asked: its findings and its coverage.
  static Seen recorded(const std::set<std::string>& codes) {
    const Json ds = read("shop.ds.json");
    Seen out;
    for (const char* list : {"findings", "coverage"})
      for (const auto& f : ds[list])
        if (codes.count(f["code"].get<std::string>()))
          out.insert({f["code"], f["subject"], f["message"], f["line"].get<int>()});
    return out;
  }
};

TEST_F(TestDsGeneratedChecks, SeveralChecksOfOneCodeGiveWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-PARENT-IGNORED", "W-DEFINITION-NO-CASE"};
  EXPECT_EQ(recorded(codes).size(), 4u);  // REQ-00002-1, VER-00009-1, CST-00001-1, DEF-3
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, TheTextFormsGiveWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-RULE-NO-CLAIM", "W-DIAGRAM-DEPTH"};
  EXPECT_EQ(recorded(codes).size(), 5u);  // RULE-1, RULE-3, RULE-4; deep, back
  EXPECT_EQ(given(codes), recorded(codes));
}



TEST_F(TestDsGeneratedChecks, AnyOverAClosureGivesWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-USECASE-UNREALISED"};
  EXPECT_EQ(recorded(codes).size(), 5u);
  EXPECT_EQ(given(codes), recorded(codes));
}
