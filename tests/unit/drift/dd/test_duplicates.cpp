#include <gtest/gtest.h>

#include "ParsedDd.hpp"
#include "drift/dd/Duplicates.hpp"
#include "drift/dd/ReadError.hpp"

using drift::dd::Duplicates;
using drift::dd::ReadError;

/// Two entities of one name in two modules are two; in one module, across two files, they are reported at both places.
TEST(TestDuplicates, ReportsANameDeclaredTwiceAtBothPlaces) {
  ParsedDd parsed;
  EXPECT_NO_THROW(
      Duplicates::check(parsed.trees({{"a.dd", "domain d {\n  module m {\n    entity a {\n    }\n  }\n  entity a {\n  }\n}\n"}})));
  try {
    Duplicates::check(parsed.trees({{"a.dd", "domain d {\n  entity a {\n  }\n}\n"}, {"b.dd", "domain d {\n  entity a {\n  }\n}\n"}}));
    ADD_FAILURE() << "a name declared twice passed";
  } catch (const ReadError& error) {
    EXPECT_STREQ(error.what(),
                 "b.dd:2:10: duplicate entity a in domain d; first declared at a.dd:2:10\n"
                 "a.dd:2:10: entity a in domain d declared again at b.dd:2:10");
  }
}

/// A words entry written twice for one key is a duplicate, as a top trait is.
TEST(TestDuplicates, ReportsAnEntryAndATopTraitWrittenTwice) {
  ParsedDd parsed;
  EXPECT_THROW(Duplicates::check(parsed.trees({{"a.dd", "domain d {\n  words {\n    a: \"x\"\n    a: \"y\"\n  }\n}\n"}})), ReadError);
  EXPECT_THROW(Duplicates::check(parsed.trees({{"a.dd", "trait t {\n}\ntrait t {\n}\n"}})), ReadError);
}
