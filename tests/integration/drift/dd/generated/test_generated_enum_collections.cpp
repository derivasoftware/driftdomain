// The store generated from a domain whose attributes hold an enum's values in a set and in a list (DS-1382,
// REQ-01810-1): tests/fixtures/enum-collections. Its structs hold the enum itself; its checks find what dd's engine finds,
// byte for byte; its values are written in one order, and one the enum does not hold is refused, named.
#include <gtest/gtest.h>

#include <optional>
#include <set>
#include <sstream>
#include <string>
#include <type_traits>
#include <vector>

#include "dd_store.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "crates.h"
#include "crates/crate.hpp"
#include "crates/text_.hpp"
#include "support/EngineCheck.hpp"

using drift::dd::store::EnumSet;
using drift::dd::store::Ojson;
using crates::mark;

static_assert(std::is_same_v<decltype(crates::crate::marks), EnumSet<mark>>);
static_assert(std::is_same_v<decltype(crates::crate::route), std::vector<mark>>);
static_assert(!std::is_convertible_v<const char*, mark> && crates::text(mark::hand_made) == "hand-made");

// an entity called text has the name every face gives it, apart from the function, and its attribute called so its own (DS-1392)
static_assert(std::is_same_v<decltype(crates::text_::text), std::optional<std::string>>);

class TestGeneratedEnumCollections : public ::testing::Test {
 protected:
  void SetUp() override { ASSERT_EQ(crates_create(store, CRATES_KIND_crate, "one", 3, &one), CRATES_OK); }
  void TearDown() override { crates_close(store); }

  crates_status set(crates_field field, const std::string& json) { return crates_set_json(store, one, field, json.data(), json.size()); }
  std::string json(crates_field field) {
    crates_text out{};
    EXPECT_EQ(crates_get_json(store, one, field, &out), CRATES_OK) << crates_error(store);
    return std::string(out.data, out.size);
  }

  crates_store* store = crates_open();
  crates_entity one = 0;
};

TEST_F(TestGeneratedEnumCollections, FindsWhatTheEngineFinds) {
  const std::string domain = DD_CRATES "/crates.dd", instances = DD_CRATES "/crates.instances.dd";
  std::ostringstream engine, err;
  support::EngineCheck::run({domain, instances}, engine, err);
  EXPECT_EQ(err.str(), "");
  dd_generated::Store generated;
  generated.load(Ojson::parse(drift::dd::InstanceReader::document(instances, "crates").dump()));
  generated.check();
  EXPECT_EQ(generated.document(), engine.str());
  std::set<std::string> codes;
  const Ojson said = Ojson::parse(engine.str());
  for (const auto& f : said.at("findings")) codes.insert(f.at("code").get<std::string>());
  // every code is found, so none is equal for finding nothing
  EXPECT_EQ(codes, (std::set<std::string>{"E-ATTR-TYPE", "W-SHOWN", "W-EACH", "W-NAMED", "W-MAIN", "W-EITHER", "W-ROUTE", "W-SHARED",
                                          "W-SAME", "W-MANY", "W-OUTSIDE"}));
}

TEST_F(TestGeneratedEnumCollections, ASetIsWrittenInTheOrderOfItsTextsWhateverTheOrderGiven) {
  for (const char* given : {R"(["urgent", "cold", "hand-made", "cold"])", R"(["hand-made", "urgent", "cold"])"}) {
    ASSERT_EQ(set(CRATES_FIELD_marks, given), CRATES_OK) << crates_error(store);
    EXPECT_EQ(json(CRATES_FIELD_marks), R"(["cold","hand-made","urgent"])");
  }
  crates_text text{};
  ASSERT_EQ(crates_item_text(store, one, CRATES_FIELD_marks, 1, &text), CRATES_OK);
  EXPECT_STREQ(text.data, "hand-made");
  crates_value value{};
  ASSERT_EQ(crates_get(store, one, CRATES_FIELD_marks, &value), CRATES_OK);
  ASSERT_EQ(value.size, 3u);
  EXPECT_STREQ(value.as.items[2].as.text, "urgent");
  // a list keeps its own, and its default
  EXPECT_EQ(json(CRATES_FIELD_route), R"(["gift","cold"])");
}

TEST_F(TestGeneratedEnumCollections, AValueTheEnumDoesNotHoldIsRefusedNamedAndChangesNothing) {
  const std::string none = ": \"lost\" is none of urgent, hand-made, cold, gift";
  ASSERT_EQ(set(CRATES_FIELD_marks, R"(["gift"])"), CRATES_OK);
  EXPECT_EQ(set(CRATES_FIELD_marks, R"(["cold", "lost"])"), CRATES_E_TYPE);
  EXPECT_EQ(crates_error(store), "one.marks is not a set<mark>" + none);
  EXPECT_EQ(json(CRATES_FIELD_marks), R"(["gift"])");
  EXPECT_EQ(set(CRATES_FIELD_route, R"(["lost"])"), CRATES_E_TYPE);
  EXPECT_EQ(crates_error(store), "one.route is not a list<mark>" + none);
  EXPECT_EQ(set(CRATES_FIELD_main, R"("lost")"), CRATES_E_TYPE);
  EXPECT_EQ(crates_error(store), "one.main is not a mark" + none);
  EXPECT_EQ(set(CRATES_FIELD_marks, R"("gift")"), CRATES_E_TYPE);  // no set, though the enum holds it
  EXPECT_STREQ(crates_error(store), "one.marks is not a set<mark>");
}

TEST_F(TestGeneratedEnumCollections, AnImageAndACopyHoldTheSame) {
  ASSERT_EQ(set(CRATES_FIELD_marks, R"(["urgent", "cold"])"), CRATES_OK);
  crates_text image{};
  ASSERT_EQ(crates_save(store, &image), CRATES_OK);
  crates_store* others[] = {crates_copy(store), crates_open()};
  ASSERT_EQ(crates_restore(others[1], image.data, image.size), CRATES_OK) << crates_error(others[1]);
  for (crates_store* other : others) {
    crates_text marks{};
    EXPECT_EQ(crates_get_json(other, one, CRATES_FIELD_marks, &marks), CRATES_OK);
    EXPECT_STREQ(marks.data, R"(["cold","urgent"])");
    crates_close(other);
  }
}
