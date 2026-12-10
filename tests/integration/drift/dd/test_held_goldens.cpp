// Values held down the containment tree (DS-962): a box that writes no language holds the one its nearest container
// writes. Over tests/fixtures/engine/held.*: top writes cobol and holds mid, which holds leaf; other writes go and holds
// child, which writes cobol itself and holds grandchild; loopa and loopb hold each other; lone is held by nothing;
// outer writes cobol and holds the rack r1, whose language is a number, holding inner, and the crate c1, which declares
// no language, holding crated; first (go) and second (cobol) both hold shared, first loaded first.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>

#include "drift/dd/Engine.hpp"
#include "drift/dd/LoadError.hpp"

namespace {

namespace fs = std::filesystem;

drift::dd::Json json(const std::string& name) {
  std::ifstream in(fs::path(DD_ENGINE_FIXTURES) / name, std::ios::binary);
  std::ostringstream text;
  text << in.rdbuf();
  return drift::dd::Json::parse(text.str());
}

/// The subjects of one code's findings, by name.
std::set<std::string> subjects(const std::string& code) {
  drift::dd::Engine engine;
  engine.loadIr(json("held.ir.json"));
  engine.loadInstances(json("held.instances.json"));
  std::set<std::string> out;
  for (const auto& r : engine.run())
    if (r.finding.code == code) out.insert(r.finding.subject.substr(r.finding.subject.find(':') + 1));
  return out;
}

TEST(TestHeldGoldens, AValueReachesTwoLevelsDownAndABoxThatWritesItsOwnKeepsIt) {
  const std::set<std::string> held = subjects("W-HELD-IN");
  EXPECT_TRUE(held.count("mid") && held.count("leaf"));            // one and two levels under top's cobol
  EXPECT_TRUE(held.count("child") && held.count("grandchild"));    // child's own cobol over other's go, and under it
  EXPECT_FALSE(held.count("other"));                               // go, its own
}

TEST(TestHeldGoldens, WrittenSeesOnlyWhatABoxWritesItself) {
  EXPECT_EQ(subjects("W-WRITES-IN"), (std::set<std::string>{"top", "child", "outer", "second"}));
}

TEST(TestHeldGoldens, ACycleAndALoneBoxHoldNothing) {
  const std::set<std::string> held = subjects("W-HELD-IN");
  for (const char* none : {"loopa", "loopb", "lone"}) EXPECT_FALSE(held.count(none)) << none;
  EXPECT_EQ(held, (std::set<std::string>{"top", "mid", "leaf", "child", "grandchild", "outer", "inner", "crated", "second"}));
}

TEST(TestHeldGoldens, AContainerThatDoesNotDeclareTheAttributeOfTheSameTypeIsPassedThrough) {
  // r1 writes language 7, an int: inner holds outer's cobol through it, never the 7 by name alone; c1 writes none
  const std::set<std::string> held = subjects("W-HELD-IN");
  EXPECT_TRUE(held.count("inner"));
  EXPECT_TRUE(held.count("crated"));
}

TEST(TestHeldGoldens, ABoxHeldByTwoHoldsTheValueOfTheFirstLoaded) {
  const std::set<std::string> held = subjects("W-HELD-IN");
  EXPECT_FALSE(held.count("shared"));  // first's go, not second's cobol
}

TEST(TestHeldGoldens, AWrittenNameOneEditFromAnotherAfterItsVersionIsJudged) {
  // cobl3 is one edit from cobol once its 3 is dropped; cobol2 is cobol; go is far
  EXPECT_EQ(subjects("W-SPELT-IN"), (std::set<std::string>{"typo"}));
}

TEST(TestHeldGoldens, ARequiredHeldAttributeIsMissingOnlyWhereNothingAboveWritesIt) {
  // DS-1061, a defect against REQ-00940-1: P writes lang and holds Q, which writes none and so holds P's; R is held by
  // nothing and writes none. Only R lacks lang.
  drift::dd::Engine engine;
  engine.loadIr(drift::dd::Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
    {"name": "box", "parent": "static", "attributes": [{"name": "lang", "type": "text", "held": true}],
     "refs": [{"name": "holds", "target": "box", "min": 0, "max": null, "base": "contains"}]}]}]})"));
  engine.loadInstances(drift::dd::Json::parse(R"({"ir": "dd-ir/0", "instances": [
    {"kind": "d:box", "name": "P", "attributes": {"lang": "go"}, "refs": {"holds": ["Q"]}},
    {"kind": "d:box", "name": "Q"}, {"kind": "d:box", "name": "R"}]})"));
  std::set<std::string> missing;
  for (const auto& r : engine.run())
    if (r.finding.code == "E-ATTR-MISSING") missing.insert(r.finding.subject);
  EXPECT_EQ(missing, (std::set<std::string>{"d:R"}));
}

TEST(TestHeldGoldens, AHeldAttributeNothingContainsIsRefusedWhenLoaded) {
  drift::dd::Engine engine;
  try {
    engine.loadIr(json("reject/held-no-tree.ir.json"));
    FAIL() << "a held attribute with no containment was loaded";
  } catch (const drift::dd::LoadError& e) {
    EXPECT_NE(std::string(e.what()).find("language is held"), std::string::npos) << e.what();
  }
}

}  // namespace
