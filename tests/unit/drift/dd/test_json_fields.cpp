#include <gtest/gtest.h>

#include "drift/dd/JsonFields.hpp"
#include "drift/dd/LoadError.hpp"

using namespace drift::dd;

TEST(TestJsonFields, ReadsAFieldOfTheShapeItWants) {
  const Json o = Json::parse(R"({"name": "x", "list": [1]})");
  EXPECT_EQ(JsonFields::text(o, "name", "here"), "x");
  EXPECT_EQ(JsonFields::array(o, "list", "here").size(), 1u);
  EXPECT_TRUE(JsonFields::optionalArray(o, "none", "here").empty());
}

TEST(TestJsonFields, RefusesAMissingOrMisshapenFieldSayingWhere) {
  const Json o = Json::parse(R"({"name": 1})");
  try {
    JsonFields::text(o, "name", "entity d:x");
    FAIL();
  } catch (const LoadError& e) {
    EXPECT_STREQ(e.what(), "entity d:x: \"name\" is not a string");
  }
  EXPECT_THROW(JsonFields::member(o, "none", "here"), LoadError);
  EXPECT_THROW(JsonFields::array(o, "name", "here"), LoadError);
}

TEST(TestJsonFields, KnowsASeverityNameAndThePrimitives) {
  EXPECT_TRUE(JsonFields::isSeverity("coverage-gap"));
  EXPECT_FALSE(JsonFields::isSeverity("Error"));
  EXPECT_FALSE(JsonFields::isSeverity(""));
  EXPECT_TRUE(JsonFields::isPrimitive("duration"));
  EXPECT_FALSE(JsonFields::isPrimitive("label"));
}
