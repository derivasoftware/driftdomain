// A domain's style blocks (DS-1336): the presentation layer's rules of its scene, taken whole by the grammar, kept in
// the domain document with their file and line, and handed to driftcore by dd scene as the design's layer.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/scene/StyleLayer.hpp"
#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"
#include "drift/dd/SceneBuilder.hpp"
#include "drift/dd/SceneLooks.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;
using drift::dd::Reader;
using drift::dd::SceneBuilder;

class TestDdStyle : public ::testing::Test {
 protected:
  static std::string zoo() {
    std::ifstream in(fs::path(DD_ENGINE_FIXTURES).parent_path() / "scene" / "zoo.dd", std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
  }
  /// The zoo and a style file beside it, in a folder of the test's own; the folder.
  fs::path folder(const std::string& style) {
    const fs::path dir = fs::temp_directory_path() / ("dd-style-" + std::to_string(::testing::UnitTest::GetInstance()->random_seed()) +
                                                      "-" + ::testing::UnitTest::GetInstance()->current_test_info()->name());
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "zoo.dd", std::ios::binary) << zoo();
    std::ofstream(dir / "style.dd", std::ios::binary) << style;
    made_ = dir;
    return dir;
  }
  void TearDown() override {
    if (!made_.empty()) fs::remove_all(made_);
  }
  /// dd scene of the folder in JSON: its exit, what it wrote and what it said.
  static int scene(const fs::path& dir, std::string& out, std::string& err) {
    std::ostringstream o, e;
    const int exit = Commands::run({"scene", dir.string()}, o, e);
    out = o.str();
    err = e.str();
    return exit;
  }
  /// The scene's box of a node, null when it has none.
  static Json box(const Json& scene, const std::string& id) {
    const auto& fields = scene.at("fields").at("node");
    const std::size_t full = std::find(fields.begin(), fields.end(), "full") - fields.begin();
    for (const Json& n : scene.at("nodes"))
      if (n.at(0) == id) return n.at(full);
    ADD_FAILURE() << id << " is no node";
    return nullptr;
  }

 private:
  fs::path made_;
};

/// A style block parses at the top of a file, beside domains, traits, layers and instances, its body one piece of text
/// up to its closing brace whatever it holds; inside a domain it is no block of the language.
TEST_F(TestDdStyle, AStyleBlockParsesAtTheTopOfAFileAsOnePieceOfText) {
  const Json doc = Reader::documentOf(
      {{"zoo.dd", zoo()},
       {"style.dd",
        "style {\n  id \"a: b\": layout table   // a note\n  link role contract: color #4f8f7a,\n    dash 5 4\n}\nstyle {}\n"}});
  ASSERT_EQ(doc.at("styles").size(), 2u);
  EXPECT_THROW(Reader::documentOf({{"in.dd", "domain d {\n  style {\n    id d: dim\n  }\n}\n"}}), std::exception);
}

/// Each block is kept in the domain document whole, from just after its opening brace, with its file and the line of
/// that brace, the files in the order read; a domain with no block is written as before, with no styles.
TEST_F(TestDdStyle, EachBlockIsKeptInTheDocumentWithItsFileAndLine) {
  const Json doc = Reader::documentOf(
      {{"a/zoo.dd", zoo() + "\nstyle {\n  tag syntax: dim\n}\n"}, {"a/style.dd", "// the look\nstyle {  id zoo: bold\n}\n"}});
  ASSERT_EQ(doc.at("styles").size(), 2u);
  EXPECT_EQ(doc.at("styles")[0], Json::parse(R"({"file":"zoo.dd","line":41,"text":"\n  tag syntax: dim\n"})"));
  EXPECT_EQ(doc.at("styles")[1], Json::parse(R"({"file":"style.dd","line":2,"text":"  id zoo: bold\n"})"));
  EXPECT_FALSE(Reader::documentOf({{"zoo.dd", zoo()}}).contains("styles"));
}

/// dd scene hands the blocks to driftcore as the design's layer: the scene carries them and the looks they resolve to,
/// and is placed by them; with no block it is written as before.
TEST_F(TestDdStyle, TheSceneHandsThemToTheCoreAsTheDesignsLayerAndIsPlacedByThem) {
  const Json ir =
      Reader::documentOf({{"zoo.dd", zoo()}, {"style.dd", "style {\n  id zoo:beasts.birds: layout collapsed\n  in zoo:grounds: dim\n}\n"}});
  const auto doc = SceneBuilder(ir, Json::object()).build({});
  const std::size_t tool = drift::dd::SceneLooks::domain().size();  // dd's layer first, the metadomain's (DS-1353)
  ASSERT_EQ(doc.styles.size(), tool + 1);                             // then the block
  for (std::size_t i = 0; i < tool; ++i) EXPECT_EQ(doc.styles[i].layer, drift::core::scene::StyleLayer::Tool);
  EXPECT_EQ(doc.styles[tool].layer, drift::core::scene::StyleLayer::Design);
  EXPECT_EQ(doc.styles[tool].file, "style.dd");
  EXPECT_EQ(doc.styles[tool].line, 1);
  std::string out, err;
  const fs::path dir = folder("style {\n  id zoo:beasts.birds: layout collapsed\n  in zoo:grounds: dim\n}\n");
  ASSERT_EQ(scene(dir, out, err), 0) << err;
  EXPECT_EQ(err, "");
  const Json written = Json::parse(out);
  EXPECT_EQ(written.at("looks").at("sources").back(),
            Json::parse(R"(["design","style.dd",1,"\n  id zoo:beasts.birds: layout collapsed\n  in zoo:grounds: dim\n"])"));
  EXPECT_TRUE(box(written, "zoo:beasts.birds.bird").is_null());  // inside the collapsed module
  EXPECT_FALSE(box(written, "zoo:beasts.birds").is_null());
  std::ostringstream plain, said;
  ASSERT_EQ(Commands::run({"scene", (dir / "zoo.dd").string()}, plain, said), 0);
  // with no block, the core's and dd's layers alone (DS-1337), and nothing to warn of
  const Json bare = Json::parse(plain.str());
  for (const Json& s : bare.at("looks").at("sources")) EXPECT_NE(s.at(0).get<std::string>(), "design");
  EXPECT_EQ(said.str(), "");
}

/// dd scene writes the scene with a warning for each rule driftcore leaves out and each rule that matches nothing, with
/// its file and line, and ends as it would without them.
TEST_F(TestDdStyle, DdSceneWarnsOfARuleLeftOutAndOneThatMatchesNothing) {
  std::string out, err;
  ASSERT_EQ(scene(folder("style {\n  tag derived: italic\n  id zoo:beasts.dog: bold\n  colour zoo: dim\n}\n"), out, err), 0);
  EXPECT_NE(err.find("warning: style.dd:4: "), std::string::npos) << err;
  EXPECT_NE(err.find("warning: style.dd:3: the rule \"id zoo:beasts.dog\" matches nothing"), std::string::npos) << err;
  EXPECT_LT(err.find("style.dd:4"), err.find("style.dd:3")) << err;
  EXPECT_EQ(err.find("tag derived"), std::string::npos) << err;
  std::size_t design = 0;
  const Json written = Json::parse(out);  // named: a loop over a temporary's member would outlive it
  for (const Json& r : written.at("looks").at("rules")) design += r.at(0).get<std::string>() == "design" ? 1 : 0;
  EXPECT_EQ(design, 2u);
}

/// A rule that cannot be read is left out with a warning where it is written, in dd read as in dd scene: no finding,
/// no new code, the document written and the read ended as without it.
TEST_F(TestDdStyle, ARuleThatCannotBeReadIsLeftOutWithAWarningWhereItIsWritten) {
  const fs::path dir = folder("style {\n  tag derived: italic\n  colour zoo: dim\n  id zoo: shine\n}\n");
  std::ostringstream out, err;
  ASSERT_EQ(Commands::run({"read", dir.string()}, out, err), 0) << err.str();
  EXPECT_EQ(Json::parse(out.str()).at("styles").size(), 1u);
  EXPECT_NE(err.str().find("warning: style.dd:3: "), std::string::npos) << err.str();
  EXPECT_NE(err.str().find("warning: style.dd:4: "), std::string::npos) << err.str();
  EXPECT_EQ(err.str().find("style.dd:2"), std::string::npos) << err.str();
  std::string scened, said;
  ASSERT_EQ(scene(dir, scened, said), 0);
  EXPECT_NE(said.find("warning: style.dd:3: "), std::string::npos) << said;
  EXPECT_NE(said.find("warning: style.dd:4: "), std::string::npos) << said;
}
