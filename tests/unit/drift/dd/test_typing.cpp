// The static typing of a loaded model's expressions (DS-598).
#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/CallTyper.hpp"
#include "drift/dd/ExpressionTyper.hpp"
#include "drift/dd/LoadError.hpp"

using namespace drift::dd;

class TestExpressionTyper : public ::testing::Test {
 protected:
  StaticType type(const std::string& expr) {
    TypingScope scope;
    scope.kind = loaded.model.kindId("d:req");
    return ExpressionTyper(loaded.model).typeOf(Json::parse(expr), scope, "here");
  }
  LoadedDomain loaded;
};

TEST_F(TestExpressionTyper, TypesAPathByWhatTheKindDeclares) {
  EXPECT_EQ(type(R"({"path": ["status"]})").form, StaticType::Form::Enum);
  EXPECT_EQ(type(R"({"path": ["n"]})").form, StaticType::Form::Number);
  EXPECT_EQ(type(R"({"path": ["parent"]})").form, StaticType::Form::Set);
  EXPECT_EQ(type(R"({"path": ["children"]})").form, StaticType::Form::Set);
  EXPECT_EQ(type(R"({"path": ["name"]})").form, StaticType::Form::Text);
}

TEST_F(TestExpressionTyper, RefusesAnEnumValueItsEnumLacks) {
  EXPECT_NO_THROW(type(R"({"op": "==", "l": {"path": ["status"]}, "r": {"enum": "draft"}})"));
  EXPECT_THROW(type(R"({"op": "==", "l": {"path": ["status"]}, "r": {"enum": "frozen"}})"), LoadError);
}

TEST_F(TestExpressionTyper, RefusesAnOrderOverASetAndAnUnknownNode) {
  EXPECT_THROW(type(R"({"op": "<", "l": {"path": ["parent"]}, "r": {"lit": 1}})"), LoadError);
  EXPECT_THROW(type(R"({"op": "xor", "l": {"lit": 1}, "r": {"lit": 1}})"), LoadError);
  EXPECT_THROW(type(R"({"what": 1})"), LoadError);
  EXPECT_THROW(type(R"({"quant": "any", "var": "x", "entity": "req"})"), LoadError);
}

class TestCallTyper : public TestExpressionTyper {};

TEST_F(TestCallTyper, TypesACallByItsName) {
  EXPECT_EQ(type(R"({"call": "count", "args": [{"path": ["parent"]}]})").form, StaticType::Form::Number);
  EXPECT_EQ(type(R"({"call": "names", "args": [{"path": ["parent"]}]})").form, StaticType::Form::List);
  EXPECT_EQ(type(R"({"call": "base", "args": [{"path": ["name"]}]})").form, StaticType::Form::Text);
}

TEST_F(TestCallTyper, RefusesAnUnknownCallAndTheWrongArguments) {
  EXPECT_THROW(type(R"({"call": "frobnicate", "args": []})"), LoadError);
  EXPECT_THROW(type(R"({"call": "count", "args": []})"), LoadError);
  EXPECT_THROW(type(R"({"call": "matches", "args": [{"path": ["name"]}, {"path": ["name"]}]})"), LoadError);
  EXPECT_THROW(type(R"({"call": "intersects", "args": [{"lit": 1}, {"path": ["parent"]}]})"), LoadError);
  EXPECT_THROW(type(R"({"call": "count"})"), LoadError);
}

// a set has no order a reader can see: first and rest over one are refused, as the generator refuses them (DS-1056)
TEST_F(TestCallTyper, RefusesFirstAndRestOfASet) {
  EXPECT_THROW(type(R"({"call": "first", "args": [{"path": ["parent"]}]})"), LoadError);
  EXPECT_THROW(type(R"({"call": "rest", "args": [{"path": ["children"]}]})"), LoadError);
  EXPECT_NO_THROW(type(R"({"call": "first", "args": [{"call": "names", "args": [{"path": ["parent"]}]}]})"));
}

// outside takes an attribute typed an enum or a list or set of one (DS-1109): a text, a number or a ref is refused
TEST_F(TestCallTyper, TypesOutsideOverAnEnumAttributeAndRefusesAnyOther) {
  EXPECT_EQ(type(R"({"call": "outside", "args": [{"path": ["status"]}]})").form, StaticType::Form::List);
  EXPECT_THROW(type(R"({"call": "outside", "args": [{"path": ["tags"]}]})"), LoadError);
  EXPECT_THROW(type(R"({"call": "outside", "args": [{"path": ["n"]}]})"), LoadError);
  EXPECT_THROW(type(R"({"call": "outside", "args": [{"path": ["parent"]}]})"), LoadError);
  EXPECT_THROW(type(R"({"call": "outside", "args": [{"lit": "status"}]})"), LoadError);
  EXPECT_THROW(type(R"({"call": "outside", "args": []})"), LoadError);
}
