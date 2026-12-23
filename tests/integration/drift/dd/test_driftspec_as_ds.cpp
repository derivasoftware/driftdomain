// The driftspec domain says what ds reports (DS-1027): tests/fixtures/engine/driftspec/ds holds one case of each of the
// domain's 17 codes as ds writes it (shop.ds), the same workspace as dd reads it (shop.instances.json, from ds's export),
// what ds at DS_VERSION reports of it (shop.ds.json) and the table from ds's ids to dd's names (shop.names.json). dd check over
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
#include "support/EngineCheck.hpp"
#include "support/Scratch.hpp"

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
        "W-RULE-NO-CLAIM",       "W-RULE-NO-REQUIREMENT", "W-USECASE-UNREALISED", "W-VER-NO-TEST",       "W-WALK-EMPTY",
        "W-INTERFACE-SIGNATURE", "W-FIELD-VALUE"};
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
    support::EngineCheck::run({(fs::path(DD_DOMAINS) / "driftspec").string(), (dir() / "shop.instances.json").string()},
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

/// Each of ds's findings is dd's, word for word and at its line (REQ-01330-1), a step by its label too (DS-1047), an
/// arity judged with the defaults ds's export gives (DS-1052), and a finding placed apart from its subject at ds's line
/// too: a cycle at the ref that closes it, a dataclass at the abstract member, an arity at the message (DS-1048).
TEST_F(TestDriftspecAsDs, DdCheckGivesWhatDsGivesSaveWhatTheDomainCannotSay) {
  const Said ds = TestDriftspecAsDs::ds();
  const Said dd = TestDriftspecAsDs::dd();
  // 31, DS-1031's four fields no kind declares, DS-1033's three languages, DS-958's signature, DS-1109's nine closed
  // values (one written twice, said once since DS-1163); WALK_Shop's Third shows no diagram: a map step, said nothing
  // since ds 0.3.167 (REQ-00242-2, DS-1162)
  ASSERT_EQ(ds.size(), 48u);
  const std::set<std::string> ds_alone = {};  // pad's default, a record since DS-1052, is counted: none left
  // dd's findings are distinct by place, code, subject and message (Findings::sorted, DS-598), and so are ds's since it
  // says a stray value written twice once (DS-1163)
  std::set<std::pair<std::string, int>> distinct;
  for (const auto& [said, line] : ds) distinct.insert({said, line});
  ASSERT_EQ(ds.size(), distinct.size());
  ASSERT_EQ(dd.size(), distinct.size() - ds_alone.size());
  for (const auto& [said, line] : ds) {
    if (ds_alone.count(said)) {
      EXPECT_EQ(dd.count(said), 0u) << said;
      continue;
    }
    const auto found = dd.find(said);
    ASSERT_NE(found, dd.end()) << "dd does not say: " << said;
    std::size_t lines = 0;  // the lines ds says it at, each once
    for (const auto& [line_said, at] : distinct) lines += line_said == said ? 1 : 0;
    EXPECT_EQ(dd.count(said), lines) << said;
    EXPECT_EQ(found->second, line) << said;
  }
}

/// DS-1062: a member is said by its own name, its label, ds's Entity::name: where dsexport names its holder in full
/// (two packages' Point, DS-1045) the member's name is dotted past its holder's, and the abstract member is still norm.
TEST_F(TestDriftspecAsDs, ADataclassSaysItsAbstractMemberByItsOwnNameUnderADottedHolder) {
  Json doc = {{"ir", "dd-ir/0"}, {"workspace", "w"}, {"instances", Json::array()}};
  for (const std::string package : {"pkga", "pkgb"}) {
    const std::string holder = package + ".Point", member = holder + ".norm";
    doc["instances"].push_back({{"kind", "driftspec:structure.class"}, {"name", holder},
                                {"attributes", {{"dataclass", true}}}, {"refs", {{"methods", Json::array({member})}}},
                                {"location", {{"file", "w.ds"}, {"line", 1}}}});
    doc["instances"].push_back({{"kind", "driftspec:structure.members.method"}, {"name", member},
                                {"attributes", {{"label", "norm"}, {"abstract", true}}}, {"refs", Json::object()},
                                {"location", {{"file", "w.ds"}, {"line", 2}}}});
  }
  const fs::path path = support::Scratch::own().write("dd-dotted-holder.instances.json", doc.dump());
  std::ostringstream out, err;
  support::EngineCheck::run({(fs::path(DD_DOMAINS) / "driftspec").string(), path.string()}, out, err);
  fs::remove(path);
  const Json checked = Json::parse(out.str());  // held: a range over a temporary's member would dangle
  std::set<std::string> said;
  for (const Json& f : checked["findings"])
    if (f["code"].get<std::string>() == "E-DATACLASS-ABSTRACT") said.insert(f["message"].get<std::string>());
  EXPECT_EQ(said, (std::set<std::string>{"pkga.Point is a dataclass: a value type has no abstract methods (norm)",
                                         "pkgb.Point is a dataclass: a value type has no abstract methods (norm)"}))
      << err.str();
}
