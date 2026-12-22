// VER-01657-1 (DS-1184, REQ-01657-1): what generating ds's checks costs, the step that runs at build time. dd read
// of domains/driftspec, then dsgenerator writing one class of checks from that IR, each counted whole, its process
// and all, with prueba's hardware counter (DDEV-1655), never timed. The classes are the costliest of ds's ten on
// 2026-12-15: BehaviourChecks, one module, and FieldValueChecks, every module's kinds. Each command runs once
// uncounted first: Python compiles driftdomain's bytecode on its first run in a checkout, once per checkout, not per
// generation (366.6 against 245.3 million instructions for BehaviourChecks). What the generated code costs
// where it runs is ds's REQ-01656-1, counted inside ds check under CST-00001-3. Without the counter, or off a Release
// build of dd, it runs the commands and skips naming why (DD_SKIP_UNLESS_COUNTED fails instead where CI requires a
// count).
#include <gtest/gtest.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <string>

#include "drift/dd/test/Counted.hpp"
#include "support/Shell.hpp"

#if __has_include(<prueba/Instructions.hpp>)
#include <prueba/Instructions.hpp>
#define DD_GENERATION_COST_COUNTER 1
#endif

namespace fs = std::filesystem;

class TestGenerationCost : public ::testing::Test {
 public:
  static constexpr double kHangSeconds = 60;
  /// dd read of domains/driftspec, in instructions of a Release build: half again what it executed on a development
  /// machine (DS-1184, 2026-12-15: 87.7 million).
  static constexpr std::uint64_t kReadBudget = 130'000'000;
  /// One class of ds's checks from the IR, Python's start included: half again the costliest of ds's ten on a
  /// development machine (DS-1184, 2026-12-15: BehaviourChecks 245 million, FieldValueChecks 220 million, of which
  /// starting Python is 35 million).
  static constexpr std::uint64_t kClassBudget = 365'000'000;

  /// One command's exit status, instructions and why it was not counted (empty when it was).
  struct Run {
    int status = -1;
    std::uint64_t instructions = 0;
    std::string why;
  };

  /// Runs `command` through the shell once uncounted (Python's bytecode written, the files read once), then again,
  /// counting what it executes.
  static Run run(const std::string& command) {
    Run r;
    if (std::system(Shell::line(command).c_str()) != 0) return r;
    const auto block = [&] { r.status = std::system(Shell::line(command).c_str()); };
#ifdef DD_GENERATION_COST_COUNTER
    const prueba::Count c = prueba::Instructions::count(block);
    if (c.counted)
      r.instructions = c.instructions;
    else
      r.why = "no instruction counter: " + c.reason;
#else
    block();
    r.why = "no instruction counter: prueba is not reachable from this build (configure with -DPRUEBA_INCLUDE_DIR)";
#endif
    return r;
  }

  /// Why this build holds no budget: no counter, or dd not built Release; empty when it does.
  static std::string whyNot(const Run& r) {
    if (!r.why.empty()) return r.why;
    const std::string type = DD_BUILD_TYPE;
    if (type != "Release") return "the budget is counted on a Release build; this one is '" + type + "'";
    return "";
  }

  /// The command that writes class `cls` of module `only` with `codes` from `ir` into `out`, as the build runs it.
  static std::string generate(const fs::path& ir, const char* only, const char* cls, const char* codes, const fs::path& out) {
    Shell::set("PYTHONPATH", DD_SOURCE_DIR "/src");
    return std::string("cd \"" DD_SOURCE_DIR "\" && \"" DD_PYTHON "\" -m driftdomain.ir.dsgenerator \"") + ir.string() +
           "\" --mapping \"" DD_DRIFTSPEC "/mappings/driftspec.json\" --only " + only + " --class " + cls + " --codes " + codes +
           " --out \"" + out.string() + "\" --source domains/driftspec > " + Shell::kNowhere + " 2>&1";
  }
};

TEST_F(TestGenerationCost, ReadingTheDomainAndGeneratingAClassOfDsChecksKeepTheirBudgets) {
  // a directory this run owns: stamped, so one another user left in a shared /tmp is never in its way (DS-1184)
  const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
  const fs::path dir = fs::temp_directory_path() / ("dd-generation-cost-" + std::to_string(stamp));
  fs::create_directories(dir / "out");
  const fs::path ir = dir / "driftspec.ir.json";
  const auto start = std::chrono::steady_clock::now();
  const Run read = run("\"" DD_COMMAND "\" read \"" DD_DRIFTSPEC "/domains/driftspec\" > \"" + ir.string() + "\"");
  ASSERT_EQ(read.status, 0) << "dd read of domains/driftspec failed";
  const std::array<std::array<const char*, 3>, 2> classes{
      {{"behaviour", "BehaviourChecks", "E-MSG-ARITY"}, {"all", "FieldValueChecks", "W-FIELD-VALUE"}}};
  std::array<Run, 2> generated;
  for (std::size_t i = 0; i < classes.size(); ++i) {
    generated[i] = run(generate(ir, classes[i][0], classes[i][1], classes[i][2], dir / "out"));
    ASSERT_EQ(generated[i].status, 0) << classes[i][1] << ": dsgenerator failed";
    ASSERT_TRUE(fs::exists(dir / "out" / "src" / "ds" / "check" / (std::string(classes[i][1]) + ".cpp"))) << classes[i][1];
  }
  const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
  fs::remove_all(dir);
  ASSERT_LT(seconds, kHangSeconds) << "the generation hung: not a cost, a runaway";
  DD_SKIP_UNLESS_COUNTED(read.why);
  if (const std::string why = whyNot(read); !why.empty()) GTEST_SKIP() << why;
  RecordProperty("read", std::to_string(read.instructions));
  EXPECT_LT(read.instructions, kReadBudget) << "dd read of domains/driftspec";
  for (std::size_t i = 0; i < classes.size(); ++i) {
    RecordProperty(classes[i][1], std::to_string(generated[i].instructions));
    EXPECT_LT(generated[i].instructions, kClassBudget) << classes[i][1];
  }
}
