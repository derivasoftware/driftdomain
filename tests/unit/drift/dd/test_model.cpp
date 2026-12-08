#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/LoadError.hpp"

using namespace drift::dd;

TEST(TestModel, QualifiesABareNameByItsDomain) {
  EXPECT_EQ(Model::qualify("req", "d"), "d:req");
  EXPECT_EQ(Model::qualify("e:req", "d"), "e:req");
  EXPECT_TRUE(Model::isBase("static"));
  EXPECT_FALSE(Model::isBase("req"));
}

TEST(TestModel, FindsAKindAndItsDescent) {
  LoadedDomain loaded;
  const int req = loaded.model.findKind("req", loaded.model.domainId("d"));
  const int sub = loaded.model.kindId("d:sub");
  ASSERT_GE(req, 0);
  EXPECT_TRUE(loaded.model.isA(sub, req));
  EXPECT_FALSE(loaded.model.isA(req, sub));
  EXPECT_EQ(loaded.model.kindId("d:none"), -1);
}

TEST(TestModel, GivesAKindItsMergedMembersAndItsInverses) {
  LoadedDomain loaded;
  const int sub = loaded.model.kindId("d:sub");
  EXPECT_NE(loaded.model.attributeOf(sub, "status"), nullptr);
  EXPECT_NE(loaded.model.refOf(sub, "parent"), nullptr);
  EXPECT_TRUE(loaded.model.hasInverse(sub, "children"));
  EXPECT_EQ(loaded.model.attributeOf(sub, "none"), nullptr);
}

TEST(TestModel, RefusesAKindDeclaredTwice) {
  Model model;
  KindDecl kind;
  kind.qualified = "d:x";
  model.addKind(kind);
  EXPECT_THROW(model.addKind(kind), LoadError);
}

TEST(TestModel, FindsAnEnumInTheDomainAndATraitOutsideAny) {
  Model model;
  const int d = model.internDomain("d");
  model.domain(d).enums.push_back(model.addEnum({"level", {"a"}}));
  TraitDecl global;
  global.name = "named";
  const int t = model.addTrait(global);
  EXPECT_EQ(model.findEnum("level", -1, d), 0);
  EXPECT_EQ(model.findTrait("named", d), t);
  EXPECT_EQ(model.findTrait("e:named", d), -1);
}
