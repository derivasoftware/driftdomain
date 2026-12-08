#include <gtest/gtest.h>

#include "drift/dd/store/Skip.hpp"

using drift::dd::store::Skip;

TEST(TestSkip, IsThrownAndCaughtAsItsOwnType) { EXPECT_THROW(throw Skip{}, Skip); }
