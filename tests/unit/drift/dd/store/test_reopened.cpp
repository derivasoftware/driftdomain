#include <gtest/gtest.h>

#include "drift/dd/store/Reopened.hpp"

TEST(TestReopened, SaysWhichInstanceWhichAttributeAndWhy) {
  const drift::dd::store::Reopened twice{3, "status", "x writes status as open and as paid"};
  EXPECT_EQ(twice.id, 3);
  EXPECT_EQ(twice.attribute, "status");
  EXPECT_EQ(twice.message, "x writes status as open and as paid");
}
