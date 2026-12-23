// dd scene (DS-1076, the delta roadmap's step 12): a domain as the core's scene document, for the core's viewer.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "DdPlacement.hpp"
#include "drift/core/format/Format.hpp"
#include "drift/core/scene/Placer.hpp"
#include "drift/core/scene/StyleSheet.hpp"
#include "drift/core/scene/Vocabulary.hpp"
#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/SceneBuilder.hpp"
#include "drift/dd/SceneLooks.hpp"
#include "drift/dd/SceneWords.hpp"
#include "support/EngineCheck.hpp"
#include "support/Scratch.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;
using drift::dd::SceneBuilder;

class TestDdScene : public ::testing::Test {
 protected:
  static std::string zoo(const std::string& name) { return (fs::path(DD_ENGINE_FIXTURES).parent_path() / "scene" / name).string(); }
  static std::string driftspec() { return DD_DOMAINS "/driftspec"; }
  static std::string shop() { return DD_ENGINE_FIXTURES "/driftspec/ds/shop.instances.json"; }

  /// The scene of a domain with its instances and what dd check finds in them, as the domain's wheel would say it.
  static std::vector<std::string> checked(const std::string& instances, const std::string& domain, const std::string& name) {
    std::ostringstream found, ignored;
    support::EngineCheck::run({domain, instances}, found, ignored);
    const std::string path = support::Scratch::own().write("dd-scene-" + name + ".findings.json", found.str()).string();
    return {"scene", "--instances", instances, "--findings", path, domain};
  }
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
  // DS-1345: a layer's relations and extensions (DS-1004) drawn across the domains it uses
  static std::string bridge(const std::string& name) { return DD_ENGINE_FIXTURES "/bridge/" + name; }
  /// The scene's nodes by id.
  static std::map<std::string, Json> nodes(const Json& scene) {
    std::map<std::string, Json> out;
    for (const Json& n : records(scene, "nodes", "node")) out[n.at("id").get<std::string>()] = n;
    return out;
  }
  /// The scene's links, their ends named by their nodes' ids.
  static std::vector<Json> links(const Json& scene) {
    const std::vector<Json> all = records(scene, "nodes", "node");
    std::vector<Json> out;
    for (Json l : records(scene, "links", "link")) {
      l["from"] = all.at(l.at("from").get<std::size_t>()).at("id");
      l["to"] = all.at(l.at("to").get<std::size_t>()).at("id");
      out.push_back(l);
    }
    return out;
  }
};

/// dd scene hands the metadomain's looks first among its sources, the tool's, read by driftcore with no problem against
/// the words dd declares, and with nothing to warn of (REQ-01751-2).
TEST_F(TestDdScene, HandsTheMetadomainsLooksFirstReadWithNoProblem) {
  const Json ir = Json::parse(run({"read", zoo("zoo.dd")}));
  const auto doc = SceneBuilder(ir, Json::object()).build({});
  const std::vector<drift::core::scene::StyleSource> looks = drift::dd::SceneLooks::domain();
  ASSERT_EQ(doc.styles.size(), looks.size() + 1);  // then the domain's own box, which no entity of the metadomain is
  for (std::size_t i = 0; i < looks.size(); ++i) {
    EXPECT_EQ(doc.styles[i].layer, drift::core::scene::StyleLayer::Tool);
    EXPECT_EQ(doc.styles[i].text, looks[i].text);
  }
  std::set<std::string> declared;
  for (const auto& k : doc.kinds) declared.insert(k.name);
  for (const auto& t : doc.tags) declared.insert(t.name);
  const drift::core::scene::StyleSheet sheet(doc.styles, declared);
  EXPECT_TRUE(sheet.problems().empty());
  EXPECT_EQ(sheet.rules().size(), 4u);
  std::ostringstream out, err;
  ASSERT_EQ(Commands::run({"scene", zoo("zoo.dd")}, out, err), 0);
  EXPECT_EQ(err.str(), "");
}

/// Each source of dd's tool layer is a drawn block of the metadomain: its file under domains/driftdomain, its line the
/// block's keyword, its rule what dd read keeps of the block (REQ-01751-2).
TEST_F(TestDdScene, EachSourceOfTheToolsLayerIsADrawnBlockOfTheMetadomain) {
  const Json meta = Json::parse(run({"read", DD_METADOMAIN}));
  std::map<std::pair<std::string, int>, std::string> blocks;  // (file, line) -> the entity's word
  for (const Json& d : meta.at("domains"))
    for (const Json& e : d.at("entities"))
      if (e.contains("drawn")) {
        const std::string name = e.at("name").get<std::string>();
        blocks[{"domains/driftdomain/" + e.at("drawn").at("location").at("file").get<std::string>(),
                e.at("drawn").at("location").at("line").get<int>()}] = name.substr(name.rfind('.') + 1);
      }
  const auto looks = drift::dd::SceneLooks::domain();
  ASSERT_EQ(looks.size(), blocks.size());
  for (const auto& s : looks) {
    const auto at = blocks.find({s.file, s.line});
    ASSERT_NE(at, blocks.end()) << s.file << ":" << s.line;
    EXPECT_EQ(s.text.rfind("kind " + at->second + ":", 0), 0u) << s.text;
    std::ifstream file(fs::path(DD_METADOMAIN).parent_path().parent_path() / s.file);
    std::string line;
    for (int i = 0; i < s.line && std::getline(file, line);) ++i;
    EXPECT_NE(line.find("drawn {"), std::string::npos) << s.file << ":" << s.line;
  }
}

/// An entity, a trait and an enum carry the letter, chip and accent their kind's drawn block gives; a domain and a
/// module the core's look of their node kind (REQ-01751-2).
TEST_F(TestDdScene, GivesAnEntityATraitAndAnEnumTheLookOfTheirKind) {
  const Json scene = Json::parse(run({"scene", zoo("zoo.dd")}));
  const Json& sets = scene.at("looks").at("sets");
  const auto look = [&](const std::string& id) {
    std::map<std::string, std::string> out;
    for (const Json& v : sets.at(nodes(scene).at(id).at("look").get<std::size_t>())) out[v.at(0).get<std::string>()] = v.at(1).get<std::string>();
    return out;
  };
  const std::map<std::string, std::vector<std::string>> want = {{"zoo:beasts.cat", {"E", "ENT", "hue-1"}},
                                                                {"zoo:beasts.named", {"T", "TRT", "hue-2"}},
                                                                {"zoo:beasts.diet", {"E", "ENM", "hue-4"}}};
  for (const auto& [id, l] : want) {
    auto got = look(id);
    EXPECT_EQ(got["letter"], l[0]) << id;
    EXPECT_EQ(got["chip"], l[1]) << id;
    EXPECT_EQ(got["accent"], l[2]) << id;
  }
  EXPECT_EQ(look("zoo")["chip"], "DOM");
  EXPECT_EQ(look("zoo")["letter"], "D");
  EXPECT_EQ(look("zoo:beasts")["chip"], "MOD");
}

TEST_F(TestDdScene, DrawsTheZooAsItsGoldenScene) {
  const std::string written = run(checked(zoo("zoo.instances.json"), zoo("zoo.dd"), "zoo"));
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
  const Json scene = Json::parse(run(checked(shop(), driftspec(), "shop")));
  std::size_t units = 0;
  for (const Json& n : records(scene, "nodes", "node")) units += n.at("kind") == "unit";
  EXPECT_EQ(units, domain.at("entities").size() + domain.at("traits").size() + domain.at("enums").size());
  const std::vector<Json> rules = records(scene, "rules", "rule");
  const auto diagnostics = std::count_if(rules.begin(), rules.end(), [](const Json& r) { return r.at("kind") == "diagnostic"; });
  std::set<std::string> cased;
  for (const Json& check : domain.at("checks")) cased.insert(check.at("code").get<std::string>());
  std::size_t told = 0;  // the codes with no case, which are diagnostics too (REQ-01828-1)
  for (const Json& code : domain.at("codes")) told += 1 - cased.count(code.at("code").get<std::string>());
  EXPECT_GT(told, 0u);
  EXPECT_EQ(static_cast<std::size_t>(diagnostics), domain.at("checks").size() + told);
  std::set<std::string> codes;
  std::size_t breaches = 0;
  for (const Json& r : rules) {
    EXPECT_EQ(r.at("covers").empty(), !r.at("state").get<std::string>().empty()) << r.at("id");  // no case, no kind it is for
    EXPECT_TRUE(r.at("decided")) << r.at("id");
    if (r.at("kind") == "rule") continue;  // of the design: what breaks it is no finding of the data
    codes.insert(r.at("name").get<std::string>());
    breaches += r.at("breaches").size();
  }
  std::ostringstream said;
  support::EngineCheck::run({driftspec(), shop()}, said, ignored);
  const Json found = Json::parse(said.str());
  std::size_t ofACheck = 0;
  for (const char* list : {"findings", "coverage"})
    for (const Json& f : found.value(list, Json::array())) ofACheck += codes.count(f.at("code").get<std::string>());
  EXPECT_GT(ofACheck, 0u);
  EXPECT_EQ(breaches, ofACheck);
}

/// The rules dd check decides are in the scene with their state, the metadomain's on the concepts they speak of; and a
/// diagnostic nobody ran is not decided, instances or not (REQ-01790-1).
TEST_F(TestDdScene, GivesEachRuleTheStateDdCheckGivesItAndADiagnosticNobodyRanNone) {
  const std::string warned = (fs::path(DD_ENGINE_FIXTURES).parent_path() / "concepts" / "warned").string();
  const Json scene = Json::parse(run({"scene", warned}));
  std::map<std::string, std::vector<std::string>> broken;
  std::map<std::string, std::size_t> on;
  for (const Json& r : records(scene, "rules", "rule")) {
    const std::string name = r.at("name").get<std::string>();
    EXPECT_EQ(r.at("decided"), r.at("kind") == "rule") << name;
    on[name] = r.at("applies").size();
    for (const Json& b : r.at("breaches")) broken[name].push_back(scene.at("nodes").at(b.at(0).get<std::size_t>()).at(0).get<std::string>());
  }
  using Boxes = std::vector<std::string>;
  EXPECT_EQ(broken, (std::map<std::string, Boxes>{{"concept-has-a-meaning", {"warned:mute"}},
                                                  {"concept-stands-by-itself", {"warned:customer"}},
                                                  {"concept-is-diagnosed", {"warned:alone"}}}));
  EXPECT_EQ(on["concept-is-diagnosed"], 4u);  // each concept, support being none
  const Json counted = Json::parse(run({"scene", "--instances", zoo("kennel.instances.json"), zoo("kennel.dd")}));
  for (const Json& r : records(counted, "rules", "rule")) EXPECT_EQ(r.at("decided"), r.at("kind") == "rule") << r.at("name");
  std::ostringstream out, err;
  EXPECT_EQ(Commands::run({"scene", "--findings", "x.json", warned}, out, err), 2);
  EXPECT_NE(err.str().find("--findings are of the instances"), std::string::npos);
}

/// A rule a domain writes is on its kinds, with its clauses and what breaks it, whatever the diagnostics (REQ-01790-1).
TEST_F(TestDdScene, GivesARuleTheDomainWritesWithItsClausesAndWhatBreaksIt) {
  const std::string path =
      support::Scratch::own()
          .write("dd-scene-pets.dd",
                 "domain pets {\n  entity dog : static { attribute name: text }\n  entity cat : static { }\n"
                 "  rule kinds-have-attributes {\n    title: Every kind has an attribute\n    for entity e\n    holds e items a\n  }\n}\n")
          .string();
  const Json scene = Json::parse(run({"scene", path}));
  const std::vector<Json> rules = records(scene, "rules", "rule");
  ASSERT_EQ(rules.size(), 1u);
  const Json& rule = rules[0];
  EXPECT_EQ(rule.at("title"), "Every kind has an attribute");
  EXPECT_EQ(rule.at("lines"), Json::parse(R"([["severity", "error"], ["for", "entity e"], ["holds", "e items a"]])"));
  EXPECT_EQ(rule.at("applies").size(), 2u);
  ASSERT_EQ(rule.at("breaches").size(), 1u);
  EXPECT_EQ(scene.at("nodes").at(rule.at("breaches").at(0).at(0).get<std::size_t>()).at(0), "pets:cat");
}

/// The scene carries the page dd declares, and whether the diagnostics were run (REQ-01827-1).
TEST_F(TestDdScene, DeclaresItsPageAndSaysWhetherTheDiagnosticsWereRun) {
  const std::string findings = support::Scratch::own().write("dd-scene-none.json", R"({"findings": []})").string();
  const Json silent = Json::parse(run({"scene", "--instances", zoo("kennel.instances.json"), zoo("kennel.dd")}));
  const Json ran = Json::parse(run({"scene", "--instances", zoo("kennel.instances.json"), "--findings", findings, zoo("kennel.dd")}));
  const Json& view = silent.at("view");
  const auto names = [&](const char* list) {
    std::vector<std::string> out;
    for (const Json& one : view.at(list)) out.push_back(one.at(0).get<std::string>());
    return out;
  };
  using Names = std::vector<std::string>;
  EXPECT_EQ(view.at("tool"), "dd");
  EXPECT_EQ(names("perspectives"), (Names{"structure", "logic"}));
  EXPECT_EQ(names("panels"), (Names{"diagnostics", "rules", "findings", "conversation"}));
  EXPECT_EQ(names("card"), (Names{"contents", "relations", "diagnostics", "rules"}));
  EXPECT_EQ(names("counts"), (Names{"entities", "diagnostics", "rules"}));
  EXPECT_NE(silent.at("view").at("panels").dump().find("None was run"), std::string::npos);
  EXPECT_EQ(ran.at("view").at("panels").dump().find("None was run"), std::string::npos);
}

/// A diagnostic says what its code means, how severe it is, its logic and its fix; a code with no case is there too, as
/// the tool's to tell (REQ-01828-1).
TEST_F(TestDdScene, GivesEachDiagnosticItsMeaningItsLogicAndItsFixAndACodeWithNoCaseToo) {
  const std::string path =
      support::Scratch::own()
          .write("dd-scene-codes.dd",
                 "domain pets {\n  entity dog : static { attribute name: text }\n"
                 "  diagnostic E-DOG : error \"a dog nobody named\" fix \"name it\" { for dog d holds d.name matches \".+\" message \"{d} has no name\" }\n"
                 "  diagnostic W-DOG : warning \"a dog whose papers were not printed\" fix \"print them\"\n}\n")
          .string();
  const Json scene = Json::parse(run({"scene", path}));
  std::map<std::string, Json> by;
  for (const Json& r : records(scene, "rules", "rule")) by[r.at("name").get<std::string>()] = r;
  EXPECT_EQ(by.at("E-DOG").at("title"), "a dog nobody named");
  EXPECT_EQ(by.at("E-DOG").at("lines"),
            Json::parse(R"([["severity", "error"], ["for", "dog d"], ["holds", "d.name matches \".+\""], ["message", "\"{d} has no name\""], ["fix", "\"name it\""]])"));
  EXPECT_EQ(by.at("W-DOG").at("lines"), Json::parse(R"([["severity", "warning"], ["fix", "\"print them\""]])"));
  EXPECT_EQ(by.at("W-DOG").at("state"), "the tool tells it");
  EXPECT_EQ(by.at("E-DOG").at("state"), "");
}

/// The instances beside a domain are written as the document its wheel loads (REQ-01791-1).
TEST_F(TestDdScene, WritesInstancesAsTheDocumentAWheelLoads) {
  const Json written = Json::parse(run({"read", "--instances", zoo("kennel.instances.json"), zoo("kennel.dd")}));
  std::ifstream given(zoo("kennel.instances.json"));
  EXPECT_EQ(written, Json::parse(given));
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

TEST_F(TestDdScene, DrawsEachRelationOfALayerAsARowLinkedToTheEntityItReachesInTheOtherDomain) {
  const Json scene = Json::parse(run({"scene", driftspec(), bridge("cinema"), bridge("kiosk")}));
  const std::map<std::string, Json> drawn = nodes(scene);
  const std::vector<Json> joined = links(scene);
  const std::vector<std::vector<std::string>> expected = {{"cinema:screen", "needs", "driftspec:artefacts.requirement"},
                                                          {"cinema:showing", "tried", "driftspec:artefacts.requirement"},
                                                          {"cinema:kiosk", "runs", "driftspec:structure.class"}};
  for (const auto& e : expected) {
    const std::string row = e[0] + "#ref@kiosk-design:" + e[1];
    ASSERT_TRUE(drawn.count(row)) << row;
    const Json& n = drawn.at(row);
    EXPECT_EQ(n.at("kind"), "row");
    EXPECT_EQ(n.at("stereotype"), "ref");
    EXPECT_EQ(drawn.at(e[0]).at("id"), e[0]);
    EXPECT_EQ(n.at("label"), e[1] + " -> " + e[2] + " [0..*] : traces  «layer kiosk-design»");
    std::size_t found = 0;
    for (const Json& l : joined)
      if (l.at("from") == row && l.at("to") == e[2] && l.at("kind") == "refs" && l.at("multiplicity") == "*") ++found;
    EXPECT_EQ(found, 1u) << row;
  }
  std::size_t marked = 0;  // the other layer, which only extends, marks its one attribute's row and no relation
  for (const Json& n : records(scene, "nodes", "node")) marked += n.at("label").get<std::string>().find("«layer kiosk-wishes»") != std::string::npos;
  EXPECT_EQ(marked, 1u);
}

TEST_F(TestDdScene, DrawsEachAttributeALayerAddsAsARowOfTheExtendedEntityMarkedWithItsLayer) {
  const Json scene = Json::parse(run({"scene", driftspec(), bridge("cinema"), bridge("kiosk")}));
  const std::map<std::string, Json> drawn = nodes(scene);
  const std::string row = "driftspec:artefacts.requirement#attr@kiosk-wishes:asked-at";
  ASSERT_TRUE(drawn.count(row));
  EXPECT_EQ(drawn.at(row).at("stereotype"), "attribute");
  EXPECT_EQ(drawn.at(row).at("label"), "asked-at: name?  «layer kiosk-wishes»");
  const std::vector<Json> all = records(scene, "nodes", "node");
  EXPECT_EQ(all.at(drawn.at(row).at("parent").get<std::size_t>()).at("id"), "driftspec:artefacts.requirement");
  // after the requirement's own attributes, before its refs; what it inherits, being a concept, comes after (DS-1377)
  std::vector<std::string> kinds;
  for (const Json& n : all)
    if (n.at("parent") == drawn.at(row).at("parent") && n.at("from") == -1) kinds.push_back(n.at("id") == row ? "layer" : n.at("stereotype").get<std::string>());
  const auto at = std::find(kinds.begin(), kinds.end(), "layer");
  ASSERT_NE(at, kinds.end());
  EXPECT_TRUE(std::all_of(kinds.begin(), at, [](const std::string& k) { return k == "attribute"; }));
  EXPECT_TRUE(std::none_of(at + 1, kinds.end(), [](const std::string& k) { return k == "attribute"; }));
  // a kind derived from the requirement takes the attribute, but only the requirement draws it
  std::size_t rows = 0;
  for (const auto& [id, n] : drawn) rows += id.size() > 9 && id.compare(id.size() - 9, 9, ":asked-at") == 0;
  EXPECT_EQ(rows, 1u);
}

TEST_F(TestDdScene, DrawsNothingOfALayerWhoseEntitiesAreNotInTheScene) {
  const Json alone = Json::parse(run({"scene", driftspec()}));
  const Json scene = Json::parse(run({"scene", driftspec(), bridge("kiosk")}));
  for (const Json& n : records(scene, "nodes", "node")) EXPECT_EQ(n.at("label").get<std::string>().find("«layer kiosk-design»"), std::string::npos) << n.at("id");
  EXPECT_EQ(scene.at("links").size(), alone.at("links").size());
}

// DS-1347, DS-1333's acceptance: dd gives each node its measures and the scene its profile, and the core placing from
// them puts every node of domain-driftspec (281) and of the bridge's three domains and two layers in the box dd's own
// frames give it; no two nodes share an identity, the rows a layer brings included
TEST_F(TestDdScene, GivesTheCoreMeasuresItPlacesEveryNodeInTheBoxDdGivesIt) {
  const std::vector<std::vector<std::string>> cases = {{DD_FIXTURES "/domain-driftspec/input"},
                                                       {driftspec(), bridge("cinema"), bridge("kiosk")}};
  for (const auto& read : cases) {
    std::vector<std::string> args = {"read"};
    args.insert(args.end(), read.begin(), read.end());
    const Json ir = Json::parse(run(args));
    const Json none = Json::object();
    const drift::core::scene::SceneDocument doc = SceneBuilder(ir, none).build({});
    const auto dd = drift::dd::testing::ddBoxes(drift::dd::ScenePlacer(ir, none));  // dd's own boxes (DS-1348)
    if (read.size() == 1) EXPECT_EQ(doc.nodes.size(), 281u);
    std::set<std::string> ids;
    for (const auto& n : doc.nodes) EXPECT_TRUE(ids.insert(n.id).second) << n.id;
    const auto placed = drift::core::scene::Placer(doc, doc.placement).place({});
    double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    for (std::size_t i = 0; i < doc.nodes.size(); ++i) {
      const auto& tool = dd.at(doc.nodes[i].id);
      x0 = i == 0 ? tool.x : std::min(x0, tool.x), y0 = i == 0 ? tool.y : std::min(y0, tool.y);
      x1 = i == 0 ? tool.x + tool.w : std::max(x1, tool.x + tool.w), y1 = i == 0 ? tool.y + tool.h : std::max(y1, tool.y + tool.h);
      const auto& core = placed.boxes[i];
      EXPECT_TRUE(placed.shown[i]) << doc.nodes[i].id;
      EXPECT_NEAR(core.x, tool.x, 1e-6) << doc.nodes[i].id;
      EXPECT_NEAR(core.y, tool.y, 1e-6) << doc.nodes[i].id;
      EXPECT_NEAR(core.w, tool.w, 1e-6) << doc.nodes[i].id;
      EXPECT_NEAR(core.h, tool.h, 1e-6) << doc.nodes[i].id;
    }
    EXPECT_NEAR(placed.world.w, x1 - x0, 1e-6);  // the world dd's boxes filled
    EXPECT_NEAR(placed.world.h, y1 - y0, 1e-6);
  }
}

// DS-1335: every row carries its parts and tags, and driftcore composes its label from them with dd's notation, the
// label dd wrote before: «syntax», «derived» and «layer NAME» as tags written in it.
TEST_F(TestDdScene, ComposesEveryRowsLabelFromItsPartsAsDdWroteIt) {
  const std::vector<std::vector<std::string>> cases = {{DD_FIXTURES "/domain-driftspec/input"},
                                                       {driftspec(), bridge("cinema"), bridge("kiosk")}};
  for (const auto& read : cases) {
    std::vector<std::string> args = {"read"};
    args.insert(args.end(), read.begin(), read.end());
    const Json ir = Json::parse(run(args));
    const drift::core::scene::SceneDocument doc = SceneBuilder(ir, Json::object()).build({});
    const drift::core::scene::Vocabulary words(doc);
    std::map<std::string, const drift::core::scene::Node*> by;
    for (const auto& n : doc.nodes) {
      by[n.id] = &n;
      if (n.kind != "row") continue;
      ASSERT_TRUE(n.member.has_value()) << n.id;
      EXPECT_EQ(words.label(n), n.label) << n.id;
    }
    EXPECT_TRUE(doc.categories.empty());
    if (read.size() > 1) continue;
    EXPECT_EQ(by.at("driftspec:artefacts.usecase#attr:operation")->label, "operation: name?  «syntax»");
    EXPECT_EQ(by.at("driftspec:artefacts.usecase#attr:escapes")->label, "escapes: names = []  «derived»");
    EXPECT_EQ(by.at("driftspec:artefacts.verification#ref:verifies")->label, "verifies -> requirement | constraint [0..*] : traces");
    const auto& verifies = *by.at("driftspec:artefacts.verification#ref:verifies")->member;
    EXPECT_EQ(verifies.type, "requirement | constraint");
    EXPECT_EQ(verifies.multiplicity, "0..*");
    EXPECT_EQ(verifies.detail, "traces");
  }
}

// DS-1335: a trait is a contract, an enum a value, an entity a type, and a kind's perspective a tag of its unit, not a
// category keyed by its identity.
TEST_F(TestDdScene, GivesEachUnitItsRoleAndAKindItsPerspectiveAsATag) {
  const Json ir = Json::parse(run({"read", DD_FIXTURES "/domain-driftspec/input"}));
  const drift::core::scene::SceneDocument doc = SceneBuilder(ir, Json::object()).build({});
  const drift::core::scene::Vocabulary words(doc);
  std::map<std::string, const drift::core::scene::Node*> by;
  for (const auto& n : doc.nodes) by[n.id] = &n;
  using drift::core::scene::Role;
  EXPECT_EQ(words.role(*by.at("driftspec:artefacts.traceable")), Role::Contract);
  EXPECT_EQ(words.role(*by.at("driftspec:artefacts.level")), Role::Value);
  EXPECT_EQ(words.role(*by.at("driftspec:artefacts.requirement")), Role::Type);
  EXPECT_EQ(words.role(*by.at("driftspec:artefacts")), Role::Container);
  EXPECT_EQ(words.role(*by.at("driftspec")), Role::Container);
  const auto& tags = by.at("driftspec:artefacts.requirement")->tags;
  ASSERT_EQ(tags.size(), 1u);
  EXPECT_EQ(tags[0].name, "perspective");
  EXPECT_EQ(tags[0].value, "logic");
  EXPECT_TRUE(by.at("driftspec:artefacts.traceable")->tags.empty());
}

/// Each diagnostic says the kinds it applies to: the one it is written for, an entity or a trait,
/// and every kind with it above, a base's and a trait's alike, with the kind it is inherited from (REQ-01779-2).
TEST_F(TestDdScene, SaysTheKindsEachDiagnosticAppliesToAndWhereEachHasItFrom) {
  const Json scene = Json::parse(run({"scene", zoo("kennel.dd")}));
  const Json& all = scene.at("nodes");
  const auto id = [&](const Json& at) { return at.get<int>() < 0 ? std::string() : all.at(at.get<std::size_t>()).at(0).get<std::string>(); };
  using Reach = std::map<std::string, std::string>;  // a kind -> the kind it has the rule from
  std::map<std::string, Reach> reach;
  std::map<std::string, std::pair<std::string, bool>> told;  // a rule -> its level, and whether a unit declares it
  for (const Json& r : records(scene, "rules", "rule")) {
    const std::string name = r.at("name").get<std::string>();
    told[name] = {r.at("level").get<std::string>(), r.at("held").get<bool>()};
    for (const Json& a : r.at("applies")) reach[name][id(a.at(0))] = id(a.at(1));
  }
  const std::string dated = "kennel:dogs.dated", dog = "kennel:dogs.dog", hound = "kennel:dogs.hound";
  EXPECT_EQ(reach["W-NO-MOTHER"], (Reach{{dog, ""}, {hound, dog}}));
  EXPECT_EQ(reach["R-HOUND"], (Reach{{dog, ""}, {hound, ""}}));
  EXPECT_EQ(reach["W-YEAR-KNOWN"], (Reach{{dated, ""}, {dog, dated}, {hound, dated}}));
  EXPECT_EQ(reach["E-NO-CYCLE"], (Reach{{dog, ""}, {hound, dog}}));
  EXPECT_EQ(reach["E-BORN-ALREADY"], (Reach{{dated, ""}, {dog, dated}, {hound, dated}}));
  EXPECT_EQ(told["W-NO-MOTHER"], std::make_pair(std::string("warning"), false));
  EXPECT_EQ(told["R-HOUND"], std::make_pair(std::string("information"), false));
  EXPECT_EQ(told["E-NO-CYCLE"], std::make_pair(std::string("error"), false));
  EXPECT_EQ(told["W-YEAR-KNOWN"], std::make_pair(std::string("warning"), false));
}

/// A finding of a diagnostic over a trait breaks it, on the kind of the instance it is about, which inherits it
/// (REQ-01779-2).
TEST_F(TestDdScene, PutsAFindingOfAnInheritedDiagnosticOnTheKindOfItsInstance) {
  const Json scene = Json::parse(run(checked(zoo("kennel.instances.json"), zoo("kennel.dd"), "kennel")));
  std::map<std::string, std::vector<std::string>> broken;
  for (const Json& r : records(scene, "rules", "rule"))
    for (const Json& b : r.at("breaches"))
      broken[r.at("name").get<std::string>()].push_back(scene.at("nodes").at(b.at(0).get<std::size_t>()).at(0).get<std::string>());
  EXPECT_EQ(broken["E-BORN-ALREADY"], (std::vector<std::string>{"kennel:dogs.hound"}));
  EXPECT_EQ(broken["W-NO-MOTHER"], (std::vector<std::string>{"kennel:dogs.hound"}));
  EXPECT_EQ(broken.count("W-YEAR-KNOWN"), 0u);
}
