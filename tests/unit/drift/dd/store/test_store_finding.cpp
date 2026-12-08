#include <gtest/gtest.h>

#include "drift/dd/store/StoreFinding.hpp"

using drift::dd::store::StoreFinding;

TEST(TestStoreFinding, AnUnlocatedFindingComesFirstThenByFileLineAndCode) {
  const StoreFinding loose{"W-B", "warning", "t:a", "m", "", 0, false};
  const StoreFinding early{"W-Z", "warning", "t:a", "m", "a.json", 1, true};
  const StoreFinding late{"W-A", "warning", "t:a", "m", "a.json", 2, true};
  EXPECT_TRUE(StoreFinding::before(loose, early));
  EXPECT_TRUE(StoreFinding::before(early, late));
  EXPECT_FALSE(StoreFinding::before(late, early));
}

TEST(TestStoreFinding, TwoFindingsAreTheSameOnlyWithTheSameSeverity) {
  const StoreFinding a{"W-A", "warning", "t:a", "m", "f", 1, true};
  StoreFinding b = a;
  EXPECT_EQ(a, b);
  b.severity = "error";
  EXPECT_FALSE(a == b);
}
