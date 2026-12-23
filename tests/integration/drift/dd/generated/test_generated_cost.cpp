// What a generated domain's command does against the engine it replaces (DS-964, DS-953's rule): over an engine
// case's instance document copied N and 2N times (each copy's names, tags, zones and crews renamed apart, its
// refs with them), the generated
// <case>_check gives the engine's findings byte for byte, and its instructions grow less than 2^1.5 times when the
// document doubles, the generic complexity recogniser's bound for a superlinear site (SPIKE-complexity-2). It no longer
// holds the command to the engine's instructions: both read the same JSON document, so that comparison measured the
// document's parse and load, not the generated checks (DS-1184). What the
// generated checks cost where they run is ds's REQ-01656-1, counted inside ds check. Counted by prueba's hardware
// counter (DDEV-1655), commands and all, never timed; where the machine or the build cannot count, the test skips
// naming why. The runs take about 1 s. A command that hangs never comes back from popen, so ctest's TIMEOUT on this
// test stops it (CMakeLists.txt); the guard here fails one that comes back but took far longer than it should (60 s),
// counter or not.
#include <gtest/gtest.h>

#include "drift/dd/test/Counted.hpp"
#include "support/EngineCheck.hpp"
#include "support/Shell.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>
#include <regex>
#include <set>
#include <sstream>
#include <string>

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DD_GENERATED_COST_COUNTER 1
#endif

namespace fs = std::filesystem;
using Json = nlohmann::ordered_json;

class TestGeneratedCost : public ::testing::TestWithParam<std::array<const char*, 4>> {
 public:
  static constexpr double kHangSeconds = 60;
  static constexpr double kBound = 2.83;  // 2^1.5

  /// One command's output, instructions and why it was not counted (empty when it was).
  struct Run {
    std::string out;
    std::uint64_t instructions = 0;
    std::string why;
  };

  /// A name of copy `c`: an id NNN-ddddd-r moved by 1000 per copy, any other name suffixed.
  static std::string renamed(const std::string& name, int c) {
    static const std::regex kId("^([A-Z]+)-(\\d{5})-(\\d+)$");
    std::smatch m;
    if (c == 0) return name;
    if (!std::regex_match(name, m, kId)) return name + std::to_string(c);
    char number[16];
    std::snprintf(number, sizeof number, "%05d", std::stoi(m[2]) + 1000 * c);
    return m[1].str() + "-" + number + "-" + m[3].str();
  }

  /// The case's instance document copied `copies` times, written to `out`.
  static void scaled(const fs::path& in, int copies, const fs::path& out) {
    std::ifstream file(in);
    Json doc = Json::parse(file);
    std::set<std::string> names;
    for (const Json& i : doc["instances"]) names.insert(i["name"].get<std::string>());
    Json all = Json::array();
    for (int c = 0; c < copies; ++c) {
      for (Json i : doc["instances"]) {
        i["name"] = renamed(i["name"].get<std::string>(), c);
        if (i.contains("refs"))
          for (auto& [ref, targets] : i["refs"].items())
            for (Json& t : targets)
              if (names.count(t.get<std::string>())) t = renamed(t.get<std::string>(), c);
        for (const char* own : {"tags", "zones", "crew"})  // a copy is a project of its own: these are its own
          if (c > 0 && i.contains("attributes") && i["attributes"].contains(own) && i["attributes"][own].is_array())
            for (Json& t : i["attributes"][own])
              if (t.is_string()) t = t.get<std::string>() + std::to_string(c);
        if (i.contains("location")) i["location"]["line"] = i["location"]["line"].get<long>() + 100000L * c;
        all.push_back(i);
      }
    }
    doc["instances"] = all;
    std::ofstream(out) << doc.dump();
  }

  /// What `command` writes on stdout, and the instructions it executes.
  static Run run(const std::string& command) {
    Run r;
    const auto block = [&] {
      FILE* pipe = Shell::open(command);
      if (!pipe) return;
      std::array<char, 4096> buffer{};
      std::size_t n = 0;
      while ((n = std::fread(buffer.data(), 1, buffer.size(), pipe)) > 0) r.out.append(buffer.data(), n);
      Shell::close(pipe);
    };
#ifdef DD_GENERATED_COST_COUNTER
    const prueba::Count c = prueba::Instructions::count(block);
    if (c.counted) r.instructions = c.instructions;
    else r.why = "no instruction counter: " + c.reason;
#else
    block();
    r.why = "no instruction counter: prueba is not reachable from this build (configure with -DPRUEBA_INCLUDE_DIR)";
#endif
    return r;
  }
};

TEST_P(TestGeneratedCost, GivesTheEnginesFindingsAndGrowsLinearly) {
  const auto [name, instances, domain, check] = GetParam();
  // a directory this run owns: stamped, so one another user left in a shared /tmp is never in its way (DS-1184)
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path dir = fs::temp_directory_path() / ("dd-generated-cost-" + std::string(name) + "-" + std::to_string(stamp));
  fs::create_directories(dir);
  std::array<Run, 2> generated;
  const auto start = std::chrono::steady_clock::now();
  for (int s = 0; s < 2; ++s) {
    const fs::path doc = dir / ("instances-" + std::to_string(s) + ".json");
    scaled(instances, 25 << s, doc);
    std::ostringstream found, refused;
    support::EngineCheck::run({domain, doc.string()}, found, refused);
    ASSERT_EQ(refused.str(), "");
    generated[s] = run(std::string(check) + " " + doc.string());
    EXPECT_EQ(generated[s].out, found.str()) << name << " copied " << (25 << s) << " times";
  }
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  fs::remove_all(dir);
  ASSERT_LT(seconds, kHangSeconds) << "a check hung: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(generated[0].why);
  const double growth = static_cast<double>(generated[1].instructions) / static_cast<double>(generated[0].instructions);
  RecordProperty("growth", std::to_string(growth));
  EXPECT_LT(growth, kBound) << name << ": " << generated[0].instructions << " then " << generated[1].instructions;
}

// depots: the checks that bind by names and compare the turns' crews (an any tied by same, vehicles and depots tied by
// shared zones); the driftspec sketch: DS-953's domain over its project, read from its .dd; the
// driftspec domain: domains/driftspec over a document on which each of its checks fires
INSTANTIATE_TEST_SUITE_P(
    Cases, TestGeneratedCost,
    ::testing::Values(
        std::array<const char*, 4>{"Depots", DD_ENGINE_FIXTURES "/depots.instances.json", DD_DEPOTS_IR, DD_DEPOTS_CHECK},
        std::array<const char*, 4>{"SketchProject", DD_ENGINE_FIXTURES "/sketch-project.instances.json", DD_SKETCH_DOMAIN,
                                   DD_SKETCH_CHECK},
        std::array<const char*, 4>{"DriftspecDomain", DD_ENGINE_FIXTURES "/driftspec/spec.instances.json", DD_DRIFTSPEC_DOMAIN,
                                   DD_DRIFTSPEC_CHECK}),
    [](const auto& info) { return std::string(info.param[0]); });
