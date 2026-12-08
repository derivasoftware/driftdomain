#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/store/StoreBase.hpp"

using drift::dd::store::Instance;
using drift::dd::store::Ojson;
using drift::dd::store::StoreBase;

class StoreOfTwo : public StoreBase {
 public:
  StoreOfTwo() {
    for (const char* name : {"b", "a"}) {
      Instance i;
      i.domain = "t";
      i.name = name;
      instances.push_back(i);
    }
    instances[1].file = "w.json";
    instances[1].line = 3;
    instances[1].located = true;
  }
};

TEST(TestStoreBase, ANameIsBareInItsOwnDomainAndAListOfThemIsSorted) {
  const StoreOfTwo s;
  EXPECT_EQ(s.shown(0, "t"), "b");
  EXPECT_EQ(s.shown(0, "u"), "t:b");
  EXPECT_EQ(s.shown(std::vector<int>{0, 1}, "t"), "a, b");
}

TEST(TestStoreBase, TheDocumentListsEachFindingOnceSortedAndLocatedWhereKnown) {
  StoreOfTwo s;
  s.report("W-X", "warning", 1, "located");
  s.report("W-X", "warning", 0, "loose");
  s.report("W-X", "warning", 0, "loose");
  EXPECT_EQ(s.document(),
            "{\n  \"findings\": [\n    {\n      \"code\": \"W-X\",\n      \"severity\": \"warning\",\n      \"subject\": \"t:b\",\n"
            "      \"message\": \"loose\"\n    },\n    {\n      \"code\": \"W-X\",\n      \"severity\": \"warning\",\n"
            "      \"subject\": \"t:a\",\n      \"message\": \"located\",\n      \"location\": {\n        \"file\": \"w.json\",\n"
            "        \"line\": 3\n      }\n    }\n  ]\n}\n");
}

TEST(TestStoreBase, AKeyChangedWhenTheLastTwoVersionsDifferOnIt) {
  StoreOfTwo s;
  s.instances[0].history = {Ojson{{"x", 1}}, Ojson{{"x", 2}, {"y", 0}}};
  EXPECT_TRUE(s.changed(0, "x"));
  EXPECT_TRUE(s.changed(0, "y"));
  EXPECT_FALSE(s.changed(0, "z"));
  EXPECT_FALSE(s.changed(1, "x"));  // no history
}

TEST(TestStoreBase, SetsCompareAsSetsAndNumbersAsJson) {
  EXPECT_TRUE(StoreBase::contains({1, 2}, 2));
  EXPECT_TRUE(StoreBase::same({2, 1, 1}, {1, 2}));
  EXPECT_EQ(StoreBase::number(1.5), "1.5");
}
