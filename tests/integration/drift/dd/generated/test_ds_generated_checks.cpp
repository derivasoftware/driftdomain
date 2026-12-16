// The checks the ds generator writes say what ds reports. Generated at build time from domains/driftspec and compiled
// against a double of ds's model (tests/support/dsdouble), they run on the conformance case's workspace
// (tests/fixtures/engine/driftspec/ds: shop.instances.json, named by shop.names.json as ds names it) and give, word for
// word and at the same line, the findings of their codes ds at DS_VERSION recorded in shop.ds.json:
// - a code of several checks, and a field a kind does not declare (DS-1028): W-PARENT-IGNORED (a requirement's parent:,
//   and a verification's or a constraint's undeclared one) and W-DEFINITION-NO-CASE (no if, or an empty one);
// - the text forms (DS-1029): W-RULE-NO-CLAIM (if, count, split, > over numbers) and W-DIAGRAM-DEPTH (matches);
// - any over a closure (DS-1030): W-USECASE-UNREALISED (realised, or a use case specialising it at any depth is);
// - a binding over unknown(x), values and kind(x) (DS-1031): W-FIELD-UNKNOWN's checks over a kind of ds (outcome,
//   view, sequence, message, frame, state, rule, definition, diagram, step), each field ds does not declare said;
// - a check over a base (DS-1032): W-FIELD-UNKNOWN's checks over common.artefact and common.structure, each asked of
//   every kind of ds descending from it, so its 12 checks give what ds gives over every entity;
// - unique, stem, an enum's members, first over them, one-edit-apart and a value that may be absent (DS-1033):
//   W-LANGUAGE-UNKNOWN (two languages, no language's name, a misspelling; a version, a short name, nothing near and a
//   language held from the box around said nothing);
// - a member binding, a flag, a member's own name and a finding placed at the member (DS-1049): E-DATACLASS-ABSTRACT;
// - a step's label, the name written after step, as ds's Entity::name (DS-1047): W-WALK-EMPTY;
// - a binding over outside(x.f) (DS-1109): W-FIELD-VALUE, each value a closed field writes that its enum does not hold,
//   one a list writes twice said twice.
#include <gtest/gtest.h>

#include <algorithm>
#include <charconv>
#include <filesystem>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
#include <string>
#include <tuple>
#include <vector>

#include "drift/dd/store/Values.hpp"
#include "drift/ds/check/ArtefactChecks.hpp"
#include "drift/ds/check/BehaviourChecks.hpp"
#include "drift/ds/check/FieldChecks.hpp"
#include "drift/ds/check/LogicChecks.hpp"
#include "drift/ds/check/StructureChecks.hpp"
#include "drift/ds/check/ViewChecks.hpp"

namespace fs = std::filesystem;
namespace model = drift::ds::model;
using drift::ds::check::Context;
using Json = nlohmann::json;
using Seen = std::set<std::tuple<std::string, std::string, std::string, int>>;  // code, subject, message, line

class TestDsGeneratedChecks : public ::testing::Test {
 public:
  static Json read(const std::string& name) { return Json::parse(std::ifstream(fs::path(DS_CASE) / name)); }

  /// A field as ds holds it: text as written, a list joined as ds writes it, a number as text; a flag is no field.
  static bool field(const Json& value, std::string& out) {
    if (value.is_boolean()) return false;
    if (value.is_string()) {
      out = value.get<std::string>();
    } else if (value.is_array()) {
      out.clear();
      for (const auto& item : value) {  // a parameter's record as ds's params text writes it, name: type (DS-1052)
        const std::string text = !item.is_object()       ? item.get<std::string>()
                                 : item.contains("type") ? item["name"].get<std::string>() + ": " + item["type"].get<std::string>()
                                                         : item["name"].get<std::string>();
        out += (out.empty() ? "" : ", ") + text;
      }
    } else {
      out = value.dump();
    }
    return true;
  }

  /// The refs of the driftspec domain based on contains, from its IR: the ones ds keeps as contains (DS-1096).
  static std::set<std::string> contained() {
    std::ifstream in(DS_IR);
    const Json ir = Json::parse(in);
    std::set<std::string> out;
    for (const auto& domain : ir.at("domains"))
      for (const char* section : {"entities", "traits"})
        for (const auto& e : domain.value(section, Json::array()))
          for (const auto& r : e.value("refs", Json::array()))
            if (r.value("base", "") == "contains") out.insert(r.at("name").get<std::string>());
    return out;
  }

  /// The workspace's entities of the kinds the double has, each by ds's id, with its fields, its flags and its line;
  /// every instance's refs as ds's relations of that name, from it to each it names, at the line it writes it (DS-1030,
  /// DS-1051), save a ref ds keeps as contains, related as contains alone, as ds relates it (DS-1049, DS-1096).
  static model::Model workspace() {
    static const std::map<std::string, model::Kind> kKinds = {{"driftspec:artefacts.requirement", model::Kind::Requirement},
                                                              {"driftspec:artefacts.verification", model::Kind::Verification},
                                                              {"driftspec:artefacts.constraint", model::Kind::Constraint},
                                                              {"driftspec:logic.definition", model::Kind::Definition},
                                                              {"driftspec:logic.rule", model::Kind::Rule},
                                                              {"driftspec:views.diagram", model::Kind::Diagram},
                                                              {"driftspec:artefacts.usecase", model::Kind::UseCase},
                                                              {"driftspec:artefacts.outcome", model::Kind::Outcome},
                                                              {"driftspec:behaviour.view", model::Kind::View},
                                                              {"driftspec:behaviour.sequence", model::Kind::Sequence},
                                                              {"driftspec:behaviour.message", model::Kind::Message},
                                                              {"driftspec:behaviour.frame", model::Kind::Frame},
                                                              {"driftspec:logic.state", model::Kind::State},
                                                              {"driftspec:views.step", model::Kind::Step},
                                                              {"driftspec:structure.package", model::Kind::Package},
                                                              {"driftspec:structure.module", model::Kind::Module},
                                                              {"driftspec:structure.interface", model::Kind::Interface},
                                                              {"driftspec:structure.members.operation", model::Kind::Operation},
                                                              {"driftspec:structure.class", model::Kind::Class},
                                                              {"driftspec:structure.enum", model::Kind::Enum},
                                                              {"driftspec:structure.function", model::Kind::Function},
                                                              {"driftspec:structure.members.method", model::Kind::Method},
                                                              {"driftspec:structure.members.attribute", model::Kind::Attribute},
                                                              {"driftspec:structure.members.operator", model::Kind::Operator},
                                                              {"driftspec:structure.deployment", model::Kind::Deployment}};
    // a class's members: dd names one holder.own, ds by its own name, and relates the class to it as contains
    static const std::set<model::Kind> kMembers = {model::Kind::Method, model::Kind::Attribute, model::Kind::Operator};
    // a ref the domain bases on contains, ds relates as contains alone: a class to its members (MemberBinder, DS-1049),
    // a walkthrough to its steps (DiagramBinder), a package to what it holds; never by the ref's name (DS-1096)
    static const std::set<std::string> kContained = contained();
    std::map<std::string, std::string> idOf;
    const Json names = read("shop.names.json");
    for (const auto& [id, name] : names.items()) idOf[name.get<std::string>()] = id;
    const Json instances = read("shop.instances.json");
    model::Model m;
    for (const auto& i : instances["instances"]) {
      const auto kind = kKinds.find(i["kind"].get<std::string>());
      if (kind == kKinds.end()) continue;
      // ds's Entity::name: a step's label, the name written after step (DS-1047); else dd's name, the same for the rest
      const Json& label = i["attributes"].contains("label") ? i["attributes"]["label"] : i["name"];
      std::string name = label.get<std::string>();
      if (kMembers.count(kind->second)) name = name.substr(name.find('.') + 1);  // ds names a member by its own name
      model::Entity e{kind->second, idOf.at(i["name"].get<std::string>()), {}, {}, false, name};
      e.location.line = i["location"]["line"].get<int>();
      std::string text;
      for (const auto& [key, value] : i["attributes"].items())
        if (key != "label" && field(value, text)) e.fields[key] = text;  // the label is its name, not a field
      for (const auto& [key, value] : i["attributes"].items())
        if (value.is_boolean() && value.get<bool>()) e.flags.push_back(key);           // a flag, as ds keeps it (R19)
      if (i["attributes"].contains("params") && i["attributes"]["params"].is_array())  // ds's Param records (DS-1063)
        for (const auto& p : i["attributes"]["params"])
          if (p.is_object()) e.params.push_back({p.value("name", ""), p.value("type", ""), p.value("default", "")});
      m.declare(e);
    }
    for (const auto& i : instances["instances"]) {
      const std::string from = idOf.at(i["name"].get<std::string>());
      for (const auto& [ref, names] : i["refs"].items())
        for (const auto& name : names) {
          // where the ref writes it, from the instance's ref_locations (DS-1048): a cycle's place (DS-1051)
          drift::core::finding::Location at;
          if (i.contains("ref_locations") && i["ref_locations"].contains(ref) && i["ref_locations"][ref].contains(name.get<std::string>()))
            at.line = i["ref_locations"][ref][name.get<std::string>()]["line"].get<int>();
          m.relate({kContained.count(ref) ? std::string("contains") : ref, from, idOf.at(name.get<std::string>()), at});
        }
    }
    return m;
  }

  /// The ids of the workspace's entities of the kinds asked.
  static std::set<std::string> of(const std::set<model::Kind>& kinds) {
    const model::Model m = workspace();
    std::set<std::string> out;
    for (const auto& [id, e] : m.entities())
      if (kinds.count(e.kind)) out.insert(id);
    return out;
  }

  /// Only the findings about the subjects asked.
  static Seen about(const Seen& seen, const std::set<std::string>& subjects) {
    Seen out;
    for (const auto& f : seen)
      if (subjects.count(std::get<1>(f))) out.insert(f);
    return out;
  }

  /// What the generated checks give on the workspace, of the codes asked.
  static Seen given(const std::set<std::string>& codes) {
    const model::Model m = workspace();
    std::vector<drift::core::finding::Finding> found;
    drift::ds::check::ArtefactChecks::run(Context(m), found);
    drift::ds::check::LogicChecks::run(Context(m), found);
    drift::ds::check::ViewChecks::run(Context(m), found);
    drift::ds::check::BehaviourChecks::run(Context(m), found);
    drift::ds::check::StructureChecks::run(Context(m), found);
    drift::ds::check::FieldChecks::run(Context(m), found);
    Seen out;
    for (const auto& f : found)
      if (codes.count(f.code)) out.insert({f.code, f.subject, f.message, static_cast<int>(f.location.line)});
    return out;
  }

  /// What ds at DS_VERSION recorded on the workspace, of the codes asked: its findings and its coverage.
  static Seen recorded(const std::set<std::string>& codes) {
    const Json ds = read("shop.ds.json");
    Seen out;
    for (const char* list : {"findings", "coverage"})
      for (const auto& f : ds[list])
        if (codes.count(f["code"].get<std::string>())) out.insert({f["code"], f["subject"], f["message"], f["line"].get<int>()});
    return out;
  }
};

TEST_F(TestDsGeneratedChecks, SeveralChecksOfOneCodeGiveWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-PARENT-IGNORED", "W-DEFINITION-NO-CASE"};
  EXPECT_EQ(recorded(codes).size(), 4u);  // REQ-00002-1, VER-00009-1, CST-00001-1, DEF-3
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, TheTextFormsGiveWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-RULE-NO-CLAIM", "W-DIAGRAM-DEPTH"};
  EXPECT_EQ(recorded(codes).size(), 5u);  // RULE-1, RULE-3, RULE-4; deep, back
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, AnyOverAClosureGivesWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-USECASE-UNREALISED"};
  EXPECT_EQ(recorded(codes).size(), 5u);
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, FieldsAKindOfDsDoesNotDeclareGiveWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-FIELD-UNKNOWN"};
  const std::set<std::string> subjects =
      of({model::Kind::Outcome, model::Kind::View, model::Kind::Sequence, model::Kind::Message, model::Kind::Frame, model::Kind::State,
          model::Kind::Rule, model::Kind::Definition, model::Kind::Diagram, model::Kind::Step});
  EXPECT_EQ(about(recorded(codes), subjects).size(), 5u);  // deep; RULE-9, DEF-9, Till::open's sequence, WALK_Odd's step
  EXPECT_EQ(about(given(codes), subjects), about(recorded(codes), subjects));
}

TEST_F(TestDsGeneratedChecks, EveryFieldNoKindDeclaresGivesWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-FIELD-UNKNOWN"};
  EXPECT_EQ(recorded(codes).size(), 9u);  // the five over a kind of ds; REQ-2, CST-1 and VER-9, and store::Point, over a base
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, AValueAClosedFieldDoesNotTakeGivesWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-FIELD-VALUE"};
  // REQ-90's status; VER-90's level and method; closed@pager's kind; closed@server's kind; CL_Closed's two hidden, its
  // kind and its show, colours written twice and said once (DS-1163)
  EXPECT_EQ(recorded(codes).size(), 9u);
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, AValueAListWritesTwiceIsSaidOnceInTheOrderDsSaysAnEntitysFieldsByName) {
  // the findings in the order made, ds's: each entity, its fields by name, a list's values in the order first written,
  // each once (DS-435, DS-1109, DS-1163)
  const model::Model m = workspace();
  std::vector<drift::core::finding::Finding> found;
  drift::ds::check::FieldChecks::run(Context(m), found);
  std::vector<std::string> said;
  for (const auto& f : found)
    if (f.subject == "diagram:CL_Closed") said.push_back(f.message.substr(0, f.message.find(',')));
  EXPECT_EQ(said, (std::vector<std::string>{"diagram CL_Closed has hide: bodies", "diagram CL_Closed has hide: names",
                                            "diagram CL_Closed has kind: clas", "diagram CL_Closed has show: colours"}));
}

TEST_F(TestDsGeneratedChecks, ALanguageABoxWritesGivesWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-LANGUAGE-UNKNOWN"};
  EXPECT_EQ(recorded(codes).size(), 4u);  // shop's rusy; langs' two; langs@a's Rust!; spelt's pythn
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, WalkthroughsGiveWhatDsGivesWordForWord) {
  const std::set<std::string> codes = {"W-WALK-EMPTY"};
  // WALK_Empty has no step; WALK_Shop's Second says nothing; its Third, with no show:, is a map step (DS-1162)
  EXPECT_EQ(recorded(codes).size(), 2u);
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, AMemberBindingGivesWhatDsGivesWordForWordAtTheMember) {
  const std::set<std::string> codes = {"E-DATACLASS-ABSTRACT"};
  EXPECT_EQ(recorded(codes).size(), 1u);  // store::Point's abstract norm, at its line (92), not the class's (90)
  EXPECT_EQ(given(codes), recorded(codes));
}

// The cycle binding (DS-1051): ds's walk, one per cycle check, at the edge that closes the cycle. The workspace's three
// cycles ds at DS_VERSION recorded: two requirements refining each other, two use cases, and two classes deriving from each
// other, each from where ds's walk enters it.
TEST_F(TestDsGeneratedChecks, TheCycleCodesAreDsWordForWordAtTheEdgeThatClosesEachCycle) {
  const std::set<std::string> codes = {"E-REFINES-CYCLE", "E-INHERITANCE-CYCLE"};
  EXPECT_EQ(recorded(codes).size(), 3u);  // REQ-00003-1, UC-00001-1, shop@store::Left
  EXPECT_EQ(given(codes), recorded(codes));
}

// E-MSG-ARITY (DS-1063): a member binding over a message's calls, the operation reported at the message that calls it,
// its parameters counted as ds's Param records. The workspace's two calls ds at DS_VERSION recorded: add, two parameters and
// one given; pad, one to two (b has a default) and three given.
TEST_F(TestDsGeneratedChecks, TheArityCodeIsDsWordForWordAtTheMessageThatCallsTheOperation) {
  const std::set<std::string> codes = {"E-MSG-ARITY"};
  EXPECT_EQ(recorded(codes).size(), 2u);  // shop@store::add at 99, shop@store::pad at 101
  EXPECT_EQ(given(codes), recorded(codes));
}

TEST_F(TestDsGeneratedChecks, EachFamilySaysTheDsStepsThatMakeTheRelationsAndFieldsItsChecksRead) {
  // DS-1070: what each step of ds makes is the mapping's table (steps): the relations it relates, the fields it writes.
  // Every family here checks W-FIELD-UNKNOWN, which reads the fields no kind declares: a step writes only declared
  // (derived) fields, so it needs none for them (DS-1106). Arity reads calls, made by behaviour; W-LANGUAGE-UNKNOWN reads
  // language, written by derivation; a relation read needs the linker. LogicChecks' codes read no relation.
  std::ifstream in(DS_MAPPING);
  const nlohmann::json table = nlohmann::json::parse(in).at("steps");
  const auto makes = [&table](const std::string& step, const std::string& what, const std::string& name) {
    const auto made = table.at(step).value(what, nlohmann::json::array());
    return std::find(made.begin(), made.end(), name) != made.end();
  };
  std::vector<std::string> writers;
  for (const auto& step : table.items())
    if (!step.value().value("fields", nlohmann::json::array()).empty()) writers.push_back(step.key());
  ASSERT_EQ(writers, (std::vector<std::string>{"behaviour", "derivation", "failures"}));
  ASSERT_TRUE(makes("behaviour", "relations", "calls") && makes("derivation", "fields", "language"));
  ASSERT_TRUE(makes("linker", "relations", "*") && makes("failures", "fields", "escape.*"));
  using Steps = std::vector<std::string>;
  EXPECT_EQ(drift::ds::check::BehaviourChecks::needs(), (Steps{"behaviour", "linker"}));   // calls
  EXPECT_EQ(drift::ds::check::StructureChecks::needs(), (Steps{"derivation", "linker"}));  // language, inherits
  EXPECT_EQ(drift::ds::check::ArtefactChecks::needs(), (Steps{"linker"}));                 // refines, inherits
  EXPECT_EQ(drift::ds::check::ViewChecks::needs(), (Steps{"linker"}));                     // a relation
  EXPECT_TRUE(drift::ds::check::LogicChecks::needs().empty());                             // no relation, no field a step writes
}

TEST_F(TestDsGeneratedChecks, ARuleWithOneClaimWhoseTextHasASemicolonIsOneClaim) {
  // DS-1088: ds counts a rule's claims as it parses them; its export joins them with "; ", and a ; between double quotes
  // is a claim's own text, so W-RULE-NO-CLAIM counts outside quotes (as ds's RuleCheck says of the same rules)
  model::Model m;
  m.declare({model::Kind::Rule, "p@one", {{"holds", R"(name(c) matches "^[^;]+$")"}}, {"p.ds", 1}, false, "one"});
  m.declare({model::Kind::Rule, "p@two", {{"holds", R"(name(c) matches "^[A-Z]"; name(c) matches "x;y")"}}, {"p.ds", 2}, false, "two"});
  std::vector<drift::core::finding::Finding> found;
  drift::ds::check::LogicChecks::run(Context(m), found);
  std::vector<std::string> said;
  for (const auto& f : found)
    if (f.code == "W-RULE-NO-CLAIM") said.push_back(f.message);
  EXPECT_EQ(said, (std::vector<std::string>{"p@two says more than one claim: write one holds or one never"}));
}

TEST_F(TestDsGeneratedChecks, AnyAlongARefGivesWhatDsGivesOfEachWayAConstraintIsCheckedOrNot) {
  // DS-1108: any(r in c.governs where kind(r) == "rule" and <one claim>), one step along constrained-by from its other
  // end. The eight constraints of ds's own probe (driftspec tests/identity/probe-cst), and what ds at DS_VERSION says: a verification
  // checks one, a rule of one holds or one never checks one, a draft owes nothing; a rule of two claims or none, a class that writes a
  // holds: field (no rule), and nothing at all check none
  model::Model m;
  const auto constraint = [&m](const std::string& id, const std::string& status, int line) {
    m.declare({model::Kind::Constraint, id, {{"status", status}}, {"cst.ds", line}, false, id});
  };
  const auto rule = [&m](const std::string& id, std::map<std::string, std::string> fields, const std::string& governs) {
    m.declare({model::Kind::Rule, id, std::move(fields), {"cst.ds", 50}, false, id});
    m.relate({"constrained-by", id, governs});
  };
  for (int i = 1; i <= 8; ++i) constraint("CST-0000" + std::to_string(i) + "-1", i == 6 ? "draft" : "approved", i);
  m.declare({model::Kind::Verification, "VER-00001-1", {{"method", "review"}}, {"cst.ds", 9}, false, "VER-00001-1"});
  m.relate({"verifies", "VER-00001-1", "CST-00001-1"});
  rule("p@m::Box::one", {{"holds", "c.name != \"\""}}, "CST-00002-1");
  rule("p@m::Box::two", {{"holds", "c.name != \"\"; c.name != \"x\""}}, "CST-00003-1");
  rule("p@m::Box::none", {}, "CST-00004-1");
  m.declare({model::Kind::Class, "p@m::Box", {{"holds", "c.name != \"\""}}, {"cst.ds", 40}, false, "Box"});
  m.relate({"constrained-by", "p@m::Box", "CST-00005-1"});
  rule("p@m::Box::nev", {{"never", "c.name = \"\""}}, "CST-00008-1");
  std::vector<drift::core::finding::Finding> found;
  drift::ds::check::ArtefactChecks::run(Context(m), found);
  std::set<std::string> said;
  for (const auto& f : found)
    if (f.code == "W-CST-NO-VERIFICATION") said.insert(f.message);
  const std::string tail = " is approved and neither a verification nor a rule checks it";
  EXPECT_EQ(said, (std::set<std::string>{"CST-00003-1" + tail, "CST-00004-1" + tail, "CST-00005-1" + tail, "CST-00007-1" + tail}));
}

TEST_F(TestDsGeneratedChecks, AnyAlongAnInverseGivesWhatDsGivesOfAnOperationAndItsSequences) {
  // DS-1110: any(s in o.behaviour where not written(s.scenario)), one step along behaviour-of from its other end. The
  // operations of ds's own probe (driftspec tests/identity/probe-op), and what ds at DS_VERSION says: one with its default sequence, one
  // with a default and a scenario, and an overload whose own default is written are handled; one with only a scenario written apart (by its
  // path or by a scenario: field), one with nothing, and an overload whose other overload is written are not
  model::Model m;
  const auto operation = [&m](const std::string& id, int line) {
    m.declare({model::Kind::Operation, id, {}, {"op.ds", line}, false, id.substr(id.rfind(':') + 1)});
  };
  const auto sequence = [&m](const std::string& of, const std::string& scenario) {
    std::map<std::string, std::string> fields{{"subject", of}};
    if (!scenario.empty()) fields["scenario"] = scenario;
    const std::string id = of + "::sequence" + (scenario.empty() ? "" : "/" + scenario);
    m.declare({model::Kind::Sequence, id, fields, {"op.ds", 30}, false, id});
    m.relate({"behaviour-of", id, of});
  };
  int line = 6;
  for (const std::string name : {"sell", "refund", "both", "field", "bare", "pick(int)", "pick(int,int)"})
    operation("p@shop::" + name, line++);
  sequence("p@shop::sell", "");
  sequence("p@shop::refund", "out-of-stock");
  sequence("p@shop::both", "");
  sequence("p@shop::both", "empty");
  sequence("p@shop::field", "late");
  sequence("p@shop::pick(int,int)", "");
  std::vector<drift::core::finding::Finding> found;
  drift::ds::check::StructureChecks::run(Context(m), found);
  std::set<std::string> said;
  for (const auto& f : found)
    if (f.code == "W-OPERATION-NO-BEHAVIOUR") said.insert(f.message);
  const std::string tail = " has no sequence that says how it is handled";
  EXPECT_EQ(said,
            (std::set<std::string>{"p@shop::refund" + tail, "p@shop::field" + tail, "p@shop::bare" + tail, "p@shop::pick(int)" + tail}));
}

TEST_F(TestDsGeneratedChecks, AChainOfBindingsGivesWhatDsGivesOfEachRealisedOperationAgainstItsMethod) {
  // DS-958: for class c, i in c.realises, o in i.operations, m in member(c.inherits, o) where kind(m) == "method",
  // as InterfaceContracts::checkRealisations walks them. One interface, its operations, and classes that declare them:
  // a qualified name of the one type agrees; a parameter's type, a template's (vector and set, spaces dropped) and a
  // base's method differ; an operation no class declares, a member of another kind and two overloads say nothing; of
  // two bases that declare it at one level, the first written is the member
  model::Model m;
  const auto callable = [&m](model::Kind kind, const std::string& holder, const std::string& name, std::vector<std::string> types,
                             const std::string& returns) {
    const std::string id = holder + "::" + name;
    std::map<std::string, std::string> fields;
    if (!returns.empty()) fields["returns"] = returns;
    model::Entity e{kind, id, fields, {"sig.ds", 1}, false, name};
    for (std::size_t i = 0; i < types.size(); ++i) e.params.push_back({"p" + std::to_string(i), types[i], ""});
    m.declare(e);
    m.relate({"contains", holder, id});
  };
  const auto type = [&m](model::Kind kind, const std::string& id) { m.declare({kind, id, {}, {"sig.ds", 1}, false, id}); };
  type(model::Kind::Interface, "z@keeper");
  callable(model::Kind::Operation, "z@keeper", "feed", {"std::string"}, "void");
  callable(model::Kind::Operation, "z@keeper", "clean", {"int"}, "");
  callable(model::Kind::Operation, "z@keeper", "count", {"std::vector<std::string>"}, "int");
  callable(model::Kind::Operation, "z@keeper", "rest", {}, "");
  callable(model::Kind::Operation, "z@keeper", "weigh", {"double"}, "double");
  callable(model::Kind::Operation, "z@keeper", "sort", {"int"}, "");
  callable(model::Kind::Operation, "z@keeper", "unsaid", {"int"}, "");
  type(model::Kind::Class, "z@Base");
  callable(model::Kind::Method, "z@Base", "rest", {"int"}, "");
  type(model::Kind::Class, "z@Keeper");
  m.relate({"realises", "z@Keeper", "z@keeper"});
  m.relate({"inherits", "z@Keeper", "z@Base"});
  callable(model::Kind::Method, "z@Keeper", "feed", {"string"}, "void");                   // the qualifier dropped: one
  callable(model::Kind::Method, "z@Keeper", "clean", {"long"}, "");                        // a parameter's type differs
  callable(model::Kind::Method, "z@Keeper", "count", {"std::set< std::string >"}, "int");  // vector and set differ
  callable(model::Kind::Attribute, "z@Keeper", "weigh", {}, "");                           // no method: nothing
  for (const std::string overload : {"sort(int)", "sort(int,bool)"}) {                     // two of one name: neither is the member
    m.declare({model::Kind::Method, "z@Keeper::" + overload, {}, {"sig.ds", 1}, false, "sort", {}, {{"a", "char", ""}}});
    m.relate({"contains", "z@Keeper", "z@Keeper::" + overload});
  }
  // a tie at one level: Twin's two bases both declare tie; ds takes the first written, Zed, though its id sorts after
  // Alpha's, and Zed's differs from the operation where Alpha's agrees
  type(model::Kind::Interface, "z@pair");
  callable(model::Kind::Operation, "z@pair", "tie", {"int"}, "int");
  type(model::Kind::Class, "z@Zed");
  callable(model::Kind::Method, "z@Zed", "tie", {"long"}, "int");
  type(model::Kind::Class, "z@Alpha");
  callable(model::Kind::Method, "z@Alpha", "tie", {"int"}, "int");
  type(model::Kind::Class, "z@Twin");
  m.relate({"realises", "z@Twin", "z@pair"});
  m.relate({"inherits", "z@Twin", "z@Zed"});
  m.relate({"inherits", "z@Twin", "z@Alpha"});
  std::vector<drift::core::finding::Finding> found;
  drift::ds::check::StructureChecks::run(Context(m), found);
  std::set<std::string> said;
  for (const auto& f : found)
    if (f.code == "W-INTERFACE-SIGNATURE") said.insert(f.message);
  EXPECT_EQ(said, (std::set<std::string>{
                      "z@Zed::tie takes and gives (long) -> int, and z@pair::tie, which z@Twin realises, takes and gives (int) -> int",
                      "z@Keeper::clean takes and gives (long) -> , and z@keeper::clean, which z@Keeper realises, takes and gives (int) -> ",
                      "z@Keeper::count takes and gives (set<string>) -> int, and z@keeper::count, which z@Keeper realises, takes and "
                      "gives (vector<string>) -> int",
                      "z@Base::rest takes and gives (int) -> , and z@keeper::rest, which z@Keeper realises, takes and gives () -> "}));
}

TEST_F(TestDsGeneratedChecks, TheGeneratedCountOutsideQuotesAgreesWithTheRuntimesSplitOnEveryEdge) {
  // DS-1088: the generated piecesOutsideQuotes, read through W-RULE-NO-CLAIM, against Values::splitOutsideQuotes, the
  // engine's and the store's, on each edge: a ; in quotes, a quote left open, a backslash, empty parts, nothing at all
  const std::vector<std::string> edges{
      R"(name(c) matches "^[^;]+$")", R"(a; "b; c)", R"("a\"; b)", "a;; ", ";;", "a; b", R"("a;b";"c;d")", R"(x "; y)",
  };
  model::Model m;
  std::set<std::string> expected;
  for (std::size_t i = 0; i < edges.size(); ++i) {
    const std::string id = "p@r" + std::to_string(i);
    m.declare({model::Kind::Rule, id, {{"holds", edges[i]}}, {"p.ds", static_cast<int>(i + 1)}, false, "r"});
    if (drift::dd::store::Values::splitOutsideQuotes(edges[i], ";").size() > 1) expected.insert(id);
  }
  std::vector<drift::core::finding::Finding> found;
  drift::ds::check::LogicChecks::run(Context(m), found);
  std::set<std::string> flagged;
  for (const auto& f : found)
    if (f.code == "W-RULE-NO-CLAIM") flagged.insert(f.subject);
  EXPECT_EQ(flagged, expected);
  EXPECT_EQ(expected, (std::set<std::string>{"p@r1", "p@r2", "p@r5", "p@r6"}));  // the table is not all one answer
}

TEST_F(TestDsGeneratedChecks, ADepthIsStarOrDigitsThatFitAnIntAsDsReadsANumber) {
  // DS-596: W-DIAGRAM-DEPTH over each edge against ds's own reading, Entity::number (digits, from_chars into an int,
  // DS-337): the int's bound and one past it, leading zeros, a run of digits too long, a sign, a word, nothing
  const std::vector<std::string> depths{"*",  "0",  "007",  "2147483647", "2147483648", "0002147483647", "0002147483648", "99999999999",
                                        "-1", "+3", "lots", "**",         "",           "1999999999",    "2147483650"};
  const auto number = [](const std::string& t) {
    int read = 0;
    return !t.empty() && t.find_first_not_of("0123456789") == std::string::npos &&
           std::from_chars(t.data(), t.data() + t.size(), read).ec == std::errc();
  };
  model::Model m;
  std::set<std::string> expected;
  for (std::size_t i = 0; i < depths.size(); ++i) {
    const std::string id = "p@d" + std::to_string(i);
    m.declare({model::Kind::Diagram, id, {{"depth", depths[i]}}, {"p.ds", static_cast<int>(i + 1)}, false, "d" + std::to_string(i)});
    if (depths[i] != "*" && !number(depths[i])) expected.insert(id);
  }
  std::vector<drift::core::finding::Finding> found;
  drift::ds::check::ViewChecks::run(Context(m), found);
  std::set<std::string> flagged;
  for (const auto& f : found)
    if (f.code == "W-DIAGRAM-DEPTH") flagged.insert(f.subject);
  EXPECT_EQ(flagged, expected);
  EXPECT_EQ(expected.size(), 9u);  // 2147483648 and longer, sign, word, ** and nothing: the table is not all one answer
}

TEST_F(TestDsGeneratedChecks, NeighboursAreDigitsThatFitAnIntAsDsReadsANumberWithNoStar) {
  // DS-1107: W-DIAGRAM-NEIGHBOURS over the same edges, read as depth is but with no * of its own (DiagramCheck reads it
  // with Entity::number alone, DS-362). on the values of ds's own probe (driftspec tests/identity/probe-neighbours), ds at DS_VERSION says:
  // 2, 0002 and 2147483647 nothing; 2147483648, two, -1, * and 1.5 each a finding
  const std::vector<std::string> written{"*",  "0",  "007",  "2147483647", "2147483648", "0002147483647", "0002147483648", "99999999999",
                                         "-1", "+3", "lots", "**",         "1.5",        "1999999999",    "2147483650"};
  const auto number = [](const std::string& t) {
    int read = 0;
    return !t.empty() && t.find_first_not_of("0123456789") == std::string::npos &&
           std::from_chars(t.data(), t.data() + t.size(), read).ec == std::errc();
  };
  model::Model m;
  std::set<std::string> expected;
  for (std::size_t i = 0; i < written.size(); ++i) {
    const std::string id = "p@n" + std::to_string(i);
    m.declare({model::Kind::Diagram, id, {{"neighbours", written[i]}}, {"p.ds", static_cast<int>(i + 1)}, false, "n" + std::to_string(i)});
    if (!number(written[i])) expected.insert(id);
  }
  std::vector<drift::core::finding::Finding> found;
  std::set<std::string> said;
  drift::ds::check::ViewChecks::run(Context(m), found);
  for (const auto& f : found)
    if (f.code == "W-DIAGRAM-NEIGHBOURS") said.insert(f.subject);
  EXPECT_EQ(said, expected);
  EXPECT_EQ(expected.size(), 10u);  // the depth's nine, a fraction for nothing, and * besides
}
