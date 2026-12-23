// The store generated from a domain written with diagnostics and definitions (DS-1379, REQ-01784-1, REQ-01788-1):
// tests/fixtures/diagnostics/new, whose store finds in instances.dd what dd's engine finds, byte for byte.
#include <gtest/gtest.h>

#include <filesystem>
#include <set>
#include <sstream>
#include <string>

#include "dd_store.hpp"
#include "drift/dd/Commands.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;
using Ojson = drift::dd::store::Ojson;

namespace {

std::string fixture(const char* name) { return (fs::path(DD_ENGINE_FIXTURES).parent_path() / "diagnostics" / name).string(); }

/// What dd's engine writes of the instances, and what the generated store does.
void found(std::string& out_engine, std::string& out_store) {
  std::ostringstream out, err;
  EXPECT_EQ(support::EngineCheck::run({fixture("new"), fixture("instances.dd")}, out, err), 1) << err.str();
  out_engine = out.str();
  dd_generated::Store store;
  store.load(Ojson::parse(drift::dd::InstanceReader::document(fixture("instances.dd"), "q").dump()));
  store.check();
  out_store = store.document();
}

}  // namespace

TEST(TestGeneratedDiagnostics, FindsWhatTheEvaluatorFinds) {
  std::string engine, store;
  found(engine, store);
  EXPECT_EQ(store, engine);
  std::set<std::string> codes;
  const Ojson said = Ojson::parse(engine);  // named: what the loop reads lives in it
  for (const auto& f : said.at("findings")) codes.insert(f.at("code").get<std::string>());
  // every code with a case is found, so none is equal for finding nothing
  EXPECT_EQ(codes, (std::set<std::string>{"W-BY", "W-VIP", "W-NOBODY", "W-FOLLOWS", "W-GIFT", "W-SETTLED", "W-COUNT", "W-YEAR", "W-NAMED", "W-SPELT",
                                          "W-EACH", "W-LOOP", "W-SAME", "W-SEEN"}));
}

TEST(TestGeneratedDiagnostics, ComputesADefinitionAsTheEvaluatorDoes) {
  std::string engine, store;
  found(engine, store);
  std::set<std::string> follows;
  std::set<std::string> settled;
  const Ojson said = Ojson::parse(store);
  for (const auto& f : said.at("findings")) {
    if (f.at("code") == "W-FOLLOWS") follows.insert(f.at("message").get<std::string>());
    if (f.at("code") == "W-SETTLED") settled.insert(f.at("message").get<std::string>());
  }
  EXPECT_EQ(follows, (std::set<std::string>{"a c", "b c", "c c"}));  // a, b and c come after one another in a loop
  EXPECT_EQ(settled, (std::set<std::string>{"a", "c"}));             // d is 3 and not paid
}
