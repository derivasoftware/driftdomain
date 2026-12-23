#include <gtest/gtest.h>

#include "drift/dd/IrLoader.hpp"
#include "drift/dd/OneName.hpp"
#include "drift/dd/Reader.hpp"

using drift::dd::IrLoader;
using drift::dd::Model;
using drift::dd::OneName;
using drift::dd::Reader;

namespace {

std::vector<drift::dd::DomainError> of(const std::vector<std::pair<std::string, std::string>>& files) {
  Model model;
  IrLoader(model).declare(Reader::documentOf(files));
  return OneName::of(model);
}

}  // namespace

TEST(TestOneName, EachPairIsSaidOnceAtTheLaterNamingTheEarlierAndItsPlace) {
  const auto found =
      of({{"a.dd", "domain a {\n  entity item : static { attribute x: int? attribute x_: int? }\n  entity box : item { }\n}\n"},
          {"b.dd", "domain b {\n  entity Item : static { }\n}\n"}});
  ASSERT_EQ(found.size(), 2u);
  EXPECT_EQ(found[0].location.file, "b.dd");
  EXPECT_EQ(found[0].said,
            "one-name: entity b:Item and entity a:item (a.dd:2) are Item and item, too alike, in the generated code; rename one");
  EXPECT_EQ(found[1].location.line, 2);
  EXPECT_EQ(found[1].said, "one-name: attribute x_ and attribute x (a.dd:2) are x_ and x, too alike, in the generated code; rename one");
}

TEST(TestOneName, ATraitsEnumIsOneInEveryEntityThatUsesTheTraitAndMeetsADomains) {
  const std::string trait =
      "domain a {\n  trait kept { enum state { on } attribute at: state? }\n  entity x : static { trait kept }\n  entity y : static { "
      "trait kept }\n";
  EXPECT_TRUE(of({{"a.dd", trait + "}\n"}}).empty());
  const auto found = of({{"a.dd", trait + "  enum state { off }\n}\n"}});
  ASSERT_EQ(found.size(), 1u);
  EXPECT_NE(found[0].said.find("enum state of trait kept"), std::string::npos) << found[0].said;
}
