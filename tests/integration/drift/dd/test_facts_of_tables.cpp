// What dd's rules read is what its fact base holds (DS-1044, delta step 10): over the driftspec domain with the shop
// case ds exported (tests/fixtures/engine/driftspec/ds), the instance fixtures' project and the revisions case, every
// kind, ref, attribute, instance, parent, value, ref target and finding of the run is in the FactBase FactsOf fills, in
// the order written, and the base holds nothing else; a name that revises a base names it.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/facts/FactBase.hpp"
#include "drift/dd/Engine.hpp"
#include "drift/dd/FactsOf.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"
#include "drift/dd/RuleTables.hpp"
#include "drift/dd/store/rules/TableValues.hpp"

namespace fs = std::filesystem;
using drift::core::facts::FactBase;
using drift::dd::Engine;
using drift::dd::FactsOf;
using drift::dd::Json;

class TestFactsOfTables : public ::testing::Test {
 public:
  static Json json(const fs::path& path) {
    std::ifstream in(path);
    return Json::parse(in);
  }

  /// The engine run over a domain (.dd folder or IR) and an instance document.
  static void load(Engine& engine, const fs::path& domain, const fs::path& instances) {
    engine.loadIr(fs::is_directory(domain) ? drift::dd::Reader::document(drift::dd::Reader::files({domain.string()})) : json(domain));
    engine.loadInstances(json(instances));
  }

  /// Every fact of the run is in the base, and the base holds no other: kinds and their fields, the refs, the
  /// instances with their parents and values, the targets of each ref in the order written, and the findings.
  static void expectTheTablesFacts(const Engine& engine, const std::vector<drift::dd::Reported>& found, const FactBase& facts) {
    const drift::dd::Model& model = engine.model();
    const drift::dd::Workspace& workspace = engine.workspace();
    const drift::dd::store::rules::Tables tables = drift::dd::RuleTables::of(workspace);

    std::set<std::string> kinds;
    for (std::size_t k = 0; k < tables.kinds.size(); ++k) {
      const std::string& name = model.kind(static_cast<int>(k)).qualified;
      kinds.insert(name);
      ASSERT_NE(facts.kindNamed(name), FactBase::none()) << name;
      EXPECT_EQ(facts.perspectiveOf(facts.kindNamed(name)), FactsOf::perspective(model.kind(static_cast<int>(k)).base)) << name;
      for (const auto& field : tables.kinds[k].attributes) EXPECT_NE(facts.fieldNamed(name, field.name), FactBase::none()) << name << "." << field.name;
    }
    std::set<std::string> written;  // every ref, each a relation kind of the base
    for (const auto& r : tables.refs) written.insert(r.name);
    std::set<std::string> relationKinds;
    for (std::uint32_t r = 0; r < facts.relationKinds(); ++r) relationKinds.insert(std::string(facts.relationKindName(r)));
    EXPECT_EQ(relationKinds, written);

    std::map<std::pair<std::string, std::string>, std::vector<std::string>> targets;  // (key, ref) -> targets in order
    std::size_t entities = 0;
    std::size_t relations = 0;
    for (std::size_t i = 0; i < tables.instances.size(); ++i) {
      const auto& t = tables.instances[i];
      const drift::dd::Instance& in = workspace.instance(static_cast<int>(i));
      const std::uint32_t e = facts.entityOf(in.qualified);
      ASSERT_NE(e, FactBase::none()) << in.qualified;
      for (const auto& written : t.refs) {  // a ref's targets, in the order written; what it contains, as children
        const drift::dd::RefDecl* r = model.refOf(t.kind, written.first);
        std::vector<std::string> to;
        for (const int target : written.second) to.push_back(workspace.instance(target).qualified);
        if (r->base == "contains") {  // its children; a child another holds first stays a relation of the ref
          std::vector<std::string> held;
          for (const std::string& child : to)
            if (facts.parentKey(facts.entityOf(child)) != in.qualified) held.push_back(child);
          to = held;
        }
        std::vector<std::string>& all = targets[{in.qualified, written.first}];  // a name written twice: both writings
        all.insert(all.end(), to.begin(), to.end());
        relations += to.size();
      }
      if (workspace.idOf(in.qualified) != static_cast<int>(i)) continue;  // a name written twice: its first is the entity
      ++entities;
      const std::string kind = t.kind >= 0 ? model.kind(t.kind).qualified : in.kindText;
      EXPECT_EQ(facts.kindName(facts.kindOf(e)), kind) << in.qualified;
      const int holder = workspace.containerOf(static_cast<int>(i));
      EXPECT_EQ(facts.parentKey(e), holder >= 0 ? workspace.instance(holder).qualified : std::string()) << in.qualified;
      std::map<std::string, std::string> values;
      for (const auto& [field, text] : facts.values(e)) values.emplace(std::string(facts.fieldName(field)), std::string(text));
      std::map<std::string, std::string> expected;
      std::size_t written = 0;  // a value written null is none
      for (const auto& [field, value] : t.attributes) written += value.text == "null" && !value.quoted ? 0 : 1;
      for (const auto& [field, value] : in.attributes.items())
        if (!value.is_null()) expected.emplace(field, FactsOf::text(value));
      EXPECT_EQ(values, expected) << in.qualified;
      EXPECT_EQ(values.size(), written) << in.qualified;
    }
    for (const auto& [at, to] : targets) {
      std::vector<std::string> got;
      for (const std::uint32_t row : facts.outgoing(facts.relationKindNamed(at.second), at.first)) got.push_back(std::string(facts.to(row)));
      EXPECT_EQ(got, to) << at.first << " " << at.second;
    }
    EXPECT_EQ(facts.entities(), entities);
    EXPECT_EQ(facts.relations(), relations);

    ASSERT_EQ(facts.findings(), found.size());
    for (std::size_t f = 0; f < found.size(); ++f) {
      const auto& finding = found[f].finding;
      const std::uint32_t row = static_cast<std::uint32_t>(f);
      EXPECT_EQ(facts.code(row), finding.code);
      EXPECT_EQ(facts.severity(row), engine.severityName(found[f]));
      EXPECT_EQ(facts.subject(row), finding.subject);
      EXPECT_EQ(facts.message(row), finding.message);
      if (!finding.subject.empty()) {  // its subject, then what else its check bound (DS-1083)
        std::vector<std::string_view> bound{finding.subject};
        for (const std::string& key : found[f].bound) bound.push_back(key);
        EXPECT_EQ(facts.boundKeys(row), bound);
      }
    }
  }
};

TEST_F(TestFactsOfTables, HoldsWhatTheRulesReadOverTheDriftspecDomainAndTheShopCase) {
  Engine engine;
  load(engine, fs::path(DD_ENGINE_FIXTURES).parent_path().parent_path().parent_path() / "domains" / "driftspec",
       fs::path(DD_ENGINE_FIXTURES) / "driftspec" / "ds" / "shop.instances.json");
  const auto found = engine.run();
  const FactBase facts = FactsOf::of(engine, found, "r1");
  expectTheTablesFacts(engine, found, facts);
  EXPECT_EQ(facts.frame().tool, "driftdomain");
  EXPECT_EQ(facts.frame().revision, "r1");
  EXPECT_EQ(facts.frame().roots, std::vector<std::string>{"driftspec"});
  EXPECT_GT(facts.entities(), 0u);
  EXPECT_GT(facts.relations(), 0u);
  EXPECT_GT(facts.findings(), 0u);
}

TEST_F(TestFactsOfTables, HoldsWhatTheRulesReadOverTheInstanceFixturesProject) {
  Engine engine;
  load(engine, fs::path(DD_INSTANCE_FIXTURES) / "domain", fs::path(DD_INSTANCE_FIXTURES) / "project.instances.json");
  const auto found = engine.run();
  expectTheTablesFacts(engine, found, FactsOf::of(engine, found, ""));
}

TEST_F(TestFactsOfTables, NamesTheBaseEachRevisionRevises) {
  Engine engine;
  load(engine, fs::path(DD_ENGINE_FIXTURES) / "revisions.ir.json", fs::path(DD_ENGINE_FIXTURES) / "revisions.instances.json");
  const auto found = engine.run();
  expectTheTablesFacts(engine, found, FactsOf::of(engine, found, ""));
  const auto lineage = FactsOf::lineage(engine);
  ASSERT_EQ(lineage.count("spec:REQ-00002-1"), 1u);
  EXPECT_EQ(lineage.at("spec:REQ-00002-1"), "spec:REQ-00002");
  EXPECT_EQ(lineage.at("spec:THEME-00001-2"), "spec:THEME-00001");
}
