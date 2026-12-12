// Loading a dd-ir/0 document into the model, pass by pass, and instances onto it (DS-598).
#include <gtest/gtest.h>

#include "LoadedDomain.hpp"
#include "drift/dd/CheckLoader.hpp"
#include "drift/dd/DeclReader.hpp"
#include "drift/dd/KindMerger.hpp"
#include "drift/dd/LoadError.hpp"

#include <string>
#include <vector>

using namespace drift::dd;

TEST(TestDeclReader, ReadsARefWithItsBoundAndInverse) {
  Model model;
  model.internDomain("d");
  const RefDecl r =
      DeclReader(model).ref(Json::parse(R"({"name": "p", "target": "x", "min": 1, "max": null, "base": "about", "inverse": "q"})"), 0, "here");
  EXPECT_EQ(r.min, 1);
  EXPECT_EQ(r.max, -1);
  EXPECT_EQ(r.inverse, "q");
  EXPECT_EQ(r.targetText, "d:x");
  ASSERT_EQ(r.targets.size(), 1u);
  EXPECT_EQ(r.targets[0].domain, 0);
  EXPECT_EQ(r.kindText(0), "d:x");
}

TEST(TestDeclReader, ReadsARefNamingSeveralKindsInTheirDomainsAndOrder) {
  Model model;
  model.internDomain("d");
  const RefDecl r = DeclReader(model).ref(
      Json::parse(R"({"name": "p", "target": ["x", "e:y", "z"], "min": 0, "max": null, "base": "about"})"), 0, "here");
  EXPECT_EQ(r.targetText, "d:x|e:y|d:z");  // as the generator prints it
  ASSERT_EQ(r.targets.size(), 3u);
  EXPECT_EQ(r.kindText(0), "d:x");
  EXPECT_EQ(r.kindText(1), "e:y");
  EXPECT_EQ(r.kindText(2), "d:z");
  EXPECT_EQ(r.targets[1].domain, model.internDomain("e"));
  EXPECT_EQ(r.targets[2].domain, 0);
  EXPECT_EQ(r.targets[0].kind, -1);  // found when the kinds are merged
  EXPECT_FALSE(r.anyKind);
}

TEST(TestDeclReader, ReadsARefToAnyKindResolvingBareNamesInItsDomain) {
  Model model;
  model.internDomain("d");
  const RefDecl r = DeclReader(model).ref(Json::parse(R"({"name": "p", "target": "*", "min": 0, "max": null, "base": "about"})"), 0, "here");
  EXPECT_TRUE(r.anyKind);
  EXPECT_EQ(r.targetText, "*");
  EXPECT_TRUE(r.targets.empty());
  EXPECT_EQ(r.domain, 0);
}

TEST(TestDeclReader, RefusesARefNamingNoKindOrABareKindOutsideAnyDomain) {
  Model model;
  DeclReader decls(model);
  EXPECT_THROW(decls.ref(Json::parse(R"({"name": "p", "target": [], "min": 0, "max": null, "base": "about"})"), -1, "here"), LoadError);
  EXPECT_THROW(decls.ref(Json::parse(R"({"name": "p", "target": ["d:x", "y"], "min": 0, "max": null, "base": "about"})"), -1, "here"),
               LoadError);
  EXPECT_THROW(decls.ref(Json::parse(R"({"name": "p", "target": [3], "min": 0, "max": null, "base": "about"})"), -1, "here"), LoadError);
}

TEST(TestDeclReader, RefusesARuleWithNeitherNameNorCodeOrABadSeverity) {
  Model model;
  DeclReader decls(model);
  EXPECT_THROW(decls.rule(Json::parse(R"({"severity": "error", "expr": {"lit": true}})"), "x", -1), LoadError);
  EXPECT_THROW(decls.rule(Json::parse(R"({"name": "r", "severity": "Bad", "expr": {"lit": true}})"), "x", -1), LoadError);
  EXPECT_EQ(decls.rule(Json::parse(R"({"name": "r", "severity": "error", "expr": {"lit": true}})"), "x", -1), 0);
}

TEST(TestDeclReader, ReadsATraitItsEnumsVisibleToItsAttributes) {
  Model model;
  DeclReader(model).trait(Json::parse(R"({"name": "t", "enums": [{"name": "e", "values": ["a"]}],
    "attributes": [{"name": "x", "type": {"enum": "e"}}], "transitions": [{"attribute": "x", "edges": [["a", "a"]]}]})"),
                          -1);
  const TraitDecl& t = model.trait(0);
  EXPECT_EQ(t.attributes[0].type.enumeration, 0);
  EXPECT_EQ(t.transitions.size(), 1u);
}

TEST(TestKindMerger, GivesAKindItsParentsDeclarationsFirst) {
  LoadedDomain loaded;
  const KindDecl& sub = loaded.model.kind(loaded.model.kindId("d:sub"));
  EXPECT_TRUE(sub.merged);
  ASSERT_TRUE(sub.pattern.has_value());
  EXPECT_EQ(*sub.pattern, "^R");
  EXPECT_EQ(sub.attributes.size(), 3u);
  EXPECT_EQ(sub.refs.size(), 1u);
}

TEST(TestKindMerger, RefusesATraitItCannotFind) {
  std::string ir = LoadedDomain::ir();
  const std::string sub = R"("parent": "req")";
  ir.replace(ir.find(sub), sub.size(), R"("parent": "req", "traits": ["none"])");
  EXPECT_THROW(LoadedDomain{ir}, LoadError);
}

TEST(TestCheckLoader, ResolvesTheKindsAQuantifierNames) {
  Model model;
  model.internDomain("d");
  KindDecl kind;
  kind.qualified = "d:req";
  model.addKind(kind);
  Json expr = Json::parse(R"({"quant": "any", "var": "r", "entity": "req"})");
  CheckLoader(model).resolveQuantifiers(expr, 0, "here");
  EXPECT_EQ(expr.at("_kind"), 0);
  Json bad = Json::parse(R"({"quant": "some", "var": "r", "entity": "req"})");
  EXPECT_THROW(CheckLoader(model).resolveQuantifiers(bad, 0, "here"), LoadError);
}

TEST(TestCheckLoader, ReadsAnEnumsMembersInTheOrderDeclaredAndAFirstOnlyOverACollection) {
  Model model;
  model.internDomain("d");
  Enumeration language;
  language.name = "language";
  language.values = {"go", "erlang", "c++"};
  model.domain(0).enums.push_back(model.addEnum(language));
  Json expr = Json::parse(R"({"call": "count", "args": [{"call": "members", "args": [{"path": ["language"]}]}]})");
  CheckLoader(model).resolveQuantifiers(expr, 0, "here");
  EXPECT_EQ(expr.at("args")[0], Json::parse(R"({"lit": ["go", "erlang", "c++"]})"));
  Json none = Json::parse(R"({"call": "members", "args": [{"path": ["colour"]}]})");
  EXPECT_THROW(CheckLoader(model).resolveQuantifiers(none, 0, "here"), LoadError);
  Json overKind = Json::parse(R"({"quant": "first", "var": "r", "entity": "req"})");
  EXPECT_THROW(CheckLoader(model).resolveQuantifiers(overKind, 0, "here"), LoadError);
  Json countOverKind = Json::parse(R"({"quant": "count", "var": "r", "entity": "req"})");  // count, too, is over a collection (DS-1052)
  EXPECT_THROW(CheckLoader(model).resolveQuantifiers(countOverKind, 0, "here"), LoadError);
}

TEST(TestCheckLoader, ReadsADomainsChecksRenamesAndPredicates) {
  LoadedDomain loaded(LoadedDomain::ir(R"(, "renames": [{"core": "E-ATTR-TYPE", "code": "W-FIELD", "severity": "warning"}],
    "predicates": [{"name": "top", "params": [{"var": "r", "entity": "req"}], "expr": {"call": "empty", "args": [{"path": ["r", "parent"]}]}}],
    "checks": [{"code": "W-TOP", "severity": "warning", "message": "{r} is top", "for": [{"var": "r", "entity": "req"}],
                "assert": {"mode": "never", "expr": {"call": "top", "args": [{"path": ["r"]}]}}}])"));
  EXPECT_EQ(loaded.model.domain(0).renames.at("E-ATTR-TYPE").first, "W-FIELD");
  ASSERT_EQ(loaded.model.checks().size(), 1u);
  EXPECT_TRUE(loaded.model.checks()[0].never);
  EXPECT_NE(loaded.model.predicate("top"), nullptr);
}

TEST(TestIrLoader, RefusesWhatIsNoDdIrDocument) {
  Model model;
  EXPECT_THROW(IrLoader(model).load(Json::parse(R"({"ir": "dd-ir/1", "domains": []})")), LoadError);
}

// a domain is named from outside as name:kind, by driftcore's one splitter: a name it cannot read is refused (DS-1004)
TEST(TestIrLoader, RefusesADomainNoNameKindCouldReach) {
  for (const char* name : {"a b", "pkg@m", "a:b", ""}) {
    Model model;
    EXPECT_THROW(IrLoader(model).load(Json::parse(std::string(R"({"ir": "dd-ir/0", "domains": [{"name": ")") + name + R"(", "entities": []}]})")),
                 LoadError)
        << name;
  }
  Model model;
  EXPECT_NO_THROW(IrLoader(model).load(Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "cinema-min", "entities": []}]})")));
}

// an extend of an entity a loaded domain does not declare is refused; of a domain not loaded, it extends nothing (DS-1004)
TEST(TestIrLoader, RefusesAnExtendOfAnEntityALoadedDomainDoesNotDeclare) {
  const auto ir = [](const std::string& entity) {
    return Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
      {"name": "req", "parent": "static", "traits": [], "attributes": [], "refs": [], "rules": []}]}],
      "layers": [{"name": "l", "uses": ["d"], "relations": [], "extensions": [{"entity": ")" + entity +
                       R"(", "attributes": []}]}]})");
  };
  Model missing;
  try {
    IrLoader(missing).load(ir("d:reqq"));
    ADD_FAILURE() << "d:reqq loaded";
  } catch (const LoadError& e) {
    EXPECT_NE(std::string(e.what()).find("extend d:reqq names no entity of a domain that is loaded"), std::string::npos) << e.what();
  }
  Model away;
  EXPECT_NO_THROW(IrLoader(away).load(ir("far:req")));
  EXPECT_EQ(away.externals(), std::vector<std::string>{"far"});  // listed as not read by each run
  Model bare;
  EXPECT_THROW(IrLoader(bare).load(ir("req")), LoadError);
  Model found;
  EXPECT_NO_THROW(IrLoader(found).load(ir("d:req")));
}

TEST(TestIrLoader, RefusesParentsThatFormACycle) {
  Model model;
  EXPECT_THROW(IrLoader(model).load(Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
    {"name": "a", "parent": "b"}, {"name": "b", "parent": "a"}]}]})")),
               LoadError);
}

TEST(TestIrLoader, HoldsAHeldAttributeByAContainsRefNamingItsKindAmongOthersOrAnyKind) {
  const auto domain = [](const std::string& target) {
    return Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
      {"name": "box", "parent": "static", "attributes": [{"name": "language", "type": "text", "optional": true, "held": true}]},
      {"name": "sub", "parent": "box"},
      {"name": "other", "parent": "static"},
      {"name": "crate", "parent": "static",
       "refs": [{"name": "holds", "target": )" + target + R"(, "min": 0, "max": null, "base": "contains"}]}]}]})");
  };
  Model union_;
  EXPECT_NO_THROW(IrLoader(union_).load(domain(R"(["other", "box"])")));  // sub descends from box
  Model any;
  EXPECT_NO_THROW(IrLoader(any).load(domain(R"("*")")));
  Model neither;
  EXPECT_THROW(IrLoader(neither).load(domain(R"(["other", "crate"])")), LoadError);
}

// declared on an abstract parent, a held attribute is held by a ref to a kind derived from it (driftspec's box, DS-973)
TEST(TestIrLoader, HoldsAHeldAttributeOfAnAbstractParentByAContainsRefToAKindDerivedFromIt) {
  Model model;
  EXPECT_NO_THROW(IrLoader(model).load(Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
      {"name": "box", "parent": "static", "attributes": [{"name": "language", "type": "text", "optional": true, "held": true}]},
      {"name": "module", "parent": "box", "refs": [{"name": "modules", "target": "module", "min": 0, "max": null, "base": "contains"}]}]}]})")));
}

TEST(TestIrLoader, AddsALayersRelationToItsFromEntityAndItsDescendants) {
  Model model;
  IrLoader(model).load(Json::parse(R"({"ir": "dd-ir/0", "domains": [{"name": "d", "entities": [
    {"name": "a", "parent": "static"}, {"name": "b", "parent": "a"}]}],
    "layers": [{"name": "l", "relations": [{"name": "to", "from": {"entity": "d:a"}, "to": {"entity": "e:x", "many": true}, "base": "about"}]}]})"));
  EXPECT_NE(model.refOf(model.kindId("d:b"), "to"), nullptr);
  ASSERT_EQ(model.refOf(model.kindId("d:b"), "to")->targets.size(), 1u);
  EXPECT_EQ(model.refOf(model.kindId("d:b"), "to")->targets[0].kind, -1);  // e is not loaded: open
  EXPECT_EQ(model.refOf(model.kindId("d:b"), "to")->max, -1);
  EXPECT_EQ(model.kind(model.kindId("d:b")).base, "static");
}

TEST(TestInstanceLoader, LoadsAnInstanceOfAKindNothingDeclaresUnderItsDomain) {
  Model model;
  model.internDomain("d");
  Workspace workspace(model);
  InstanceLoader(model, workspace).load(Json::parse(R"({"ir": "dd-ir/0", "instances": [{"kind": "e:x", "name": "n"}]})"));
  EXPECT_EQ(workspace.instance(0).kind, -1);
  EXPECT_EQ(workspace.instance(0).qualified, "e:n");
}

TEST(TestInstanceLoader, RefusesAnInstanceOfTheWrongShape) {
  Model model;
  Workspace workspace(model);
  InstanceLoader loader(model, workspace);
  EXPECT_THROW(loader.load(Json::parse(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:x"}]})")), LoadError);
  EXPECT_THROW(loader.load(Json::parse(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:x", "name": "n", "refs": {"p": "q"}}]})")), LoadError);
  EXPECT_THROW(loader.load(Json::parse(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:x", "name": "n", "location": {"file": "f"}}]})")), LoadError);
}

// DS-1048: place at P is an entity, or closing(c) of a cycle binding; anything else is refused at load, named
TEST(TestIrLoader, RefusesAPlaceThatIsNoEntityOrAClosingOfNoCycle) {
  const std::string bind = R"("for": [{"var": "r", "entity": "req"}], "message": "m", )";
  const auto load = [&bind](const std::string& place) {
    Model model;
    IrLoader(model).load(Json::parse(LoadedDomain::ir(R"(, "checks": [{"code": "W-P", "severity": "warning", )" + bind + place + "}]")));
  };
  EXPECT_NO_THROW(load(R"("place": {"path": ["r"]})"));
  EXPECT_THROW(load(R"("place": {"path": ["r", "status"]})"), LoadError);  // an enum: no entity
  EXPECT_THROW(load(R"("place": {"path": ["r", "parent"]})"), LoadError);  // a ref is a set: no place yet
  EXPECT_THROW(load(R"("place": {"call": "closing", "args": [{"path": ["r"]}]})"), LoadError);  // r is no cycle
  EXPECT_THROW(load(R"("place": {"call": "closing", "args": []})"), LoadError);
}

// DS-1126: binds names variables the check binds; a name it does not bind, or none, is refused at load. A variable whose
// binding holds no entity, here a tag, is typed as any variable is, and binds nothing when run (CheckRunner::bound)
TEST(TestIrLoader, RefusesABindsThatNamesNoVariableOfTheCheck) {
  const std::string bind = R"("for": [{"var": "r", "entity": "req"}, {"var": "t", "in": {"path": ["r", "tags"]}}], "message": "m", )";
  const auto load = [&bind](const std::string& binds) {
    Model model;
    IrLoader(model).load(Json::parse(LoadedDomain::ir(R"(, "checks": [{"code": "W-B", "severity": "warning", )" + bind + binds + "}]")));
    return model.checks().back().binds;
  };
  EXPECT_EQ(load(R"("binds": ["r"])"), (std::vector<std::string>{"r"}));
  EXPECT_EQ(load(R"("binds": ["t", "r"])"), (std::vector<std::string>{"t", "r"}));
  EXPECT_THROW(load(R"("binds": ["z"])"), LoadError);  // bound by no binding of the check
  EXPECT_THROW(load(R"("binds": [1])"), LoadError);    // no name
}

// DS-1048: ref_locations is {ref: {target: {file, line}}}; any other shape is refused
TEST(TestInstanceLoader, RefusesRefLocationsOfTheWrongShape) {
  Model model;
  Workspace workspace(model);
  InstanceLoader loader(model, workspace);
  const auto with = [](const std::string& at) {
    return Json::parse(R"({"ir": "dd-ir/0", "instances": [{"kind": "d:x", "name": "n", "ref_locations": )" + at + "}]}");
  };
  EXPECT_NO_THROW(loader.load(with(R"({"p": {"q": {"file": "f", "line": 2}}})")));
  EXPECT_THROW(loader.load(with(R"({"p": ["q"]})")), LoadError);
  EXPECT_THROW(loader.load(with(R"({"p": {"q": {"file": "f"}}})")), LoadError);
  EXPECT_THROW(loader.load(with(R"(["p"])")), LoadError);
}
