#include <gtest/gtest.h>

#include <string>

#include "LoadedDomain.hpp"
#include "drift/dd/HeldValues.hpp"

namespace {

/// d's box: a held language and a held size of another type on crate, which holds boxes too.
const std::string kDomain = R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
  {"name": "box", "parent": "static",
   "attributes": [{"name": "language", "type": "text", "optional": true, "held": true}],
   "refs": [{"name": "holds", "target": "box", "min": 0, "max": null, "base": "contains", "inverse": "in"},
            {"name": "crates", "target": "crate", "min": 0, "max": null, "base": "contains", "inverse": "crate-in"}]},
  {"name": "crate", "parent": "static",
   "attributes": [{"name": "language", "type": "int", "optional": true}],
   "refs": [{"name": "holds", "target": "box", "min": 0, "max": null, "base": "contains", "inverse": "in-crate"}]}]}]})";

const std::string kInstances = R"({"ir": "dd-ir/0", "instances": [
  {"kind": "d:box", "name": "top", "attributes": {"language": "cobol"}, "refs": {"holds": ["mid"], "crates": ["c"]}},
  {"kind": "d:box", "name": "mid", "attributes": {}, "refs": {"holds": ["leaf"]}},
  {"kind": "d:box", "name": "leaf", "attributes": {}},
  {"kind": "d:crate", "name": "c", "attributes": {"language": 7}, "refs": {"holds": ["boxed"]}},
  {"kind": "d:box", "name": "boxed", "attributes": {}},
  {"kind": "d:box", "name": "own", "attributes": {"language": "go"}, "refs": {"holds": ["a"]}},
  {"kind": "d:box", "name": "a", "attributes": {}, "refs": {"holds": ["b"]}},
  {"kind": "d:box", "name": "b", "attributes": {}, "refs": {"holds": ["a"]}},
  {"kind": "d:box", "name": "lone", "attributes": {}}]})";

class Held {
 public:
  Held() : loaded(kDomain, kInstances) { drift::dd::HeldValues(loaded.model, loaded.workspace).run(); }
  /// The language an instance has after the pass; "" when none.
  std::string language(const std::string& name) {
    const auto& values = loaded.workspace.instance(loaded.id(name)).values;
    const auto it = values.find("language");
    return it == values.end() || !it->second.is_string() ? "" : it->second.get<std::string>();
  }
  LoadedDomain loaded;
};

}  // namespace

TEST(TestHeldValues, AnInstanceThatWritesNoneHoldsItsNearestWritersValue) {
  Held held;
  EXPECT_EQ(held.language("mid"), "cobol");
  EXPECT_EQ(held.language("leaf"), "cobol");
  EXPECT_EQ(held.language("own"), "go");
}

TEST(TestHeldValues, AContainerOfAnotherTypeIsPassedThrough) {
  Held held;
  EXPECT_EQ(held.language("boxed"), "cobol");  // c's 7 is an int: not copied by name alone
}

TEST(TestHeldValues, TheHeldValueIsNotWritten) {
  Held held;
  EXPECT_FALSE(held.loaded.workspace.instance(held.loaded.id("mid")).attributes.contains("language"));
}

TEST(TestHeldValues, ACycleBelowAWriterHoldsItsValueAndALoneInstanceHoldsNone) {
  Held held;
  EXPECT_EQ(held.language("a"), "go");  // own holds a; a and b hold each other below it
  EXPECT_EQ(held.language("b"), "go");
  EXPECT_EQ(held.language("lone"), "");
}
