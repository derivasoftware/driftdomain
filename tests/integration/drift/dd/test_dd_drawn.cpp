// An entity's drawn block (DS-1353, REQ-01752-1): how its instances are drawn in its tool, by default, as fields an
// instance writes; kept in the domain document with its file and line, read as driftcore reads a rule of a tool's layer,
// and a domain whose block is malformed refused where the field is written.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;
using drift::dd::Reader;

class TestDdDrawn : public ::testing::Test {
 protected:
  static fs::path fixture(const std::string& name) { return fs::path(DD_ENGINE_FIXTURES).parent_path() / "drawn" / name; }
  /// dd read of the paths given: its exit, what it wrote and what it said.
  static int read(const std::vector<std::string>& paths, std::string& out, std::string& err) {
    std::vector<std::string> args = {"read"};
    args.insert(args.end(), paths.begin(), paths.end());
    std::ostringstream o, e;
    const int exit = Commands::run(args, o, e);
    out = o.str();
    err = e.str();
    return exit;
  }
  /// The entity of the document by its name.
  static Json entity(const Json& doc, const std::string& name) {
    for (const Json& d : doc.at("domains"))
      for (const Json& e : d.at("entities"))
        if (e.at("name") == name) return e;
    ADD_FAILURE() << name << " is no entity";
    return Json();
  }
  /// What dd read says of a broken file, which it refuses writing nothing.
  static std::string refusal(const std::string& name) {
    std::string out, err;
    EXPECT_NE(read({fixture("broken/" + name).string()}, out, err), 0) << name;
    EXPECT_EQ(out, "") << name;
    return err;
  }
};

/// A drawn block of fields parses among an entity's members; outside an entity it is no construct of the language.
TEST_F(TestDdDrawn, ABlockOfFieldsParsesInAnEntity) {
  std::string out, err;
  ASSERT_EQ(read({fixture("domain").string()}, out, err), 0) << err;
  EXPECT_EQ(err, "");
  EXPECT_THROW(Reader::documentOf({{"in.dd", "domain d {\n  drawn {\n    letter: R\n  }\n}\n"}}), std::exception);
  EXPECT_THROW(Reader::documentOf({{"in.dd", "trait t {\n  drawn {\n    letter: R\n  }\n}\n"}}), std::exception);
}

/// Each block is kept in its entity as written, under drawn, with the file and the line of its keyword; an entity with
/// no block carries none, and nothing of its ancestors' is resolved there.
TEST_F(TestDdDrawn, EachBlockIsKeptInItsEntityWithItsFileAndLine) {
  std::string out, err;
  ASSERT_EQ(read({fixture("domain").string()}, out, err), 0) << err;
  const Json doc = Json::parse(out);
  EXPECT_EQ(entity(doc, "shape").at("drawn"),
            Json::parse(R"({"accent":"hue-1","chip":"SHP","location":{"file":"shapes.dd","line":6,"end_line":9}})"));
  EXPECT_EQ(entity(doc, "polygon").at("drawn"),
            Json::parse(R"({"letter":"P","dash":["5","4"],"location":{"file":"shapes.dd","line":14,"end_line":17}})"));
  EXPECT_EQ(entity(doc, "square").at("drawn"),
            Json::parse(R"({"letter":"S","accent":"#c0392b","italic":true,"location":{"file":"shapes.dd","line":21,"end_line":25}})"));
  EXPECT_FALSE(entity(doc, "circle").contains("drawn"));
}

/// A colour is a token of the viewer's palette written as a name, or a #rrggbb literal written as a string: a token the
/// palette does not hold, a token written as a string and a literal that is not #rrggbb are refused.
TEST_F(TestDdDrawn, AColourIsATokenOfThePaletteOrALiteral) {
  EXPECT_NE(refusal("unknown-token.dd").find("unknown-token.dd:4:7: drawn: accent takes a token of the viewer's palette"), std::string::npos);
  EXPECT_NE(refusal("unknown-token.dd").find("'hue-9' is no token of the palette"), std::string::npos);
  EXPECT_NE(refusal("token-as-string.dd").find("token-as-string.dd:4:7: drawn: accent takes a token written as a name"), std::string::npos);
  EXPECT_NE(refusal("bad-literal.dd").find("bad-literal.dd:4:7: drawn: accent takes a token of the viewer's palette or \"#rrggbb\", not \"#c0392\""),
            std::string::npos);
  const Json doc = Reader::documentOf({{"in.dd", "domain d {\n  entity e : static {\n    drawn {\n      fill: \"#A0b1C2\"\n      stroke: rule\n    }\n  }\n}\n"}});
  EXPECT_EQ(entity(doc, "e").at("drawn").at("fill"), "#A0b1C2");
  EXPECT_EQ(entity(doc, "e").at("drawn").at("stroke"), "rule");
}

/// A field driftcore cannot read as a rule of a tool's layer refuses the domain at the field's line, with what driftcore
/// says; so does a flag that is not true or false and a dash that is not a list of numbers.
TEST_F(TestDdDrawn, AFieldDriftcoreCannotReadRefusesTheDomainAtItsLine) {
  EXPECT_NE(refusal("core-refuses.dd").find("core-refuses.dd:4:7: drawn: the property 'layout' does not take 'sideways'"), std::string::npos);
  EXPECT_NE(refusal("flag-not-boolean.dd").find("flag-not-boolean.dd:4:7: drawn: italic takes true or false"), std::string::npos);
  EXPECT_NE(refusal("dash-not-list.dd").find("dash-not-list.dd:4:7: drawn: dash takes a list of numbers"), std::string::npos);
  std::ostringstream out, err;  // every command that reads the domain refuses it
  EXPECT_EQ(Commands::run({"scene", fixture("broken/core-refuses.dd").string()}, out, err), 2);
  EXPECT_NE(err.str().find("core-refuses.dd:4:7: drawn:"), std::string::npos);
}

/// A key outside the properties a domain gives its kinds (hidden among them), or a key written twice, refuses the domain.
TEST_F(TestDdDrawn, AKeyOutsideTheListOrWrittenTwiceRefusesTheDomain) {
  EXPECT_NE(refusal("unknown-key.dd").find("unknown-key.dd:4:7: drawn: there is no property 'leter'"), std::string::npos);
  EXPECT_NE(refusal("hidden.dd").find("hidden.dd:4:7: drawn: there is no property 'hidden'"), std::string::npos);
  EXPECT_NE(refusal("key-twice.dd").find("key-twice.dd:5:7: drawn: letter is written already at line 4"), std::string::npos);
}

/// An entity writes one drawn block: a second refuses the domain at its keyword.
TEST_F(TestDdDrawn, ASecondBlockInAnEntityRefusesTheDomain) {
  EXPECT_NE(refusal("two-blocks.dd").find("two-blocks.dd:6:5: drawn: thing is drawn already at line 3"), std::string::npos);
}

/// A change of a drawn block is cosmetic in dd meaning: the square's accent changed, nothing else.
TEST_F(TestDdDrawn, AChangeOfADrawnBlockIsCosmetic) {
  std::istringstream in;
  std::ostringstream out, err;
  ASSERT_EQ(Commands::run({"meaning", fixture("domain").string(), fixture("changed").string(), "--instances",
                           fixture("instances.json").string()},
                          in, out, err),
            0)
      << err.str();
  const Json m = Json::parse(out.str());
  EXPECT_EQ(m.at("verdicts"), Json::parse(R"({"breaking": 0, "checks": 0, "neutral": 0, "cosmetic": 1})")) << m.at("changes").dump();
  ASSERT_EQ(m.at("changes").size(), 1u);
  EXPECT_EQ(m.at("changes")[0].at("kind"), "drawn");
}

/// notation and palette are no constructs of the language any more (REQ-01758-1): a domain that writes either is
/// refused as a file dd cannot parse is, FILE:LINE:COLUMN, at the block's keyword, in every command that reads it.
TEST_F(TestDdDrawn, ANotationOrAPaletteBlockRefusesTheDomainAtItsLine) {
  const std::string entity = "domain d {\n  entity requirement : static {\n  }\n";
  for (const std::string block : {"notation {\n    requirement: card  badge \"REQ\"\n  }\n", "palette {\n    requirement: violet\n  }\n"}) {
    try {
      Reader::documentOf({{"in.dd", entity + "  " + block + "}\n"}});
      ADD_FAILURE() << "read: " << block;
    } catch (const std::exception& e) {
      EXPECT_EQ(std::string(e.what()).rfind("in.dd:4:3: ", 0), 0u) << e.what();
    }
  }
  const fs::path dir = fs::path(::testing::TempDir()) / "notation";
  fs::create_directories(dir);
  {
    std::ofstream f(dir / "d.dd");
    f << entity << "  notation {\n    requirement: card\n  }\n}\n";
  }
  for (const char* command : {"read", "facts", "scene"}) {
    std::ostringstream o, e;
    EXPECT_NE(Commands::run({command, (dir / "d.dd").string()}, o, e), 0) << command;
    EXPECT_NE(e.str().find("d.dd:4:3: "), std::string::npos) << command << ": " << e.str();
  }
}

/// driftspec's domain at the commit driftspec.pin names draws its kinds in drawn blocks, and the document dd read gives
/// of it holds neither notation nor palette (REQ-01758-1).
TEST_F(TestDdDrawn, DriftspecsDomainAtThePinDrawsItsKindsInDrawnBlocks) {
  std::string out, err;
  ASSERT_EQ(read({std::string(DD_DOMAINS) + "/driftspec"}, out, err), 0) << err;
  const Json doc = Json::parse(out);
  for (const Json& d : doc.at("domains")) {
    EXPECT_FALSE(d.contains("notation")) << d.at("name");
    EXPECT_FALSE(d.contains("palette")) << d.at("name");
  }
  EXPECT_EQ(entity(doc, "artefacts.requirement").at("drawn").at("letter"), "R");
  EXPECT_EQ(entity(doc, "artefacts.requirement").at("drawn").at("accent"), "hue-7");
  EXPECT_EQ(entity(doc, "structure.class").at("drawn").at("chip"), "CLS");
}
