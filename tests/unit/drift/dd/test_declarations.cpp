// The engine's plain declarations and the small types they are made of (DS-598).
#include <gtest/gtest.h>

#include <stdexcept>

#include "drift/dd/Absent.hpp"
#include "drift/dd/AttributeDecl.hpp"
#include "drift/dd/CheckDecl.hpp"
#include "drift/dd/DomainDecl.hpp"
#include "drift/dd/Enumeration.hpp"
#include "drift/dd/FieldType.hpp"
#include "drift/dd/Instance.hpp"
#include "drift/dd/KindDecl.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/PredicateDecl.hpp"
#include "drift/dd/RefDecl.hpp"
#include "drift/dd/Reported.hpp"
#include "drift/dd/RuleDecl.hpp"
#include "drift/dd/StaticType.hpp"
#include "drift/dd/TraitDecl.hpp"
#include "drift/dd/Transitions.hpp"
#include "drift/dd/TypingScope.hpp"

using namespace drift::dd;

TEST(TestEnumeration, AValueIsAtItsPlaceInTheOrderDeclared) {
  const Enumeration e{"status", {"draft", "approved"}};
  EXPECT_EQ(e.indexOf("draft"), 0);
  EXPECT_EQ(e.indexOf("approved"), 1);
  EXPECT_EQ(e.indexOf("frozen"), -1);
}

TEST(TestFieldType, IsAPrimitiveUntilReadAsAnother) {
  const FieldType t;
  EXPECT_EQ(t.form, FieldType::Form::Primitive);
  EXPECT_EQ(t.enumeration, -1);
}

TEST(TestAttributeDecl, IsRequiredWithNoDefaultUntilSaid) {
  const AttributeDecl a;
  EXPECT_FALSE(a.optional);
  EXPECT_FALSE(a.hasDefault);
}

TEST(TestRefDecl, HasNoBoundAndNoTargetUntilResolved) {
  const RefDecl r;
  EXPECT_EQ(r.max, -1);
  EXPECT_TRUE(r.targets.empty());
  EXPECT_FALSE(r.anyKind);
  EXPECT_TRUE(r.inverse.empty());
}

TEST(TestRuleDecl, IsWrittenInNoScopeUntilMerged) {
  const RuleDecl r;
  EXPECT_EQ(r.scopeKind, -1);
  EXPECT_EQ(r.scopeTrait, -1);
  EXPECT_FALSE(r.hasMessage);
}

TEST(TestTransitions, HoldsTheMovesAValueMayMake) {
  Transitions t{"status", {{"draft", "approved"}}};
  EXPECT_EQ(t.edges.count({"draft", "approved"}), 1u);
  EXPECT_EQ(t.edges.count({"approved", "draft"}), 0u);
}

TEST(TestTraitDecl, IsOutsideAnyDomainUntilGivenOne) { EXPECT_EQ(TraitDecl{}.domain, -1); }

TEST(TestKindDecl, IsUnmergedWithNoParentAndNoPattern) {
  const KindDecl k;
  EXPECT_FALSE(k.merged);
  EXPECT_EQ(k.parent, -1);
  EXPECT_FALSE(k.pattern.has_value());
}

TEST(TestCheckDecl, AssertsAlwaysUntilSaidNever) {
  const CheckDecl c;
  EXPECT_TRUE(c.hasAssert);
  EXPECT_FALSE(c.never);
  EXPECT_FALSE(c.hasWhere);
}

TEST(TestPredicateDecl, TakesItsParametersInOrder) {
  PredicateDecl p{"covers", {{"a", 0}, {"b", 1}}, Json::object()};
  EXPECT_EQ(p.params[1].first, "b");
}

TEST(TestDomainDecl, RenamesACoreCodeAsItsOwn) {
  DomainDecl d{"d", {{"E-ATTR-TYPE", {"W-FIELD", "warning"}}}, {}, {}, {}};
  EXPECT_EQ(d.renames.at("E-ATTR-TYPE").first, "W-FIELD");
}

TEST(TestInstance, IsOfNoKindAndNowhereUntilLoaded) {
  const Instance i;
  EXPECT_EQ(i.kind, -1);
  EXPECT_FALSE(i.located);
}

TEST(TestStaticType, IsUnknownUntilTyped) { EXPECT_EQ(StaticType{}.form, StaticType::Form::Unknown); }

TEST(TestTypingScope, IsNoKindNoTraitAndNoVariables) {
  const TypingScope s;
  EXPECT_EQ(s.kind, -1);
  EXPECT_EQ(s.attributes, nullptr);
  EXPECT_EQ(s.vars, nullptr);
}

TEST(TestReported, HasNoPlaceUntilGivenOne) {
  const Reported r{drift::core::finding::Finding{"X-CODE", drift::core::finding::SeverityId{0}, "m", {}, ""}};
  EXPECT_FALSE(r.located);
  EXPECT_EQ(r.finding.code, "X-CODE");
}

TEST(TestAbsent, IsThrownAndCaughtAsItself) { EXPECT_THROW(throw Absent{}, Absent); }

TEST(TestLoadError, IsARuntimeErrorSayingWhere) {
  const LoadError e("entity d:x: unknown parent y");
  EXPECT_STREQ(e.what(), "entity d:x: unknown parent y");
  EXPECT_NO_THROW((void)dynamic_cast<const std::runtime_error&>(e));
}
