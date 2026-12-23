// A field of a struct read and written whatever its type (DS-1363).
#include <gtest/gtest.h>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

#include "drift/dd/store/Field.hpp"

using drift::dd::store::FieldOf;
using drift::dd::store::Ojson;
using drift::dd::store::Scalar;

enum class Light { red, green };
static std::string_view text(Light value) { return value == Light::red ? "red" : "green"; }

static bool light(const Ojson& j, Light& out) {
  if (j != "red" && j != "green") return false;
  out = j == "red" ? Light::red : Light::green;
  return true;
}
template <class T>
static bool plain(const Ojson& j, T& out) {
  try {
    out = j.get<T>();
  } catch (const nlohmann::json::exception&) {
    return false;
  }
  return true;
}

TEST(TestFieldOf, AnEnumIsReadAsItsValuesTextAndWrittenThroughItsParse) {
  const FieldOf<std::optional<Light>, Light, light> type("light", {"red", "green"});
  std::optional<Light> member;
  EXPECT_FALSE(type.write(&member, "blue"));
  EXPECT_FALSE(member.has_value());  // refused: as it was
  ASSERT_TRUE(type.write(&member, "green"));
  EXPECT_EQ(std::get<std::string_view>(type.value(&member)), "green");
  EXPECT_EQ(type.json(&member), "green");
  EXPECT_FALSE(type.collection());
  EXPECT_EQ(type.outside("blue"), ": \"blue\" is none of red, green");
  EXPECT_EQ(type.outside(3), "");  // no text at all: its type says enough
  const std::optional<Light> none;
  type.copy(&member, &none);
  EXPECT_FALSE(member.has_value());
}

TEST(TestFieldOf, AMapGivesItsMembersInKeyOrderWithTheirKeys) {
  using Map = std::map<std::string, std::int64_t>;
  const FieldOf<Map, Map, plain<Map>> type("map<text, int>", {});
  Map member;
  ASSERT_TRUE(type.write(&member, Ojson{{"b", 2}, {"a", 1}}));
  EXPECT_TRUE(type.collection());
  EXPECT_EQ(type.size(&member), 2u);
  EXPECT_EQ(type.key(&member, 0), "a");
  EXPECT_EQ(std::get<std::int64_t>(type.item(&member, 1)), 2);
  EXPECT_EQ(type.itemJson(&member, 1), 2);
  EXPECT_TRUE(std::holds_alternative<std::monostate>(type.value(&member)));  // no scalar
}

TEST(TestFieldOf, AListOfBoolsAndOneOfRecordsGiveTheirMembersToo) {
  using Bits = std::vector<bool>;
  const FieldOf<Bits, Bits, plain<Bits>> bits("list<bool>", {});
  Bits on{false, true};
  EXPECT_TRUE(std::get<bool>(bits.item(&on, 1)));
  EXPECT_EQ(bits.itemJson(&on, 0), false);
  using Records = std::vector<Ojson>;
  const FieldOf<Records, Records, plain<Records>> records("list<map<text, text>>", {});
  Records rows{Ojson{{"from", "a"}}};
  EXPECT_TRUE(std::holds_alternative<std::monostate>(records.item(&rows, 0)));
  EXPECT_EQ(records.itemJson(&rows, 0).dump(), R"({"from":"a"})");
}

TEST(TestField, OneOfNoTypeIsNone) {
  EXPECT_FALSE(static_cast<bool>(drift::dd::store::Field{}));
  const FieldOf<std::string, std::string, plain<std::string>> type("text", {});
  std::string member = "a";
  EXPECT_TRUE(static_cast<bool>(drift::dd::store::Field{&type, &member}));
}

TEST(TestFieldOf, AValueIsGivenWholeWithItsTextsWhereTheMemberHasThem) {
  using drift::dd::store::Datum;
  drift::dd::store::Room room;
  Datum out{};
  const FieldOf<std::optional<Light>, Light, light> lights("light", {"red", "green"});
  const std::optional<Light> green = Light::green;
  lights.give(&green, out, room);
  EXPECT_EQ(std::string_view(out.as.text, out.size), "green");
  using Texts = std::vector<std::string>;
  const FieldOf<Texts, Texts, plain<Texts>> texts("list<text>", {});
  const Texts two{"a", std::string("b\0c", 3)};
  texts.give(&two, out, room);
  ASSERT_EQ(out.type, Datum::List);
  ASSERT_EQ(out.size, 2u);
  EXPECT_EQ(out.as.items[1].as.text, two[1].data());
  EXPECT_EQ(out.as.items[1].size, 3u);
  using Map = std::map<std::string, double>;
  const FieldOf<Map, Map, plain<Map>> maps("map<text, float>", {});
  const Map prices{{"b", 2.5}, {"a", 1}};
  maps.give(&prices, out, room);
  ASSERT_EQ(out.type, Datum::Map);
  ASSERT_EQ(out.size, 2u);
  EXPECT_EQ(std::string_view(out.as.items[2].as.text), "b");
  EXPECT_EQ(out.as.items[3].as.real, 2.5);
}
