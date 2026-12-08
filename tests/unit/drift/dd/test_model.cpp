#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/LoadError.hpp"

#include <string>
#include <vector>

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

namespace {
/// d:a with d:b under it, and d:c apart: three kinds for a ref to name.
Model threeKinds() {
  Model model;
  model.internDomain("d");
  for (const char* name : {"a", "b", "c"}) {
    KindDecl kind;
    kind.qualified = std::string("d:") + name;
    kind.name = name;
    kind.domain = 0;
    model.addKind(kind);
  }
  model.kind(1).parent = 0;
  return model;
}

RefDecl naming(const std::vector<int>& kinds) {
  RefDecl ref;
  for (const int kind : kinds) {
    if (!ref.targets.empty()) ref.targetText += '|';
    RefTarget t;
    t.kind = kind;
    t.from = ref.targetText.size();
    ref.targetText += kind < 0 ? std::string("e:open") : std::string("d:") + "abc"[kind];
    t.size = ref.targetText.size() - t.from;
    ref.targets.push_back(t);
  }
  return ref;
}
}  // namespace

TEST(TestModel, AcceptsAnInstanceOfAnyKindARefNames) {
  const Model model = threeKinds();
  const RefDecl ac = naming({0, 2});
  EXPECT_TRUE(model.accepts(ac, 0));
  EXPECT_TRUE(model.accepts(ac, 1));  // b descends from a
  EXPECT_TRUE(model.accepts(ac, 2));
  EXPECT_FALSE(model.accepts(naming({2}), 0));
  EXPECT_FALSE(model.accepts(ac, -1));  // an instance of no loaded kind
}

TEST(TestModel, AcceptsAnyInstanceForAnyKindOrAnOpenKind) {
  const Model model = threeKinds();
  RefDecl any;
  any.anyKind = true;
  EXPECT_TRUE(model.accepts(any, 2));
  EXPECT_TRUE(model.accepts(naming({2, -1}), 0));  // one named kind's domain is not loaded: nothing can refuse
}

TEST(TestModel, SaysWhetherAKindIsANamedKindOrDescendsFromOne) {
  const Model model = threeKinds();
  EXPECT_TRUE(model.targets(naming({0, -1}), 1));
  EXPECT_FALSE(model.targets(naming({2, -1}), 0));
}

TEST(TestModel, ResolvesOnlyTheNamedKindsNotYetFound) {
  const Model model = threeKinds();
  RefDecl ref = naming({-1, 0, -1});
  ref.targetText = "d:c|d:a|d:none";
  ref.targets[0].size = 3;
  ref.targets[1].from = 4;
  ref.targets[2].from = 8;
  ref.targets[2].size = 6;
  model.resolveTargets(ref, 0);
  EXPECT_EQ(ref.targets[0].kind, 2);
  EXPECT_EQ(ref.targets[1].kind, 0);
  EXPECT_EQ(ref.targets[2].kind, -1);
}

TEST(TestModel, GivesAVariableBoundOverAUnionRefACodeForThatRef) {
  Model model = threeKinds();
  RefDecl one = naming({2});
  one.name = "one";
  RefDecl two = naming({0, 2});
  two.name = "two";
  model.kind(2).refs = {model.addRef(one), model.addRef(two)};
  EXPECT_EQ(model.boundOver(2, "one"), -1);  // one kind: an element, as before
  const int code = model.boundOver(2, "two");
  ASSERT_LT(code, -1);
  ASSERT_NE(model.unionRef(code), nullptr);
  EXPECT_EQ(model.unionRef(code)->name, "two");
  EXPECT_EQ(model.boundOver(-1, "two"), -1);
  EXPECT_EQ(model.unionRef(-1), nullptr);
  EXPECT_EQ(model.unionRef(0), nullptr);
}
