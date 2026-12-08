#include <gtest/gtest.h>

#include <string>
#include <vector>

#include "drift/dd/store/Cycles.hpp"

using drift::dd::store::Cycles;
using drift::dd::store::Group;
using drift::dd::store::Instance;
using drift::dd::store::Relation;
using drift::dd::store::StoreBase;

class StoreOfClasses : public StoreBase {
 public:
  Relation inherits;
  explicit StoreOfClasses(const std::vector<std::string>& names) {
    for (const std::string& n : names) {
      Instance i;
      i.domain = "t";
      i.name = n;
      instances.push_back(i);
    }
  }
  void derive(int from, int to) {
    instances[static_cast<std::size_t>(from)].written["inherits"].push_back(instances[static_cast<std::size_t>(to)].name);
    inherits.add(from, to);
  }
};

TEST(TestCycles, EachCycleOnceFromTheFirstNameOnItTheStartWrittenAgainAtTheEnd) {
  StoreOfClasses s({"c", "a", "b", "d"});
  s.derive(1, 2);  // a -> b
  s.derive(2, 0);  // b -> c
  s.derive(0, 1);  // c -> a
  s.derive(3, 3);  // d -> d: an instance naming itself is no edge
  s.inherits.settle();
  const std::vector<Group> found = Cycles(s).of({0, 1, 2, 3}, s.inherits, "inherits");
  ASSERT_EQ(found.size(), 1u);
  EXPECT_EQ(found[0].names, (std::vector<std::string>{"a", "b", "c", "a"}));
  EXPECT_EQ(found[0].at, 1);
  EXPECT_TRUE(found[0].ids.empty());
}

TEST(TestCycles, ANameTheRefDidNotResolveToTheTargetIsNoEdge) {
  StoreOfClasses s({"a", "b"});
  s.derive(0, 1);
  s.instances[1].written["inherits"].push_back("elsewhere");
  s.inherits.add(1, 0);  // resolved, but b wrote another name
  s.inherits.settle();
  EXPECT_TRUE(Cycles(s).of({0, 1}, s.inherits, "inherits").empty());
}
