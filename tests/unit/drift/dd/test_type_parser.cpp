#include <gtest/gtest.h>

#include "drift/dd/LoadError.hpp"
#include "drift/dd/TypeParser.hpp"

using namespace drift::dd;

class TestTypeParser : public ::testing::Test {
 protected:
  void SetUp() override {
    domain = model.internDomain("d");
    model.domain(domain).enums.push_back(model.addEnum({"status", {"draft"}}));
    model.domain(domain).types["label"] = "text";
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
  const FieldType t = parse("label");
  EXPECT_EQ(t.primitive, "text");
  EXPECT_EQ(t.text, "text");
}

TEST_F(TestTypeParser, ReadsATypeFamilyInsideAMapOrACollectionAsItsBase) {
  const FieldType m = parse("map<label, label>");
  EXPECT_EQ(m.form, FieldType::Form::Map);
  EXPECT_EQ(m.element, "text");
  EXPECT_EQ(m.text, "map<text, text>");
  const FieldType l = parse("list<label>");
  EXPECT_EQ(l.element, "text");
  EXPECT_EQ(l.text, "list<text>");
  EXPECT_EQ(parse("set<label>").text, "set<text>");
  EXPECT_EQ(parse("map<text,int>").text, "map<text,int>");  // no family: the text as written
}

TEST_F(TestTypeParser, ReadsAListOrSetOverAnEnum) {
  const FieldType s = parse("set<status>");
  EXPECT_EQ(s.form, FieldType::Form::Set);
  EXPECT_EQ(s.enumeration, 0);
  EXPECT_EQ(s.element, "status");
  EXPECT_EQ(parse("list<status>").enumeration, 0);
  EXPECT_EQ(parse("list<text>").enumeration, -1);
}

TEST_F(TestTypeParser, RefusesATypeItDoesNotKnow) {
  EXPECT_THROW(parse("money"), LoadError);
  EXPECT_THROW(parse(Json::parse(R"({"enum": "none"})")), LoadError);
  EXPECT_THROW(parse("list<req>"), LoadError);
  EXPECT_THROW(parse("map<text, list<int>>"), LoadError);
  EXPECT_THROW(parse("map<text, money>"), LoadError);  // neither a primitive nor a family
  EXPECT_THROW(parse(Json(3)), LoadError);
}
