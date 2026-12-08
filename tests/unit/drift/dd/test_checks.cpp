// The checks every domain has: value types and the free checks over instances (DS-598).
#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/ValueCheck.hpp"

using namespace drift::dd;

TEST(TestValueCheck, ChecksAPrimitiveByItsShape) {
  EXPECT_TRUE(ValueCheck::primitive("date", Json("2026-12-08")));
  EXPECT_FALSE(ValueCheck::primitive("date", Json("08/12/2026")));
  EXPECT_TRUE(ValueCheck::primitive("float", Json(1)));
  EXPECT_FALSE(ValueCheck::primitive("int", Json(1.5)));
}

TEST(TestValueCheck, ChecksACollectionOverItsElement) {
  Model model;
  FieldType list;
  list.form = FieldType::Form::List;
  list.element = "int";
  EXPECT_TRUE(ValueCheck::fits(model, list, Json::array({1, 2})));
  EXPECT_FALSE(ValueCheck::fits(model, list, Json::array({"a"})));
  FieldType map;
  map.form = FieldType::Form::Map;
  map.element = "text";
  EXPECT_FALSE(ValueCheck::fits(model, map, Json::object({{"k", 1}})));
}

TEST(TestValueCheck, ChecksACollectionOverAnEnumByItsValues) {
  Model model;
  FieldType set;
  set.form = FieldType::Form::Set;
  set.element = "status";
  set.enumeration = model.addEnum({"status", {"draft", "approved"}});
  EXPECT_TRUE(ValueCheck::fits(model, set, Json::array({"draft", "approved"})));
  EXPECT_FALSE(ValueCheck::fits(model, set, Json::array({"draft", "gone"})));
  EXPECT_FALSE(ValueCheck::fits(model, set, Json::array({1})));
}

class TestFreeChecks : public ::testing::Test {
 protected:
  static std::string codes(const std::string& instances) {
    LoadedDomain loaded(LoadedDomain::ir(), instances);
    std::string out;
    for (const Reported& r : loaded.findings->sorted()) out += r.finding.code + " ";
    return out;
  }
};

TEST_F(TestFreeChecks, FindNothingInAWellWrittenWorkspace) {
  LoadedDomain loaded;
  EXPECT_TRUE(loaded.findings->sorted().empty());
  EXPECT_EQ(loaded.workspace.instance(loaded.id("R2")).values.at("tags"), Json::array());  // the default
}

TEST_F(TestFreeChecks, ReportEachBreachByItsCode) {
  EXPECT_EQ(codes(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:none", "name": "R1"}]})"), "E-KIND-UNKNOWN ");
  EXPECT_EQ(codes(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:req", "name": "x", "attributes": {"status": "draft"}}]})"), "E-NAME-PATTERN ");
  EXPECT_EQ(codes(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:req", "name": "R1"}]})"), "E-ATTR-MISSING ");
  EXPECT_EQ(codes(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:req", "name": "R1", "attributes": {"status": "x"}}]})"), "E-ATTR-TYPE ");
  EXPECT_EQ(codes(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:req", "name": "R1", "attributes": {"status": "draft", "z": 1}}]})"),
            "E-ATTR-UNKNOWN ");
  EXPECT_EQ(codes(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:req", "name": "R1", "attributes": {"status": "draft"}, "refs": {"parent": ["A", "B"]}}]})"),
            "E-MULTIPLICITY N-REF-OPEN N-REF-OPEN ");
}

TEST_F(TestFreeChecks, RefuseARefToAnInstanceOfAnotherKind) {
  LoadedDomain loaded(LoadedDomain::ir(), R"({"ir": "dd-ir/0", "instances": [
    {"kind": "d:req", "name": "R1", "attributes": {"status": "draft"}, "refs": {"parent": ["X"]}}, {"kind": "d:other", "name": "X"}]})");
  std::string out;
  for (const Reported& r : loaded.findings->sorted()) out += r.finding.code + " ";
  EXPECT_EQ(out, "E-KIND-UNKNOWN E-REF-KIND ");
}
