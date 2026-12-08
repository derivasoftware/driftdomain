#include <gtest/gtest.h>

#include "drift/dd/Absent.hpp"
#include "drift/dd/Value.hpp"

using drift::dd::Json;
using drift::dd::Value;

TEST(TestValue, ReadsALiteralByItsShape) {
  EXPECT_EQ(Value::literal(Json(true)).form, Value::Form::Bool);
  EXPECT_EQ(Value::literal(Json(2)).number, 2);
  EXPECT_EQ(Value::literal(Json("x")).text, "x");
  EXPECT_EQ(Value::literal(Json::array({1})).form, Value::Form::List);
  EXPECT_EQ(Value::literal(Json::object({{"from", "a"}})).form, Value::Form::List);
}

TEST(TestValue, ReadsANullLiteralAsAbsent) { EXPECT_THROW(Value::literal(Json(nullptr)), drift::dd::Absent); }

TEST(TestValue, HoldsAsABoolOrASetThatIsNotEmpty) {
  EXPECT_FALSE(Value::boolean(false).holds());
  EXPECT_FALSE(Value::ofSet({}).holds());
  EXPECT_TRUE(Value::ofSet({1}).holds());
  EXPECT_TRUE(Value::ofText("").holds());
}

TEST(TestValue, WritesAValueAsAMessageReadsIt) {
  EXPECT_EQ(Value::textOf(Json::array({"a", 1, true})), "a, 1, true");
  EXPECT_EQ(Value::textOf(Json(nullptr)), "");
  EXPECT_EQ(Value::textOf(Json(2.5)), "2.5");
}
