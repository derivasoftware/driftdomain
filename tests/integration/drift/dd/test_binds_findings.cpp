// A check's binds clause names what its findings bind besides their subject (DS-1126): over tests/fixtures/engine/binds,
// a uses b and b uses c. W-REACHES binds r, p, r: its finding binds a, its subject, and c, once, and not b, which the
// check bound and did not name. W-REACHES-ALL names nothing, so its finding binds every part its check bound (DS-1083).
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <string>

#include "drift/dd/Engine.hpp"
#include "drift/dd/FactsJson.hpp"
#include "drift/dd/FactsOf.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Reader.hpp"

namespace fs = std::filesystem;
using drift::dd::Engine;
using drift::dd::Json;

class TestBindsFindings : public ::testing::Test {
 public:
  /// Each finding of a run over the fixture, by code, with its bound keys, as the facts give them: one per code.
  static std::map<std::string, Json> bound() {
    const fs::path dir = fs::path(DD_ENGINE_FIXTURES) / "binds";
    Engine engine;
    engine.loadIr(drift::dd::Reader::document(drift::dd::Reader::files({(dir / "domain").string()})));
    std::ifstream in(dir / "parts.instances.json");
    engine.loadInstances(Json::parse(in));
    const Json facts = drift::dd::FactsJson::of(drift::dd::FactsOf::of(engine, engine.run(), "binds"), {});
    std::map<std::string, Json> out;
    for (const Json& f : facts.at("findings")) out.emplace(f.at("code").get<std::string>(), f.at("bound"));
    EXPECT_EQ(out.size(), facts.at("findings").size());
    return out;
  }
};

TEST_F(TestBindsFindings, AFindingBindsItsSubjectAndWhatBindsNamesInItsOrderEachOnceAndNothingElse) {
  EXPECT_EQ(bound().at("W-REACHES"), Json::parse(R"(["parts:a", "parts:c"])"));
}

TEST_F(TestBindsFindings, AFindingOfACheckThatNamesNoneBindsEveryInstanceItsCheckBound) {
  EXPECT_EQ(bound().at("W-REACHES-ALL"), Json::parse(R"(["parts:a", "parts:b", "parts:c"])"));
}
