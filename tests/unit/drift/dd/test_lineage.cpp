// Lineage (DS-1375): what a kind has its rules from.
#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/Json.hpp"
#include "drift/dd/Lineage.hpp"

using drift::dd::Json;
using drift::dd::Lineage;
using Units = std::vector<std::string>;

/// Itself, its traits, then its base's and the base's traits, each once; a kind of another domain by its own name.
TEST(TestLineage, GivesAKindWhatItDescendsFromTheNearestFirstAndOnce) {
  const Lineage lineage(Json::parse(R"({"domains": [
    {"name": "a", "traits": [{"name": "t"}, {"name": "u"}],
     "entities": [{"name": "m.base", "parent": "static", "traits": ["t"]}, {"name": "m.kind", "parent": "m.base", "traits": ["u", "t"]}]},
    {"name": "b", "entities": [{"name": "far", "parent": "a:m.kind", "traits": []}]}]})"));
  EXPECT_EQ(lineage.units(), (Units{"a:m.base", "a:m.kind", "a:t", "a:u", "b:far"}));
  EXPECT_EQ(lineage.of("b:far"), (Units{"b:far", "a:m.kind", "a:u", "a:t", "a:m.base", "a:static"}));
  EXPECT_EQ(lineage.of("a:t"), (Units{"a:t"}));
}

/// A base that comes back to a kind already met ends there.
TEST(TestLineage, EndsAtABaseItHasMet) {
  const Lineage lineage(Json::parse(R"({"domains": [{"name": "a", "entities": [{"name": "x", "parent": "y"}, {"name": "y", "parent": "x"}]}]})"));
  EXPECT_EQ(lineage.of("a:x"), (Units{"a:x", "a:y"}));
}
