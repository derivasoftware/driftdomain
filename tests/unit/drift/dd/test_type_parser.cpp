#include <gtest/gtest.h>

#include "drift/dd/LoadError.hpp"
#include "drift/dd/TypeParser.hpp"

using namespace drift::dd;

class TestTypeParser : public ::testing::Test {
 protected:
  void SetUp() override {
    domain = model.internDomain("d");
    model.domain(domain).enums.push_back(model.addEnum({"status", {"draft"}}));
    model.domain(domain).types["size"] = "text";
  }
  FieldType parse(const Json& written) const { return TypeParser(model).parse(written, -1, domain); }

  Model model;
  int domain = -1;
};

TEST_F(TestTypeParser, ReadsEachFormOfType) {
  EXPECT_EQ(parse("int").form, FieldType::Form::Primitive);
  EXPECT_EQ(parse(Json::parse(R"({"enum": "status"})")).enumeration, 0);
  EXPECT_EQ(parse("quantity<ms>").form, FieldType::Form::Quantity);
  EXPECT_EQ(parse("set<text>").element, "text");
  EXPECT_EQ(parse("list<map<text, int>>").element, "");
  EXPECT_EQ(parse("map<text, int>").element, "int");
}

TEST_F(TestTypeParser, ReadsATypeFamilyAsItsBase) {
  const FieldType t = parse("size");
  EXPECT_EQ(t.primitive, "text");
  EXPECT_EQ(t.text, "text");
}

TEST_F(TestTypeParser, RefusesATypeItDoesNotKnow) {
  EXPECT_THROW(parse("money"), LoadError);
  EXPECT_THROW(parse(Json::parse(R"({"enum": "none"})")), LoadError);
  EXPECT_THROW(parse("list<req>"), LoadError);
  EXPECT_THROW(parse("map<text, list<int>>"), LoadError);
  EXPECT_THROW(parse(Json(3)), LoadError);
}
