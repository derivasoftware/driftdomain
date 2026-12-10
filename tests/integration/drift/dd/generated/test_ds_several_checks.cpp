// The checks the ds generator writes for a code of several checks, and for a field a kind does not declare (DS-1028),
// say what ds reports: W-PARENT-IGNORED (a requirement's parent:, and a verification's or a constraint's undeclared one)
// and W-DEFINITION-NO-CASE (no if, or an empty one), generated at build time from domains/driftspec and compiled
// against a double of ds's model (tests/support/dsdouble). They run on the conformance case's workspace
// (tests/fixtures/engine/driftspec/ds: shop.instances.json, named by shop.names.json as ds names it) and give, word for
// word and at the same line, the findings of these codes ds 0.3.44 recorded in shop.ds.json.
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

namespace fs = std::filesystem;
namespace model = drift::ds::model;
using drift::ds::check::Context;
using Json = nlohmann::json;
using Seen = std::set<std::tuple<std::string, std::string, std::string, int>>;  // code, subject, message, line

class TestDsSeveralChecks : public ::testing::Test {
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

  /// The workspace's entities of the kinds the double has, each by ds's id, with its fields and its line.
  static model::Model workspace() {
    static const std::map<std::string, model::Kind> kKinds = {
        {"driftspec:artefacts.requirement", model::Kind::Requirement},
        {"driftspec:artefacts.verification", model::Kind::Verification},
        {"driftspec:artefacts.constraint", model::Kind::Constraint},
        {"driftspec:logic.definition", model::Kind::Definition}};
    std::map<std::string, std::string> idOf;
    const Json names = read("shop.names.json");
    for (const auto& [id, name] : names.items()) idOf[name.get<std::string>()] = id;
    const Json instances = read("shop.instances.json");
    model::Model m;
    for (const auto& i : instances["instances"]) {
      const auto kind = kKinds.find(i["kind"].get<std::string>());
      if (kind == kKinds.end()) continue;
      model::Entity e{kind->second, idOf.at(i["name"].get<std::string>()), {}, {}, false};
      e.location.line = i["location"]["line"].get<int>();
      std::string text;
      for (const auto& [key, value] : i["attributes"].items())
        if (field(value, text)) e.fields[key] = text;
      m.declare(e);
    }
    return m;
  }
};

TEST_F(TestDsSeveralChecks, TheGeneratedChecksGiveWhatDsGivesWordForWord) {
  const model::Model m = workspace();
  std::vector<drift::core::finding::Finding> found;
  drift::ds::check::ArtefactChecks::run(Context(m), found);
  drift::ds::check::LogicChecks::run(Context(m), found);
  Seen given;
  for (const auto& f : found) given.insert({f.code, f.subject, f.message, static_cast<int>(f.location.line)});
  Seen recorded;
  const Json ds = read("shop.ds.json");
  for (const auto& f : ds["findings"])
    if (f["code"] == "W-PARENT-IGNORED" || f["code"] == "W-DEFINITION-NO-CASE")
      recorded.insert({f["code"], f["subject"], f["message"], f["line"].get<int>()});
  EXPECT_EQ(recorded.size(), 4u);  // REQ-00002-1, VER-00009-1, CST-00001-1, DEF-3
  EXPECT_EQ(given, recorded);
}
