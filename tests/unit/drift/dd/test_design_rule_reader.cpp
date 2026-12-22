#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/DesignRuleReader.hpp"
#include "drift/dd/ReadError.hpp"

using drift::dd::DesignRuleReader;
using drift::dd::Json;
using drift::dd::Scope;

namespace {

Json rule(const std::string& body) {
  ParsedDd parsed;
  const auto tree = parsed.tree("domain d {\n  rule r {\n" + body + "\n  }\n}\n");
  return DesignRuleReader::rule(tree, ParsedDd::first(tree.root(), "rule"), Scope("d", {"m"}));
}

}  // namespace

TEST(TestDesignRuleReader, ReadsTheTextsTheRangesAndTheClaim) {
  const Json read = rule("    title: One thing\n    severity: warning\n    for ref x\n    where x is derived\n    never x target y");
  EXPECT_EQ(read.at("name"), "r");
  EXPECT_EQ(read.at("title"), "One thing");
  EXPECT_EQ(read.at("severity"), "warning");
  EXPECT_EQ(read.at("for").size(), 1u);
  EXPECT_EQ(read.at("where").size(), 1u);
  EXPECT_EQ(read.at("never").size(), 1u);
}

TEST(TestDesignRuleReader, RefusesOneWithNoForOrNotOneClaim) {
  EXPECT_THROW(rule("    never x target y"), drift::dd::ReadError);
  EXPECT_THROW(rule("    for ref x"), drift::dd::ReadError);
  EXPECT_THROW(rule("    for ref x\n    holds x target y\n    never x target z"), drift::dd::ReadError);
}

TEST(TestDesignRuleReader, ReadsEachCaseOfADefinition) {
  ParsedDd parsed;
  const auto tree = parsed.tree("domain d {\n  definition far(a, b) {\n    if a base b\n    if a base m, far(m, b)\n  }\n}\n");
  const Json read = DesignRuleReader::definition(tree, ParsedDd::first(tree.root(), "definition"), Scope("d", {}));
  EXPECT_EQ(read.at("name"), "far");
  EXPECT_EQ(read.at("if").size(), 2u);
}
