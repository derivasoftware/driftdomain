// The cycle walk keys its nodes by instance, not by name, as driftspec's StructureCheck keys it by id (DS-1055): two
// instances of one name, a class and an interface (one kind and one name are one instance, reopened), are two nodes.
// tests/fixtures/engine/cycles-ids: A and B a cycle, as ever; a class Point inheriting nothing, an interface Point
// inheriting Line, and Line inheriting Point, which names the class: no cycle; Q and R a cycle, beside an interface Q.
// Keyed by name, the walk fused the two Points into one node and gave a false cycle, Line derives from Point.
#include <gtest/gtest.h>

#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/store/Cycles.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

namespace {

std::vector<std::string> messages(const std::string& document) {
  std::vector<std::string> out;
  const drift::dd::Json parsed = drift::dd::Json::parse(document);
  for (const auto& f : parsed.at("findings")) out.push_back(f.at("message").get<std::string>());
  return out;
}

class StoreOfClasses : public drift::dd::store::StoreBase {
 public:
  drift::dd::store::Relation inherits;
  explicit StoreOfClasses(const std::vector<std::string>& names) {
    for (const std::string& n : names) {
      drift::dd::store::Instance i;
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

}  // namespace

TEST(TestCyclesById, DdCheckWalksTwoInstancesOfOneNameAsTwoNodes) {
  const fs::path dir(DD_ENGINE_FIXTURES);
  std::ostringstream out;
  std::ostringstream err;
  support::EngineCheck::run({(dir / "cycles-ids.ir.json").string(), (dir / "cycles-ids.instances.json").string()}, out, err);
  EXPECT_EQ(messages(out.str()),
            (std::vector<std::string>{"a cycle: A derives from B derives from A", "a cycle: Q derives from R derives from Q"}))
      << err.str();
}

TEST(TestCyclesById, TheGeneratedStoresWalkKeysItsNodesByInstanceToo) {
  StoreOfClasses s({"A", "B", "Point", "Point", "Line"});
  s.derive(0, 1);
  s.derive(1, 0);
  s.derive(3, 4);  // the second Point -> Line
  s.derive(4, 2);  // Line -> the first Point, which inherits nothing
  s.inherits.settle();
  const std::vector<drift::dd::store::Group> found = drift::dd::store::Cycles(s).of({0, 1, 2, 3, 4}, s.inherits, "inherits");
  ASSERT_EQ(found.size(), 1u);
  EXPECT_EQ(found[0].names, (std::vector<std::string>{"A", "B", "A"}));
  EXPECT_EQ(found[0].at, 0);
}
