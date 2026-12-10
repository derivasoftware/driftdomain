// The driftspec domain says what ds reports (DS-1027): tests/fixtures/engine/driftspec/ds holds one case of each of the
// domain's 15 codes as ds writes it (shop.ds), the same workspace as dd reads it (shop.instances.json, from ds's export),
// what ds 0.3.44 reports of it (shop.ds.json) and the table from ds's ids to dd's names (shop.names.json). dd check over
// domains/driftspec gives the findings ds gives, each with ds's code, subject, message and line, save the differences
// the domain's language cannot say, each named here with its reason.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"

namespace fs = std::filesystem;
using drift::dd::Json;

class TestDriftspecAsDs : public ::testing::Test {
 public:
  static fs::path dir() { return fs::path(DD_ENGINE_FIXTURES) / "driftspec" / "ds"; }

  static Json read(const fs::path& path) {
    std::ifstream in(path);
    return Json::parse(in);
  }

  /// The codes the domain checks: ds reports others, which are not the domain's.
  static bool ours(const std::string& code) {
    static const std::set<std::string> codes = {
        "E-DATACLASS-ABSTRACT",  "E-INHERITANCE-CYCLE", "E-MSG-ARITY",          "E-REFINES-CYCLE",       "W-DEFINITION-NO-CASE",
        "W-DIAGRAM-DEPTH",       "W-FIELD-UNKNOWN",     "W-LANGUAGE-UNKNOWN",   "W-PARENT-IGNORED",      "W-REQ-NO-VERIFICATION",
        "W-RULE-NO-CLAIM",       "W-RULE-NO-REQUIREMENT", "W-USECASE-UNREALISED", "W-VER-NO-TEST",       "W-WALK-EMPTY"};
    return codes.count(code) > 0;
  }

  /// "code | subject | message" of each finding of the domain's codes, the line beside it.
  using Said = std::multimap<std::string, int>;

  /// ds's findings and coverage, its ids written as dd names them: an id, or a diagram's or a step's as ds's messages
  /// write it, without diagram: (Identity::diagramName, DS-1031), where that is not dd's name already.
  static Said ds() {
    const Json recorded = read(dir() / "shop.ds.json");
    const Json names = read(dir() / "shop.names.json");  // longest id first, so no id is replaced inside a longer one
    const auto replaced = [](std::string& text, const std::string& id, const std::string& name) {
      for (std::size_t at = text.find(id); at != std::string::npos; at = text.find(id, at + name.size()))
        text.replace(at, id.size(), name);
    };
    const auto named = [&](std::string text) {
      static const std::string kDiagram = "diagram:";
      for (const auto& [id, name] : names.items()) {
        replaced(text, id, name.get<std::string>());
        if (id.rfind(kDiagram, 0) == 0 && id.substr(kDiagram.size()) != name.get<std::string>())
          replaced(text, id.substr(kDiagram.size()), name.get<std::string>());
      }
      return text;
    };
    Said out;
    for (const char* list : {"findings", "coverage"})
      for (const Json& f : recorded[list])
        if (ours(f["code"].get<std::string>()))
          out.emplace(f["code"].get<std::string>() + " | " + named(f["subject"].get<std::string>()) + " | " +
                          named(f["message"].get<std::string>()),
                      f["line"].get<int>());
    return out;
  }

  /// dd check's findings and coverage over the domain, the subject without its domain.
  static Said dd() {
    std::ostringstream out, err;
    drift::dd::Commands::run({"check", (fs::path(DD_DOMAINS) / "driftspec").string(), (dir() / "shop.instances.json").string()},
                             out, err);
    const Json checked = Json::parse(out.str());
    Said said;
    for (const char* list : {"findings", "coverage"})
      for (const Json& f : checked[list])
        if (ours(f["code"].get<std::string>())) {
          const std::string subject = f["subject"].get<std::string>();
          said.emplace(f["code"].get<std::string>() + " | " + subject.substr(subject.find(':') + 1) + " | " +
                           f["message"].get<std::string>(),
                       f["location"]["line"].get<int>());
        }
    return said;
  }
};

/// Each of ds's findings is dd's, word for word and at its line (REQ-01330-1), save what the domain cannot say: a step's
/// name as written after step, which the domain does not hold; a call to an operation with a default parameter, as the
/// language has no count of the members that pass, so the domain does not judge it; and the place of a finding whose
/// subject is not where ds reports it (a cycle at the ref that closes it, a dataclass at the abstract member, an arity
/// at the message), as a finding's subject and its place are one entity in the domain's language.
TEST_F(TestDriftspecAsDs, DdCheckGivesWhatDsGivesSaveWhatTheDomainCannotSay) {
  const Said ds = TestDriftspecAsDs::ds();
  const Said dd = TestDriftspecAsDs::dd();
  ASSERT_EQ(ds.size(), 36u);  // 32, and DS-1031's four fields no kind declares (a rule, a definition, a sequence, a step)
  const std::set<std::string> ds_alone = {"E-MSG-ARITY | pad | pad takes 1 to 2 parameters, 3 given"};
  ASSERT_EQ(dd.size(), ds.size() - ds_alone.size());
  const std::map<std::string, std::string> unsaid = {  // ds's message -> dd's: the step's written name
      {"W-WALK-EMPTY | WALK_Shop.2 | WALK_Shop.2 (Second) says nothing: write text: <a sentence>",
       "W-WALK-EMPTY | WALK_Shop.2 | WALK_Shop.2 says nothing: write text: <a sentence>"},
      {"W-WALK-EMPTY | WALK_Shop.3 | WALK_Shop.3 (Third) shows no diagram: write show: <diagram>",
       "W-WALK-EMPTY | WALK_Shop.3 | WALK_Shop.3 shows no diagram: write show: <diagram>"}};
  const std::set<std::string> elsewhere = {  // reported at its subject: ds's line is another entity's
      "E-REFINES-CYCLE | REQ-00003-1 | a cycle: REQ-00003-1 refines REQ-00004-1 refines REQ-00003-1",
      "E-INHERITANCE-CYCLE | UC-00001-1 | a cycle: UC-00001-1 derives from UC-00002-1 derives from UC-00001-1",
      "E-INHERITANCE-CYCLE | Left | a cycle: Left derives from Right derives from Left",
      "E-DATACLASS-ABSTRACT | Point | Point is a dataclass: a value type has no abstract methods (norm)",
      "E-MSG-ARITY | add | add takes 2 parameters, 1 given"};
  std::set<std::string> lines_apart;
  for (const auto& [said, line] : ds) {
    if (ds_alone.count(said)) {
      EXPECT_EQ(dd.count(said), 0u) << said;
      continue;
    }
    const auto renamed = unsaid.find(said);
    const std::string expected = renamed == unsaid.end() ? said : renamed->second;
    const auto found = dd.find(expected);
    ASSERT_NE(found, dd.end()) << "dd does not say: " << said;
    EXPECT_EQ(dd.count(expected), ds.count(said)) << said;
    if (found->second != line) lines_apart.insert(expected);
  }
  EXPECT_EQ(lines_apart, elsewhere);
}
