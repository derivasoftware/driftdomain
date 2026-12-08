// The ds generator (python -m driftdomain.ir.dsgenerator, DS-968) run as the build runs it, on a domain whose checks
// it cannot all write: a code the domain has no check for, and a check (E-CYCLE's no-cycle) ds's model cannot say.
// Each is refused: exit 2, the reason on stderr naming what it is, and nothing written. DS_PYTHON, DS_ROOT (where
// driftdomain's src/ is), DS_REFUSED (the fixture's IR and mapping) and DS_OUT (a folder of its own) come from the
// build.
#include <gtest/gtest.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <string>
#include <sys/wait.h>

namespace fs = std::filesystem;

class TestDsGeneratorRefusals : public ::testing::Test {
 public:
  /// What the generator says, and its exit code, asked for `code` alone.
  static std::pair<std::string, int> generate(const std::string& code) {
    const std::string refused = DS_REFUSED;
    const std::string command = "cd '" DS_ROOT "' && PYTHONPATH=src '" DS_PYTHON "' -m driftdomain.ir.dsgenerator '" +
                                refused + "/refused.ir.json' --mapping '" + refused +
                                "/refused.mapping.json' --only artefacts --class C --codes " + code + " --out '" DS_OUT
                                "' 2>&1";
    std::string said;
    FILE* pipe = popen(command.c_str(), "r");
    std::array<char, 512> buffer{};
    while (pipe && fgets(buffer.data(), buffer.size(), pipe)) said += buffer.data();
    const int status = pipe ? pclose(pipe) : -1;
    return {said, WIFEXITED(status) ? WEXITSTATUS(status) : -1};
  }
};

TEST_F(TestDsGeneratorRefusals, RefusesACodeTheDomainHasNoCheckFor) {
  fs::remove_all(DS_OUT);
  const auto [said, code] = generate("W-NONE");
  EXPECT_EQ(code, 2) << said;
  EXPECT_NE(said.find("driftdomain dsgenerator: refused: the domain has 0 checks of W-NONE"), std::string::npos) << said;
  EXPECT_EQ(said.find("Traceback"), std::string::npos) << said;
  EXPECT_FALSE(fs::exists(DS_OUT));
}

TEST_F(TestDsGeneratorRefusals, RefusesACheckDsModelCannotSay) {
  fs::remove_all(DS_OUT);
  const auto [said, code] = generate("E-CYCLE");
  EXPECT_EQ(code, 2) << said;
  EXPECT_NE(said.find("driftdomain dsgenerator: refused: ds checks have no call no-cycle"), std::string::npos) << said;
  EXPECT_EQ(said.find("Traceback"), std::string::npos) << said;
  EXPECT_FALSE(fs::exists(DS_OUT));
}
