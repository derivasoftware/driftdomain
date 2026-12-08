#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/DocumentReader.hpp"
#include "drift/dd/ReadError.hpp"

using drift::dd::DocumentReader;
using drift::dd::Json;
using drift::dd::ReadError;

/// A domain reopened in a second file is one domain, its parts in file order, its order applied over both.
TEST(TestDocumentReader, MergesAReopenedDomainAndAppliesItsOrder) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees =
      parsed.trees({{"a.dd", "domain d {\n  entity a {\n  }\n}\n"}, {"b.dd", "domain d {\n  entity b {\n  }\n  order { b }\n}\n"}});
  const Json document = DocumentReader(trees).document();
  ASSERT_EQ(document["domains"].size(), 1u);
  EXPECT_EQ(document["domains"][0]["entities"][0]["name"], "b");
  EXPECT_EQ(document["domains"][0]["entities"][1]["name"], "a");
}

/// An order naming no entity of its domain is refused where it is written.
TEST(TestDocumentReader, RefusesAnOrderNamingNoEntity) {
  ParsedDd parsed;
  const std::vector<drift::dd::SyntaxTree> trees = parsed.trees({{"a.dd", "domain d {\n  entity a {\n  }\n  order { z }\n}\n"}});
  try {
    DocumentReader(trees).document();
    ADD_FAILURE() << "an order naming no entity passed";
  } catch (const ReadError& error) {
    EXPECT_STREQ(error.what(), "a.dd:4:11: order names z, which no entity of domain d is");
  }
}
