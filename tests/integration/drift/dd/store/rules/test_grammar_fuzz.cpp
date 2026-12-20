// The rule parser against ds's own grammar, by fuzzing (DS-960): clauses made at random from the grammar's productions
// (grammar.js rule_for .. arg_atom), and the same clauses broken by a token dropped, doubled or swapped, are written
// into a design and read by the installed ds. Where ds reports E-SYNTAX, drift::dd::store::rules::Parser refuses the
// clause; where ds exports the field as written, the parser reads it; where ds reads less (what is left after a
// clause starts another statement: ds's statements are not lines), the parser refuses the whole and reads what ds
// exported. Seeded, so a failure repeats; DD_RULE_FUZZ_CASES runs more. Where no ds is on the PATH (or
// DD_RULE_FUZZ_DS names none), the test skips saying so.
#include <gtest/gtest.h>

#include <nlohmann/json.hpp>

#include <array>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include <unistd.h>

#include "drift/dd/store/rules/Parser.hpp"
#include "drift/dd/store/rules/SyntaxError.hpp"

namespace fs = std::filesystem;
using drift::dd::store::rules::Parser;
using drift::dd::store::rules::SyntaxError;

class TestGrammarFuzz : public ::testing::Test {
 public:
  /// A clause: its keyword (for, where, holds, never, if) and its tokens.
  struct Clause {
    std::string keyword;
    std::vector<std::string> tokens;
    std::string text() const {
      std::string out;
      for (const std::string& t : tokens) {
        const bool tight = t == "," || t == ")" || t == "(" || t == "." || t == "::" ||
                           (!out.empty() && (out.back() == '(' || out.back() == '.' || out.back() == '@' ||
                                             out.compare(out.size() - std::min<std::size_t>(2, out.size()), 2, "::") == 0));
        out += (out.empty() || (tight && t != "(") || (t == "(" && false) ? "" : " ") + t;
      }
      return out;
    }
  };

  explicit TestGrammarFuzz() : rng_(960) {}

  std::string pick(const std::vector<std::string>& from) { return from[rng_() % from.size()]; }
  bool coin(int in) { return rng_() % in == 0; }

  // a name, sometimes one the grammar also spells as a keyword
  std::string name() {
    static const std::vector<std::string> kNames = {"c", "m", "x", "a-b", "r2", "t_1", "uses", "refs", "owns", "on",
                                                    "class", "module", "is", "in", "not", "name", "id", "kind",
                                                    "arg", "matches", "true", "false", "holds"};
    return coin(4) ? pick(kNames) : pick({"c", "m", "x", "k", "d"});
  }

  void qualified(std::vector<std::string>& out) {
    if (coin(4)) out.push_back(pick({"p@", "shop@"}));
    out.push_back(name());
    while (coin(5)) {
      out.push_back("::");
      out.push_back(coin(6) ? "*" : name());
    }
  }

  void term(std::vector<std::string>& out) {
    switch (rng_() % 7) {
      case 0: out.insert(out.end(), {pick({"name", "id", "kind"}), "(", name(), ")"}); break;
      case 1: out.insert(out.end(), {name(), ".", name()}); break;
      case 2: out.push_back(pick({"true", "false"})); break;
      case 3: out.push_back(pick({"3", "-1", "2.5", "0"})); break;
      case 4: out.push_back(pick({"\"x\"", "\"\"", "\"^I[A-Z]\""})); break;
      default: qualified(out);
    }
  }

  void literal(std::vector<std::string>& out) {
    if (coin(4)) out.push_back("not");
    switch (rng_() % 6) {
      case 0: qualified(out); out.push_back(name()); qualified(out); break;
      case 1: qualified(out); out.push_back("is"); out.push_back(name()); break;
      case 2: qualified(out); out.push_back("in"); qualified(out); break;
      case 3: term(out); out.push_back(pick({"=", "!=", "<", "<=", ">", ">=", "matches"})); term(out); break;
      case 4:
        qualified(out);
        out.push_back("(");
        qualified(out);
        while (coin(2)) { out.push_back(","); qualified(out); }
        out.push_back(")");
        break;
      default:
        out.insert(out.end(), {"arg", "("});
        qualified(out);
        out.insert(out.end(), {",", name(), ","});
        term(out);
        out.push_back(")");
    }
  }

  Clause clause() {
    Clause c{pick({"for", "where", "holds", "never", "if"}), {}};
    do {
      if (!c.tokens.empty()) c.tokens.push_back(",");
      if (c.keyword == "for") {
        c.tokens.push_back(name());
        c.tokens.push_back(name());
        if (coin(2)) { c.tokens.push_back("in"); qualified(c.tokens); }
      } else {
        literal(c.tokens);
      }
    } while (coin(3));
    if (coin(2)) broken(c.tokens);
    return c;
  }

  // a token dropped, doubled or swapped with the next, or a stray mark put in
  void broken(std::vector<std::string>& t) {
    const std::size_t i = rng_() % t.size();
    switch (rng_() % 4) {
      case 0: t.erase(t.begin() + static_cast<long>(i)); break;
      case 1: t.insert(t.begin() + static_cast<long>(i), t[i]); break;
      case 2: if (i + 1 < t.size()) std::swap(t[i], t[i + 1]); break;
      default: t.insert(t.begin() + static_cast<long>(i), pick({"(", ")", ",", "=", "::", "."}));
    }
  }

  /// Whether the parser reads `text` as the clause `keyword`'s.
  static bool parses(const std::string& keyword, const std::string& text) {
    try {
      if (keyword == "for") Parser::ranges(text);
      else if (keyword == "if") Parser::cases(text);
      else Parser::literals(text);
      return true;
    } catch (const SyntaxError&) {
      return false;
    }
  }

  /// What ds reads of a design that writes the clause: nothing (E-SYNTAX), or the field it exports for it.
  std::optional<std::string> dsReads(const std::string& ds, const Clause& c) const {
    const fs::path dir = folder();
    fs::remove_all(dir);
    fs::create_directories(dir);
    std::ofstream(dir / "p.ds") << "package p {\n  module m {\n"
                                << (c.keyword == "if" ? "    definition d(a, b) {\n      if "
                                                       : c.keyword == "for" ? "    rule r {\n      for "
                                                                            : "    rule r {\n      for class c\n      " + c.keyword + " ")
                                << c.text() << "\n    }\n  }\n}\n";
    if (run(ds + " check " + dir.string() + " 2>&1").find("E-SYNTAX") != std::string::npos) return std::nullopt;
    const auto model = nlohmann::json::parse(run(ds + " export " + dir.string() + " 2>/dev/null"), nullptr, false);
    if (model.is_discarded()) return std::nullopt;
    for (const auto& e : model["entities"])
      if (e["kind"] == (c.keyword == "if" ? "definition" : "rule"))
        return e["fields"].value(c.keyword, std::string());
    return std::string();
  }

  /// The folder the design is written in, this process's own: two runs on one host (cpp-test and cpp-core-main,
  /// DS-1352) wrote each other's design into one shared folder and ds read the other's clause (DS-1336).
  static fs::path folder() { return fs::temp_directory_path() / ("dd-rule-fuzz-" + std::to_string(::getpid())); }

  void TearDown() override { fs::remove_all(folder()); }

  static std::string run(const std::string& command) {
    std::string out;
    FILE* pipe = popen(command.c_str(), "r");
    if (!pipe) return out;
    std::array<char, 4096> buffer{};
    for (std::size_t n; (n = std::fread(buffer.data(), 1, buffer.size(), pipe)) > 0;) out.append(buffer.data(), n);
    pclose(pipe);
    return out;
  }

  static std::string ds() {
    const char* named = std::getenv("DD_RULE_FUZZ_DS");
    const std::string command = named ? named : "ds";
    return run(command + " --version 2>/dev/null").rfind("ds ", 0) == 0 ? command : "";
  }

 private:
  std::mt19937 rng_;
};

TEST_F(TestGrammarFuzz, TheParserReadsWhatDsReadsAndRefusesWhatItRefuses) {
  const std::string command = ds();
  if (command.empty()) GTEST_SKIP() << "no ds on the PATH (DD_RULE_FUZZ_DS names another): nothing to hold the parser to";
  const char* asked = std::getenv("DD_RULE_FUZZ_CASES");
  const int cases = asked ? std::atoi(asked) : 150;
  int read = 0;
  for (int k = 0; k < cases; ++k) {
    const Clause c = clause();
    const bool ours = parses(c.keyword, c.text());
    read += ours;
    const std::optional<std::string> theirs = dsReads(command, c);
    const std::string written = c.keyword + " " + c.text();
    if (!theirs) {
      EXPECT_FALSE(ours) << "case " << k << ": ds refuses " << written;
    } else if (*theirs == c.text()) {
      EXPECT_TRUE(ours) << "case " << k << ": ds reads " << written;
    } else {
      EXPECT_FALSE(ours) << "case " << k << ": ds reads only '" << *theirs << "' of " << written;
      if (!theirs->empty()) {
        EXPECT_TRUE(parses(c.keyword, *theirs)) << "case " << k << ": ds reads '" << *theirs << "'";
      }
    }
  }
  RecordProperty("read", read);
  EXPECT_GT(read, cases / 5) << "the fuzzer made too few clauses either reads";
  EXPECT_LT(read, cases) << "the fuzzer broke no clause";
}
