#include <gtest/gtest.h>

#include "drift/dd/DomainCheck.hpp"
#include "drift/dd/Reader.hpp"

using drift::dd::DomainCheck;
using drift::dd::Reader;

TEST(TestDomainCheck, SaysEachNameNoKindHasAndNothingOfWhatItHas) {
  const std::string open = "domain d {\n  entity o : static { attribute n: int }\n";
  EXPECT_TRUE(DomainCheck::of(Reader::documentOf({{"a.dd", open + "  diagnostic W : warning { for o x never x.n > 1 message \"m\" }\n}\n"}})).empty());
  const auto said = DomainCheck::of(Reader::documentOf(
      {{"a.dd", open + "  diagnostic W : warning { for o x never x.m > 1 message \"m\" }\n  diagnostic V : warning { for o x never x.k > 1 message \"m\" }\n}\n"}}));
  ASSERT_EQ(said.size(), 2u);
  EXPECT_EQ(said[0].rfind("a.dd:3: ", 0), 0u) << said[0];
  EXPECT_EQ(said[1].rfind("a.dd:4: ", 0), 0u) << said[1];
}
