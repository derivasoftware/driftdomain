// dd scene (DS-1076, the delta roadmap's step 12): a domain as the core's scene document, for the core's viewer.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/core/format/Format.hpp"
#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;

class TestDdScene : public ::testing::Test {
 protected:
  static std::string zoo(const std::string& name) { return (fs::path(DD_ENGINE_FIXTURES).parent_path() / "scene" / name).string(); }
  static std::string driftspec() { return DD_DOMAINS "/driftspec"; }
  static std::string shop() { return DD_ENGINE_FIXTURES "/driftspec/ds/shop.instances.json"; }

  static std::string run(const std::vector<std::string>& args, int expected = 0) {
    std::ostringstream out, err;
    EXPECT_EQ(Commands::run(args, out, err), expected) << err.str();
    return out.str();
  }
  /// Each record of a list the scene writes as columns, as an object by its field's names.
  static std::vector<Json> records(const Json& scene, const std::string& list, const std::string& fields) {
    std::vector<Json> out;
    for (const Json& row : scene.at(list)) {
      Json one = Json::object();
      for (std::size_t i = 0; i < scene.at("fields").at(fields).size(); ++i) one[scene.at("fields").at(fields).at(i).get<std::string>()] = row.at(i);
      out.push_back(one);
    }
    return out;
  }
};

TEST_F(TestDdScene, DrawsTheZooAsItsGoldenScene) {
  const std::string written = run({"scene", "--instances", zoo("zoo.instances.json"), zoo("zoo.dd")});
  std::ifstream golden(zoo("zoo.scene.json"));
  std::stringstream expected;
  expected << golden.rdbuf();
  EXPECT_EQ(Json::parse(written), Json::parse(expected.str()));
}

TEST_F(TestDdScene, PlacesEveryBoxInsideItsParentAndNoTwoSiblingsOnEachOther) {
  const Json scene = Json::parse(run({"scene", driftspec()}));
  const std::vector<Json> nodes = records(scene, "nodes", "node");
  std::map<int, std::vector<int>> kids;
  for (std::size_t i = 0; i < nodes.size(); ++i) {
    const Json& parent = nodes[i].at("parent");
    if (parent.is_null() || parent.get<int>() < 0) continue;
    kids[parent.get<int>()].push_back(static_cast<int>(i));
    const Json& p = nodes[parent.get<int>()].at("full");
    const Json& b = nodes[i].at("full");
    EXPECT_GE(b[0].get<int>(), p[0].get<int>()) << nodes[i].at("id");
    EXPECT_GE(b[1].get<int>(), p[1].get<int>()) << nodes[i].at("id");
    EXPECT_LE(b[0].get<int>() + b[2].get<int>(), p[0].get<int>() + p[2].get<int>()) << nodes[i].at("id");
    EXPECT_LE(b[1].get<int>() + b[3].get<int>(), p[1].get<int>() + p[3].get<int>()) << nodes[i].at("id");
  }
  for (const auto& [parent, under] : kids) {
    for (std::size_t a = 0; a < under.size(); ++a) {
      for (std::size_t b = a + 1; b < under.size(); ++b) {
        const Json& x = nodes[under[a]].at("full");
        const Json& y = nodes[under[b]].at("full");
        const bool apart = x[0].get<int>() + x[2].get<int>() <= y[0].get<int>() || y[0].get<int>() + y[2].get<int>() <= x[0].get<int>() ||
                           x[1].get<int>() + x[3].get<int>() <= y[1].get<int>() || y[1].get<int>() + y[3].get<int>() <= x[1].get<int>();
        EXPECT_TRUE(apart) << nodes[under[a]].at("id") << " on " << nodes[under[b]].at("id");
      }
    }
  }
}

TEST_F(TestDdScene, DrawsEveryKindAndEveryCheckOfDriftspecAndEveryFindingOfACheckAsItsBreach) {
  std::ostringstream ir, ignored;
  ASSERT_EQ(Commands::run({"read", driftspec()}, ir, ignored), 0);
  const Json domain = Json::parse(ir.str()).at("domains").at(0);
  const Json scene = Json::parse(run({"scene", "--instances", shop(), driftspec()}));
  std::size_t units = 0;
  for (const Json& n : records(scene, "nodes", "node")) units += n.at("kind") == "unit";
  EXPECT_EQ(units, domain.at("entities").size() + domain.at("traits").size() + domain.at("enums").size());
  const std::vector<Json> rules = records(scene, "rules", "rule");
  EXPECT_EQ(rules.size(), domain.at("checks").size());
  std::set<std::string> codes;
  std::size_t breaches = 0;
  for (const Json& r : rules) {
    EXPECT_FALSE(r.at("covers").empty()) << r.at("id");
    codes.insert(r.at("name").get<std::string>());
    breaches += r.at("breaches").size();
  }
  std::ostringstream checked;
  Commands::run({"check", driftspec(), shop()}, checked, ignored);
  const Json found = Json::parse(checked.str());
  std::size_t ofACheck = 0;
  for (const char* list : {"findings", "coverage"})
    for (const Json& f : found.value(list, Json::array())) ofACheck += codes.count(f.at("code").get<std::string>());
  EXPECT_GT(ofACheck, 0u);
  EXPECT_EQ(breaches, ofACheck);
}

TEST_F(TestDdScene, WritesThePageOfTheCoresViewerWithTheSceneInside) {
  const std::string page = run({"scene", "-f", "html", "--instances", zoo("zoo.instances.json"), zoo("zoo.dd")});
  const std::string mark = "const PACKED='";
  const std::size_t from = page.find(mark);
  ASSERT_NE(from, std::string::npos);
  const std::size_t start = from + mark.size();
  const std::string packed = page.substr(start, page.find('\'', start) - start);
  EXPECT_EQ(Json::parse(drift::core::format::common::Packing::unpack(packed)),
            Json::parse(run({"scene", "--instances", zoo("zoo.instances.json"), zoo("zoo.dd")})));
  EXPECT_NE(page.find("<title>zoo"), std::string::npos);
}

TEST_F(TestDdScene, RefusesAFormatItDoesNotWriteAndAnOptionWithNoValue) {
  run({"scene", "-f", "svg", zoo("zoo.dd")}, 2);
  std::ostringstream out, err;
  EXPECT_EQ(Commands::run({"scene", zoo("zoo.dd"), "-f"}, out, err), 2);  // never "-f" read as a domain's path
  EXPECT_NE(err.str().find("-f takes a value"), std::string::npos);
  EXPECT_EQ(Commands::run({"scene", zoo("zoo.dd"), "--instances"}, out, err), 2);
}

TEST_F(TestDdScene, OpensThePageFramedOnTheModuleFocusNames) {
  const std::string whole = run({"scene", "-f", "html", zoo("zoo.dd")});
  const std::string framed = run({"scene", "-f", "html", "--focus", "beasts", zoo("zoo.dd")});
  EXPECT_NE(whole.find("const FOCUS=[];"), std::string::npos);
  EXPECT_NE(framed.find("const FOCUS=[\"zoo:beasts\"];"), std::string::npos);
  EXPECT_EQ(framed, run({"scene", "-f", "html", "--focus", "zoo:beasts", zoo("zoo.dd")}));
  std::ostringstream out, err;
  EXPECT_EQ(Commands::run({"scene", "-f", "html", "--focus", "aviary", zoo("zoo.dd")}, out, err), 2);
  EXPECT_NE(err.str().find("--focus aviary names no box of the scene"), std::string::npos);
  run({"scene", "--focus", "beasts", zoo("zoo.dd")}, 2);  // a focus frames a page, never JSON
}
