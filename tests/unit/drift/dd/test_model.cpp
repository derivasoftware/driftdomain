#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/LoadError.hpp"

#include <string>
#include <vector>

using namespace drift::dd;

TEST(TestModel, QualifiesABareNameByItsDomain) {
  EXPECT_EQ(Model::qualify("req", "d"), "d:req");
  EXPECT_EQ(Model::qualify("e:req", "d"), "e:req");
  // a path's :: is no domain: it is qualified as a bare name is, and one written with its domain is kept (DS-957)
  EXPECT_EQ(Model::qualify("shop@store::Order", "d"), "d:shop@store::Order");
  EXPECT_EQ(Model::qualify("e:shop@store::Order", "d"), "e:shop@store::Order");
}

/// The bases are the core's kind table's, and the IR carries them in the core's order (DS-1203).
TEST(TestModel, TheBasesAreTheCoresKindTables) {
  for (const char* base : {"static", "dynamic", "logic", "view", "finding"}) EXPECT_TRUE(Model::isBase(base)) << base;
  EXPECT_FALSE(Model::isBase("req"));
  EXPECT_FALSE(Model::isBase("artefact"));  // a trait now, lifecycle (METADOMAIN-2)
  EXPECT_FALSE(Model::isBase("relation"));  // a relation base, not an entity's
  const Json bases = Model::bases();
  EXPECT_EQ(bases["entities"], Json::array({"static", "dynamic", "logic", "view", "finding"}));
  EXPECT_EQ(bases["relations"].front(), "relation");
  EXPECT_EQ(bases["relations"].size(), 7u);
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
  model.internDomain("e");  // never given kinds: a named kind of e is open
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
    t.domain = kind < 0 ? 1 : 0;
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
  EXPECT_TRUE(model.accepts(ac, 0, "d:a"));
  EXPECT_TRUE(model.accepts(ac, 1, "d:b"));  // b descends from a
  EXPECT_TRUE(model.accepts(ac, 2, "d:c"));
  EXPECT_FALSE(model.accepts(naming({2}), 0, "d:a"));
  EXPECT_FALSE(model.accepts(ac, -1, "d:x"));  // an instance of no loaded kind
}

TEST(TestModel, AcceptsAnyInstanceForAnyKind) {
  const Model model = threeKinds();
  RefDecl any;
  any.anyKind = true;
  EXPECT_TRUE(model.accepts(any, 2, "d:c"));
  EXPECT_TRUE(model.accepts(any, -1, "z:x"));
}

TEST(TestModel, LetsAnOpenNamedKindAnswerOnlyForItsOwnDomainsUnloadedKinds) {
  const Model model = threeKinds();
  const RefDecl open = naming({2, -1});  // d:c | e:open, e not loaded
  EXPECT_TRUE(model.accepts(open, -1, "e:thing"));
  EXPECT_FALSE(model.accepts(open, 0, "d:a"));     // a loaded kind is known not to be e's
  EXPECT_FALSE(model.accepts(open, -1, "z:thing"));  // another domain's
  EXPECT_FALSE(model.accepts(open, -1, "ex:thing"));  // a domain whose name only starts the same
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

TEST(TestModel, SaysWhichRefAVariableRangesThroughWhenItNamesSeveralKindsOrAny) {
  Model model = threeKinds();
  RefDecl one = naming({2});
  one.name = "one";
  RefDecl two = naming({0, 2});
  two.name = "two";
  RefDecl any;
  any.name = "any";
  any.anyKind = true;
  model.kind(2).refs = {model.addRef(one), model.addRef(two), model.addRef(any)};
  const std::vector<std::pair<std::string, int>> vars = {{"x", 2}, {"e", -1}};
  EXPECT_EQ(model.throughRef(Json::parse(R"({"path": ["x", "one"]})"), vars), -1);  // one kind: an element, as before
  EXPECT_EQ(model.throughRef(Json::parse(R"({"path": ["x", "two"]})"), vars), model.refOf(2, "two")->id);
  EXPECT_EQ(model.throughRef(Json::parse(R"({"path": ["x", "any"]})"), vars), model.refOf(2, "any")->id);
  EXPECT_EQ(model.throughRef(Json::parse(R"({"path": ["e", "two"]})"), vars), -1);  // an element has no refs
  EXPECT_EQ(model.throughRef(Json::parse(R"({"path": ["y", "two"]})"), vars), -1);
  EXPECT_EQ(model.throughRef(Json::parse(R"({"call": "f"})"), vars), -1);
}

/// A ref's name is made or written, not both (DS-1084), whichever of the two comes first; the same mark again is
/// one relation kind, and a ref refused is not kept. Looked up by name, not by every ref before it (DS-1277).
TEST(TestModel, RefusesARefNameDerivedInOneRefAndWrittenInAnotherInEitherOrder) {
  Model model = threeKinds();
  RefDecl written;
  written.name = "holds";
  RefDecl derived;
  derived.name = "holds";
  derived.derived = true;
  EXPECT_EQ(model.addRef(written), 0);
  EXPECT_EQ(model.addRef(written), 1);  // the same name, written again, in another kind
  EXPECT_THROW(model.addRef(derived), LoadError);
  EXPECT_EQ(model.refs().size(), 2u);
  derived.name = "reaches";
  written.name = "reaches";
  EXPECT_EQ(model.addRef(derived), 2);
  EXPECT_EQ(model.addRef(derived), 3);
  EXPECT_THROW(model.addRef(written), LoadError);
  EXPECT_EQ(model.refs().size(), 4u);
}
