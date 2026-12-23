// A domain's concepts and its semantic groups (DS-1376, REQ-01780-1, REQ-01781-2): `concept` in an entity's header,
// `tag` in the domain and `tags` in the entity, given by dd read and dd scene; a group written wrong refused at its
// place; and what a concept lacks told as a warning that changes neither the output nor the exit.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"
#include "drift/dd/SceneBuilder.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;
using drift::dd::Reader;

class TestDdConcepts : public ::testing::Test {
 protected:
  static std::string fixture(const std::string& name) {
    return (fs::path(DD_ENGINE_FIXTURES).parent_path() / "concepts" / name).string();
  }
  static int run(const std::vector<std::string>& args, std::string& out, std::string& err) {
    std::ostringstream o, e;
    const int exit = Commands::run(args, o, e);
    out = o.str();
    err = e.str();
    return exit;
  }
  static Json entity(const Json& doc, const std::string& name) {
    for (const Json& e : doc.at("domains")[0].at("entities"))
      if (e.at("name") == name) return e;
    ADD_FAILURE() << name << " is no entity";
    return Json::object();
  }
  static std::string refusal(const std::string& text) {
    try {
      Reader::documentOf({{"in.dd", text}});
    } catch (const drift::dd::ReadError& error) {
      return error.what();
    }
    return "";
  }
  /// The names of a node's tags in the scene dd builds.
  static std::set<std::string> tags(const Json& doc, const std::string& id) {
    std::set<std::string> out;
    for (const auto& n : drift::dd::SceneBuilder(doc, Json::object()).build({}).nodes)
      if (n.id == id)
        for (const auto& t : n.tags) out.insert(t.name);
    return out;
  }
};

/// The mark, the groups in the order written, and the domain's groups with their meaning and place; a descendant has
/// neither its ancestor's mark nor its groups.
TEST_F(TestDdConcepts, ReadGivesTheMarkAndTheGroupsAndNoOneInheritsThem) {
  std::string out, err;
  ASSERT_EQ(run({"read", fixture("domain")}, out, err), 0) << err;
  EXPECT_EQ(err, "");
  const Json doc = Json::parse(out);
  EXPECT_EQ(entity(doc, "goods.book").at("concept"), true);
  EXPECT_EQ(entity(doc, "goods.book").at("tags"), Json::parse(R"(["lent","design"])"));
  EXPECT_FALSE(entity(doc, "goods.atlas").contains("concept"));
  EXPECT_FALSE(entity(doc, "goods.atlas").contains("tags"));
  const Json shelf = entity(doc, "shelf");
  EXPECT_TRUE(shelf.at("concept") == true && shelf.at("abstract") == true && shelf.at("top") == true);
  EXPECT_FALSE(entity(doc, "label").contains("concept"));
  EXPECT_EQ(entity(doc, "label").at("tags"), Json::parse(R"(["design"])"));
  EXPECT_EQ(doc.at("domains")[0].at("tags"),
            Json::parse(R"([{"name":"design","meaning":"what a designer writes","location":{"file":"catalogue.dd","line":3,"end_line":3}},
                            {"name":"lent","meaning":"what a reader takes home","location":{"file":"catalogue.dd","line":5,"end_line":5}}])"));
}

TEST_F(TestDdConcepts, ADomainThatWritesNoneHasNoneOfTheirKeys) {
  const Json doc = Reader::documentOf({{"in.dd", "domain d {\n  entity e : static {\n  }\n}\n"}});
  EXPECT_FALSE(doc.at("domains")[0].contains("tags"));
  EXPECT_FALSE(entity(doc, "e").contains("concept") || entity(doc, "e").contains("tags"));
}

/// The mark and the groups are tags of the entity's node, declared to driftcore, so a style's rule picks them.
TEST_F(TestDdConcepts, TheSceneGivesThemAsTagsAStylePicks) {
  const Json doc = Reader::document(Reader::files({fixture("domain")}));
  EXPECT_EQ(tags(doc, "library:goods.book"), (std::set<std::string>{"perspective", "concept", "lent", "design"}));
  EXPECT_EQ(tags(doc, "library:label"), (std::set<std::string>{"perspective", "design"}));
  EXPECT_EQ(tags(doc, "library:goods.atlas"), (std::set<std::string>{"perspective"}));
  std::set<std::string> declared;
  for (const auto& t : drift::dd::SceneBuilder(doc, Json::object()).build({}).tags)
    if (!t.shown) declared.insert(t.name);
  EXPECT_EQ(declared, (std::set<std::string>{"perspective", "concept", "lent", "design"}));

  // a rule that matches nothing is warned of: these match, and one of no group does not
  const fs::path style = fs::temp_directory_path() / ("dd-concepts-" + std::to_string(std::hash<std::string>{}(fixture("domain"))) + ".dd");
  std::ofstream(style, std::ios::binary) << "style {\n  tag design: italic\n  tag concept: bold\n  tag nowhere: dim\n}\n";
  std::string out, err;
  EXPECT_EQ(run({"scene", fixture("domain"), style.string()}, out, err), 0);
  fs::remove(style);
  EXPECT_EQ(std::count(err.begin(), err.end(), '\n'), 1) << err;
  EXPECT_NE(err.find(":4: "), std::string::npos) << err;
}

TEST_F(TestDdConcepts, TheSceneOffersTheMarkAndTheGroupsAsFilters) {
  std::string out, err;
  ASSERT_EQ(run({"scene", fixture("domain")}, out, err), 0) << err;
  const Json scene = Json::parse(out);
  EXPECT_EQ(scene.at("fields").at("filter"), Json::parse(R"(["word", "title", "mark"])"));
  EXPECT_EQ(scene.at("filters"),
            Json::parse(R"([["concept", "concepts", true], ["design", "what a designer writes", false], ["lent", "what a reader takes home", false]])"));
  const fs::path plain = fs::path(DD_ENGINE_FIXTURES).parent_path() / "scene" / "zoo.dd";
  ASSERT_EQ(run({"scene", plain.string()}, out, err), 0) << err;
  EXPECT_FALSE(Json::parse(out).contains("filters"));
}

TEST_F(TestDdConcepts, AConceptIsOnePieceAndAUtilityKeepsItsOwnRows) {
  const Json doc = Reader::document(Reader::files({fixture("domain")}));
  std::vector<std::string> rows;
  for (const auto& n : drift::dd::SceneBuilder(doc, Json::object()).build({}).nodes)
    if (n.kind == "row") rows.push_back(n.id + " < " + n.from);
  std::sort(rows.begin(), rows.end());
  EXPECT_EQ(rows, (std::vector<std::string>{"library:goods.book#attr:code < library:goods.thing", "library:goods.book#attr:title < ",
                                            "library:goods.thing#attr:code < ", "library:shelf#ref:holds < "}));
}

TEST_F(TestDdConcepts, AConceptInheritsTheNearestFirstNoneTwiceAndItsRelations) {
  const Json doc = Reader::documentOf({{"in.dd", R"(domain d {
  trait named {
    attribute name: text
  }
  trait kept {
    ref keeper -> person [0..1] : names
  }
  entity person : static concept "who" {
  }
  entity thing : static abstract {
    trait named
    attribute name: int
    attribute code: text
  }
  entity book : thing concept "a work" {
    trait kept
    attribute code: int
  }
}
)"}});
  const auto scene = drift::dd::SceneBuilder(doc, Json::object()).build({});
  std::vector<std::string> rows, links;
  for (const auto& n : scene.nodes)
    if (n.parent == "d:book") rows.push_back(n.id + " < " + n.from);
  EXPECT_EQ(rows, (std::vector<std::string>{"d:book#attr:code < ", "d:book#ref:keeper < d:kept", "d:book#attr:name < d:thing"}));
  for (const auto& l : scene.links)
    if (l.to == "d:person") links.push_back(l.from);
  EXPECT_EQ(links, (std::vector<std::string>{"d:kept#ref:keeper", "d:book#ref:keeper"}));
}

TEST_F(TestDdConcepts, AGroupWrittenWrongRefusesTheDomainAtItsPlace) {
  EXPECT_EQ(refusal("domain d {\n  tag design \"x\"\n  entity e {\n    tags desing\n  }\n}\n"),
            "in.dd:4:10: tags of e: no tag desing is declared in domain d; declare it once: tag desing \"what it groups\"");
  EXPECT_EQ(refusal("domain d {\n  tag a \"x\"\n  module m {\n    entity e {\n      tags a\n      tags a\n    }\n  }\n}\n"),
            "in.dd:6:12: tags of e: a is written twice");
  EXPECT_EQ(refusal("domain d {\n  tag concept \"x\"\n}\n"),
            "in.dd:2:7: tag concept: dd marks its scene with that word; name the group otherwise");
  // one name for the whole domain, whatever the module
  const std::string twice = refusal("domain d {\n  tag a \"x\"\n  module m {\n    tag a \"y\"\n  }\n}\n");
  EXPECT_NE(twice.find("in.dd:4:9: duplicate tag a in domain d; first declared at in.dd:2:7"), std::string::npos) << twice;
  // another domain's group is not this one's
  EXPECT_NE(refusal("domain c {\n  tag a \"x\"\n}\ndomain d {\n  entity e {\n    tags a\n  }\n}\n").find("in.dd:6:10: "), std::string::npos);
  EXPECT_NE(refusal("domain d {\n  tag a\n}\n").find("syntax error"), std::string::npos);  // a group says what it groups
}

/// No instance is judged by the mark or the groups: dd meaning calls their change cosmetic and predicts no finding.
TEST_F(TestDdConcepts, AChangeOfTheMarkOrTheGroupsIsCosmetic) {
  const auto files = [](const char* text) { return Json::array({Json::array({"d.dd", text})}); };
  Json given = Json::object();
  given["before"] = files("domain d {\n  tag a \"x\"\n  entity e : static {\n    tags a\n  }\n}\n");
  given["after"] = files("domain d {\n  tag b \"y\"\n  entity e : static concept {\n    tags b\n  }\n}\n");
  given["instances"] = Json::object({{"ir", "dd-ir/0"}, {"instances", Json::array()}});
  std::istringstream in(given.dump());
  std::ostringstream out, err;
  ASSERT_EQ(Commands::run({"meaning", "--stdin"}, in, out, err), 0) << err.str();
  const Json said = Json::parse(out.str());
  ASSERT_FALSE(said.at("changes").empty());
  for (const Json& change : said.at("changes")) EXPECT_EQ(change.at("verdict"), "cosmetic") << change;
}

TEST_F(TestDdConcepts, ReadAndSceneWarnOfWhatAConceptLacksAndEndAsBefore) {
  const std::string expected =
      "warning: warned.dd:5: concept customer breaks rule concept-stands-by-itself: A concept inherits from no other concept (b = party)\n"
      "warning: warned.dd:7: concept mute breaks rule concept-has-a-meaning: A concept says what it is, after its header\n"
      "warning: warned.dd:10: concept alone breaks rule concept-is-diagnosed: Some diagnostic is about each concept, its own or inherited\n";
  std::string out, err;
  EXPECT_EQ(run({"read", fixture("warned")}, out, err), 0);
  EXPECT_EQ(err, expected);
  EXPECT_EQ(out, Reader::written(Reader::document(Reader::files({fixture("warned")}))));
  EXPECT_EQ(run({"scene", fixture("warned")}, out, err), 0);
  EXPECT_EQ(err, expected);
  EXPECT_FALSE(Json::parse(out).at("nodes").empty());
  EXPECT_EQ(run({"read", (fs::path(DD_DOMAINS) / "driftspec").string()}, out, err), 0);
  EXPECT_EQ(err, "");
}

/// tests/fixtures/concepts/reached holds a concept per way a diagnostic reaches it: its for over the kind, an ancestor or a
/// trait, of the domain or of a file's top, its cycles or its groups, and the kind a check with no for ranges over.
TEST_F(TestDdConcepts, EveryWayADiagnosticReachesAConceptSilencesItsWarning) {
  std::string out, err;
  ASSERT_EQ(run({"read", fixture("reached")}, out, err), 0) << err;
  EXPECT_EQ(err, "");
  int concepts = 0;
  const Json doc = Json::parse(out);  // named: a range-for over .at() of the temporary would read it destroyed
  for (const Json& e : doc.at("domains")[0].at("entities")) concepts += e.value("concept", false) ? 1 : 0;
  EXPECT_EQ(concepts, 10);
}
