// The rule parser held to ds's grammar corpus (DS-960): every rule and definition clause in the sources of
// tests/fixtures/rules/corpus (ds's grammar/test/corpus, copied) read by drift::dd::store::rules::Parser gives the tree
// tree-sitter writes for it there, so the hand parser and ds's grammar cannot drift silently.
#include <gtest/gtest.h>

#include <fstream>
#include <regex>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Parser.hpp"
#include "drift/dd/store/rules/Tree.hpp"

using drift::dd::store::rules::Parser;
using drift::dd::store::rules::Tree;

class TestCorpus : public ::testing::Test {
 public:
  /// One clause of a rule or a definition: its keyword and its text.
  struct Clause {
    std::string keyword;
    std::string text;
  };

  static std::string read(const std::string& file) {
    std::ifstream in(std::string(DD_RULES_FIXTURES) + "/corpus/" + file);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }

  /// The corpus's cases: (source, expected tree), split at its ==== headers and its ---.
  static std::vector<std::pair<std::string, std::string>> cases(const std::string& text) {
    static const std::regex kHeader("\n?=+\n[^\n]*\n=+\n");
    std::vector<std::pair<std::string, std::string>> out;
    std::sregex_token_iterator it(text.begin(), text.end(), kHeader, -1), end;
    for (; it != end; ++it) {
      const std::string body = *it;
      const std::size_t cut = body.find("\n---\n");
      if (cut != std::string::npos) out.emplace_back(body.substr(0, cut), body.substr(cut + 5));
    }
    return out;
  }

  /// The clauses inside the rules, definitions and (table) diagrams of a source, in order.
  static std::vector<Clause> clauses(const std::string& source) {
    static const std::regex kOpen(R"(^\s*(rule|definition|diagram)\b.*\{\s*$)");  // a table diagram ranges too
    static const std::regex kClause(R"(^\s*(for|where|holds|never|if)\s+(.*?)\s*$)");
    std::vector<Clause> out;
    std::istringstream in(source);
    int depth = 0;  // inside a rule or a definition: the braces open since it opened
    for (std::string line; std::getline(in, line);) {
      std::smatch m;
      if (depth == 0 && std::regex_match(line, kOpen)) {
        depth = 1;
        continue;
      }
      if (depth == 0) continue;
      if (depth == 1 && std::regex_match(line, m, kClause)) out.push_back({m[1], m[2]});
      for (const char c : line) depth += c == '{' ? 1 : c == '}' ? -1 : 0;
    }
    return out;
  }

  /// The tree's clause nodes in order, each on one line.
  static std::vector<std::string> nodes(const std::string& tree) {
    const std::string flat = std::regex_replace(std::regex_replace(tree, std::regex(R"(\s+)"), " "), std::regex(R"(\( )"), "(");
    static const std::regex kNode(R"(\((rule_for|rule_where|rule_holds|rule_never|definition_case)\b)");
    std::vector<std::string> out;
    for (std::sregex_iterator it(flat.begin(), flat.end(), kNode), end; it != end; ++it) {
      std::size_t i = static_cast<std::size_t>(it->position());
      int depth = 0;
      std::size_t from = i;
      do {
        depth += flat[i] == '(' ? 1 : flat[i] == ')' ? -1 : 0;
        ++i;
      } while (depth > 0 && i < flat.size());
      out.push_back(std::regex_replace(flat.substr(from, i - from), std::regex(R"( \))"), ")"));
    }
    return out;
  }

  /// The card that brings a clause of ds's grammar to dd's parser, for a clause it does not read yet; else nullptr.
  static const char* waits(const Clause& c) {
    if (c.keyword == "for" && c.text.find('|') != std::string::npos) return "DS-1197";  // for function|method f (DS-1143)
    if (c.text.find("has(") != std::string::npos) return "DS-1198";                     // has(x.f, v) (DS-1142)
    return nullptr;
  }

  /// The tree the parser gives a clause.
  static std::string parsed(const Clause& c) {
    if (c.keyword == "for") return Tree::of(Parser::ranges(c.text));
    if (c.keyword == "if") return Tree::of("definition_case", Parser::literals(c.text));
    return Tree::of("rule_" + c.keyword, Parser::literals(c.text));
  }
};

TEST_F(TestCorpus, EveryClauseOfTheCorpusReadsAsTreeSitterReadsIt) {
  int held = 0;
  int waiting = 0;  // the clauses waits() names
  for (const char* file : {"logic.txt", "details.txt"}) {
    for (const auto& [source, tree] : cases(read(file))) {
      const std::vector<Clause> written = clauses(source);
      const std::vector<std::string> expected = nodes(tree);
      ASSERT_EQ(written.size(), expected.size()) << file << ":\n" << source;
      for (std::size_t k = 0; k < written.size(); ++k, ++held) {
        // ds's grammar at DS_VERSION reads what dd's parser does not yet: each such clause is named by the card that
        // brings it to dd, and the parser must still refuse it, so once it reads it this line fails and the entry goes
        if (const char* card = waits(written[k])) {
          EXPECT_ANY_THROW(parsed(written[k])) << card << " is done: drop its entry in waits(). " << written[k].text;
          ++waiting;
          continue;
        }
        EXPECT_EQ(parsed(written[k]), expected[k]) << file << ": " << written[k].keyword << " " << written[k].text;
      }
    }
  }
  EXPECT_GE(held, 20) << "the corpus lost its rules";
  EXPECT_LE(waiting, 3) << "the corpus's cases of DS-1143 and DS-1142 are the only ones that wait";
  RecordProperty("clauses", held);
}
