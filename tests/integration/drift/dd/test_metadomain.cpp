// dd reads itself (DS-1331, REQ-01693-1): the metadomain in domains/driftdomain describes the constructs dd's reader
// accepts. The grammar's node types (grammar/src/node-types.json, generated from grammar.js with the parser) are the
// oracle: walked from source_file, every construct above the rule language and the values is a kind of the metadomain
// named as the grammar names it ('-' for '_'), and no kind names another; each field of a construct is a member of its
// kind, and each construct it holds a target of one of its contains refs. dd read, dd check and dd scene take it as
// they take any domain.
#include <gtest/gtest.h>

#include <algorithm>
#include <deque>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/DesignLanguage.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;
using drift::dd::Json;

namespace {

/// The rule language's nodes: an expression is text in the metadomain, read by dd and not described.
const std::set<std::string> kExpressions = {"implies", "or",  "and",   "not",  "comparison", "any",
                                            "all",     "first", "count", "call", "member",     "parenthesized"};
/// The tokens a construct's fields hold: names, strings, numbers.
const std::set<std::string> kTokens = {"name",           "qualified_name", "dotted_name", "path", "qualified_path",
                                       "spec_name",      "key",            "string",      "number", "boolean",
                                       "comment",        "any_kind"};
/// The values a construct writes, text in the metadomain: a meaning, a literal list or map, a type, a multiplicity, a
/// union of kinds, a chain of states and a notation entry's terms.
const std::set<std::string> kValues = {"doc", "list", "map", "type", "multiplicity", "union", "chain", "flag", "badge", "tip"};
/// The clauses of a rule of the design and of a definition, text in the metadomain as an expression is (DS-1379).
const std::set<std::string> kClauses = {"rule_text",  "line_text",  "rule_severity", "rule_for",       "rule_where",
                                        "rule_holds", "rule_never", "rule_literal",  "definition_case"};
std::string text(const fs::path& path) {
  std::ifstream in(path, std::ios::binary);
  std::ostringstream out;
  out << in.rdbuf();
  return out.str();
}

std::string kindName(std::string construct) {
  std::replace(construct.begin(), construct.end(), '_', '-');
  return construct;
}

/// The kind's own name: files.domain is domain.
std::string bare(const std::string& name) {
  const auto dot = name.rfind('.');
  return dot == std::string::npos ? name : name.substr(dot + 1);
}

bool structural(const std::string& type) {
  return !kExpressions.count(type) && !kTokens.count(type) && !kValues.count(type) && !kClauses.count(type);
}

/// A grammar construct as node-types.json gives it: its fields (name to the node types each holds) and the node
/// types it holds with no field.
struct Construct {
  std::map<std::string, std::vector<std::string>> fields;
  std::vector<std::string> children;
};

class TestMetadomain : public testing::Test {
 protected:
  static void SetUpTestSuite() {
    const Json nodes = Json::parse(text(DD_GRAMMAR_NODE_TYPES));
    std::map<std::string, Json> named;
    for (const Json& node : nodes)
      if (node.value("named", false)) named[node["type"].get<std::string>()] = node;
    const auto typesOf = [](const Json& holder) {
      std::vector<std::string> types;
      for (const Json& type : holder["types"]) types.push_back(type["type"].get<std::string>());
      return types;
    };
    std::deque<std::string> todo = {"source_file"};
    while (!todo.empty()) {
      const std::string type = todo.front();
      todo.pop_front();
      if (constructs_.count(type)) continue;
      Construct& construct = constructs_[type];
      const Json& node = named.at(type);
      if (node.contains("fields"))
        for (const auto& [field, holder] : node["fields"].items()) construct.fields[field] = typesOf(holder);
      if (node.contains("children"))
        for (const std::string& child : typesOf(node["children"])) {
          construct.children.push_back(child);
        }
      for (const auto& [field, types] : construct.fields)
        for (const std::string& held : types)
          if (named.count(held) && structural(held)) todo.push_back(held);
      for (const std::string& held : construct.children)
        if (named.count(held) && structural(held)) todo.push_back(held);
    }
    const Json document = drift::dd::Reader::document(drift::dd::Reader::files({DD_METADOMAIN}));
    for (const Json& domain : document["domains"])
      if (domain["name"] == "driftdomain")
        for (const Json& entity : domain["entities"]) kinds_[bare(entity["name"].get<std::string>())] = entity;
  }

  /// The member of a kind by its name, attribute or ref; null when it has none.
  static Json member(const Json& kind, const std::string& name) {
    for (const char* list : {"attributes", "refs"})
      for (const Json& one : kind[list])
        if (one["name"] == name) return one;
    return nullptr;
  }

  /// Whether one of the kind's contains refs may point at the kind named.
  static bool contains(const Json& kind, const std::string& held) {
    for (const Json& ref : kind["refs"]) {
      if (ref.value("base", "") != "contains") continue;
      const Json& target = ref["target"];
      if (target.is_array()) {
        for (const Json& one : target)
          if (bare(one.get<std::string>()) == held) return true;
      } else if (target.is_string() && bare(target.get<std::string>()) == held) {
        return true;
      }
    }
    return false;
  }

  static int run(const std::vector<std::string>& arguments, std::string& out, std::string& err) {
    std::ostringstream o, e;
    const int code = drift::dd::Commands::run(arguments, o, e);
    out = o.str();
    err = e.str();
    return code;
  }

  static int check(const std::vector<std::string>& named, std::string& out, std::string& err) {
    std::ostringstream o, e;
    const int code = support::EngineCheck::run(named, o, e);
    out = o.str();
    err = e.str();
    return code;
  }

  static fs::path fixture(const std::string& name) { return fs::path(DD_METADOMAIN_FIXTURES) / name; }

  static inline std::map<std::string, Construct> constructs_;
  static inline std::map<std::string, Json> kinds_;
};

TEST_F(TestMetadomain, NamesAKindForEveryConstructOfTheGrammarAndNoOther) {
  ASSERT_GT(constructs_.size(), 30u) << "the grammar's node types were not walked";
  std::set<std::string> expected;
  for (const auto& [type, construct] : constructs_) expected.insert(kindName(type));
  for (const std::string& kind : expected) EXPECT_TRUE(kinds_.count(kind)) << "the grammar has " << kind << ", the metadomain no kind of it";
  for (const auto& [kind, entity] : kinds_)
    EXPECT_TRUE(expected.count(kind)) << "the metadomain has " << kind << ", the grammar no construct of it";
}

TEST_F(TestMetadomain, GivesEachFieldOfAConstructAMemberOfItsKind) {
  for (const auto& [type, construct] : constructs_) {
    if (!kinds_.count(kindName(type))) continue;  // told by the test above
    const Json& kind = kinds_.at(kindName(type));
    for (const auto& [field, types] : construct.fields) {
      const Json one = member(kind, field);
      EXPECT_FALSE(one.is_null()) << kindName(type) << " has no member " << field << ", a field of " << type;
      for (const std::string& held : types)
        if (structural(held) && constructs_.count(held))
          EXPECT_TRUE(!one.is_null() && one.contains("target")) << kindName(type) << "." << field << " holds " << held << ": a ref";
    }
  }
}

TEST_F(TestMetadomain, HoldsEachConstructAConstructHoldsByAContainsRef) {
  for (const auto& [type, construct] : constructs_) {
    if (!kinds_.count(kindName(type))) continue;
    const Json& kind = kinds_.at(kindName(type));
    for (const std::string& held : construct.children)
      if (structural(held) && constructs_.count(held))
        EXPECT_TRUE(contains(kind, kindName(held))) << kindName(type) << " holds " << kindName(held) << " by no contains ref";
  }
}

TEST_F(TestMetadomain, DdReadGivesItsDocumentWithNoError) {
  std::string out, err;
  EXPECT_EQ(run({"read", DD_METADOMAIN}, out, err), 0) << err;
  EXPECT_TRUE(err.empty()) << err;
  const Json document = Json::parse(out);
  ASSERT_EQ(document["domains"].size(), 1u);
  EXPECT_EQ(document["domains"][0]["name"], "driftdomain");
}

TEST_F(TestMetadomain, DdCheckFindsNothingInADomainWrittenAsItsInstances) {
  std::string out, err;
  EXPECT_EQ(check({DD_METADOMAIN, fixture("shop.dd").string()}, out, err), 0) << out << err;
  EXPECT_TRUE(err.empty()) << err;
  EXPECT_EQ(Json::parse(out)["findings"], Json::array()) << out;
}

TEST_F(TestMetadomain, DdCheckFindsWhatABrokenDomainBreaks) {
  std::string out, err;
  EXPECT_EQ(check({DD_METADOMAIN, fixture("broken.dd").string()}, out, err), 1) << out << err;
  const Json findings = Json::parse(out)["findings"];
  std::vector<std::string> found;
  for (const Json& finding : findings)
    found.push_back(finding["code"].get<std::string>() + " " + finding["subject"].get<std::string>());
  EXPECT_EQ(found, (std::vector<std::string>{"E-ATTR-MISSING driftdomain:shop", "E-REF-KIND driftdomain:order",
                                             "E-ATTR-TYPE driftdomain:loud"}));
}

// DS-1204: dd takes a trait where a diagnostic binds each instance of a kind, and refuses it in a cycle and in a group
TEST_F(TestMetadomain, DdCheckTakesADiagnosticOverATraitAndNoCycleNorGroupOfOne) {
  std::string out, err;
  EXPECT_EQ(check({DD_METADOMAIN, fixture("trait.dd").string()}, out, err), 1) << out << err;
  std::vector<std::string> found;
  const Json document = Json::parse(out);
  for (const Json& finding : document["findings"]) found.push_back(finding["code"].get<std::string>() + " " + finding["subject"].get<std::string>());
  EXPECT_EQ(found, (std::vector<std::string>{"E-REF-KIND driftdomain:a-cycle", "E-REF-KIND driftdomain:a-group"})) << out;
}

// DS-1204: the rules of a design are over the metadomain's kinds (REQ-01785-1): each word dd reads them by, of the evaluator's
// language and of the facts, is one the metadomain has
TEST_F(TestMetadomain, HasEachWordTheRulesOfADesignRead) {
  const drift::dd::DesignLanguage language;
  std::map<std::string, std::string> types;  // each attribute of the kinds a rule speaks of, to its type
  for (const std::string& kind : drift::dd::DesignLanguage::kinds()) {
    ASSERT_TRUE(kinds_.count(kind)) << kind << " is a kind of the rules, and none of the metadomain";
    for (const Json& a : kinds_.at(kind)["attributes"]) types[a["name"].get<std::string>()] = a["type"].dump();
  }
  for (const std::string& field : language.fields()) EXPECT_TRUE(types.count(field)) << "no kind has the field " << field;
  for (const std::string& flag : drift::dd::DesignLanguage::flags())
    EXPECT_TRUE(types.count(flag) && types.at(flag) == "\"bool\"") << flag << " is a mark of no kind";
  for (const char* relation : {"base", "target"})  // written as a ref: it joins what the ref does
    for (const std::string& from : drift::dd::DesignLanguage::kinds()) {
      if (!language.joins(relation, from, true)) continue;
      const Json ref = member(kinds_.at(from), relation);
      ASSERT_TRUE(ref.is_object() && ref.contains("target")) << from << " has no ref " << relation;
      const Json targets = ref["target"].is_array() ? ref["target"] : Json::array({ref["target"]});
      for (const std::string& to : drift::dd::DesignLanguage::kinds())  // a rule reads a ref to a trait only to refuse it (REQ-01803-1)
        if (language.joins(relation, to, false) && !(relation == std::string("target") && to == "trait"))
          EXPECT_TRUE(std::any_of(targets.begin(), targets.end(), [&](const Json& t) { return bare(t.get<std::string>()) == to; }))
              << from << "." << relation << " names no " << to;
    }
  drift::dd::DesignFacts facts(Json::object());
  const auto& words = facts.facts();
  ASSERT_GT(words.fields(), 0u);
  for (std::uint32_t k = 0; k < words.kinds(); ++k) EXPECT_TRUE(kinds_.count(std::string(words.kindName(k)))) << words.kindName(k);
  for (std::uint32_t f = 0; f < words.fields(); ++f) {
    const std::string name(words.fieldName(f));
    if (name.front() != '@') EXPECT_TRUE(types.count(name)) << "the facts have the field " << name << ", the metadomain does not";
  }
}

TEST_F(TestMetadomain, DdSceneDrawsEveryKind) {
  std::string out, err;
  ASSERT_EQ(run({"scene", "-f", "json", DD_METADOMAIN}, out, err), 0) << err;
  const Json scene = Json::parse(out);
  ASSERT_TRUE(scene.contains("nodes")) << out.substr(0, 200);
  std::set<std::string> drawn;  // each node's identity, its first column
  for (const Json& n : scene["nodes"]) drawn.insert(n[0].get<std::string>());
  for (const auto& [kind, entity] : kinds_)
    EXPECT_TRUE(drawn.count("driftdomain:" + entity["name"].get<std::string>())) << kind << " is not drawn";
}

}  // namespace
