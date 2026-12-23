// A third domain composes two, both untouched (DS-1004): driftspec's domain and a small cinema domain, and a bridge
// whose layers relate them and extend driftspec's requirement from outside. A domain not loaded is an external
// dependency: its kinds are no finding and it is listed in not_read (the Owner's rule 3).
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

#include "drift/dd/Commands.hpp"
#include "support/EngineCheck.hpp"

namespace fs = std::filesystem;

class TestDomainBridge : public ::testing::Test {
 protected:
  static std::string text(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream out;
    out << in.rdbuf();
    return out.str();
  }
  static fs::path at(const std::string& name) { return fs::path(DD_ENGINE_FIXTURES) / "bridge" / name; }
  static std::string driftspec() { return (fs::path(DD_DOMAINS) / "driftspec").string(); }
  static int read(std::vector<std::string> args, std::string& out, std::string& err) {
    std::ostringstream o, e;
    args.insert(args.begin(), "read");
    const int code = drift::dd::Commands::run(args, o, e);
    out = o.str();
    err = e.str();
    return code;
  }

  static int check(std::initializer_list<std::string> args, std::string& out, std::string& err) {
    std::ostringstream o, e;
    const int code = support::EngineCheck::run(std::vector<std::string>(args), o, e);
    out = o.str();
    err = e.str();
    return code;
  }
};

/// The bridge's relations and its extension of driftspec's requirement are taken with both domains loaded: a process
/// satisfies a requirement, a control verifies one, a tool observes a class, and a requirement names its owner
/// process; the findings are the two domains' own and a note for a requirement nobody declares (REQ-00966-1).
TEST_F(TestDomainBridge, ABridgeRelatesTwoDomainsAndExtendsAnEntityOfOneLeavingBothUntouched) {
  std::string out, err;
  ASSERT_EQ(check({driftspec(), at("cinema-min").string(), at("bridge").string(), at("bridge.instances.json").string()}, out, err), 0)
      << err;
  EXPECT_EQ(out, text(at("bridge.findings.json")));
  // without the bridge, what it adds is unknown: its relations and its attribute exist only with it
  // its findings hold an error: dd check exits 1 after writing them, as ds check does (DS-963)
  ASSERT_EQ(check({driftspec(), at("cinema-min").string(), at("bridge.instances.json").string()}, out, err), 1) << err;
  for (const char* unknown : {"writes satisfies", "writes verifies", "writes observes", "writes owner-process"})
    EXPECT_NE(out.find(unknown), std::string::npos) << unknown;
}

/// An extension adds to an entity it does not own and never changes it: every attribute the entity already has, its own
/// or a parent's, is refused at once, each where the extension writes it and naming where the entity has it; with
/// the domain not loaded there is nothing to clash with (REQ-00966-1).
TEST_F(TestDomainBridge, AnExtensionThatRedeclaresAnAttributeIsRefusedWhereItIsWrittenEveryClashAtOnce) {
  std::string out, err;
  EXPECT_NE(read({driftspec(), at("bridge-clash").string()}, out, err), 0);
  EXPECT_NE(err.find("clash.dd:3:15: extend driftspec:artefacts.requirement declares title, which driftspec:artefacts.requirement "
                     "already has from trait common.lifecycle"),
            std::string::npos)
      << err;
  EXPECT_NE(err.find("clash.dd:5:15: extend driftspec:artefacts.requirement declares extension"), std::string::npos) << err;
  EXPECT_EQ(read({at("cinema-min").string(), at("bridge-clash").string()}, out, err), 0) << err;
}

/// An extend of an entity driftspec does not declare, with driftspec read, is refused at the extend: a misspelt entity
/// never passes in silence; with driftspec not read it is an external dependency (REQ-00966-1).
TEST_F(TestDomainBridge, AnExtendOfAnEntityTheDomainReadDoesNotDeclareIsRefusedAtTheExtend) {
  std::string out, err;
  EXPECT_NE(read({driftspec(), at("bridge-missing").string()}, out, err), 0);
  EXPECT_NE(err.find("missing.dd:2:10: extend driftspec:artefacts.requirment names no entity of driftspec, which is read"),
            std::string::npos)
      << err;
  EXPECT_EQ(read({at("cinema-min").string(), at("bridge-missing").string()}, out, err), 0) << err;
}

/// With driftspec not loaded, its kinds are an external dependency: no finding for them, the bridge's extension and
/// relations into it take nothing, and driftspec is listed in not_read; a misspelt domain shows there and only there
/// (REQ-00967-1).
TEST_F(TestDomainBridge, KindsOfADomainNotLoadedAreNoFindingAndTheDomainIsListedNotRead) {
  std::string out, err;
  ASSERT_EQ(check({at("cinema-min").string(), at("bridge").string(), at("bridge.instances.json").string()}, out, err), 0) << err;
  EXPECT_EQ(out, text(at("unread.findings.json")));
  ASSERT_EQ(check({driftspec(), at("cinema-min").string(), at("misspelt.instances.json").string()}, out, err), 0) << err;
  EXPECT_EQ(out, text(at("misspelt.findings.json")));
}

/// A domain an extend names and that is not loaded is listed in not_read with no instance naming it; a ref's target
/// written domain:name into a domain not loaded is no finding and its domain is listed, where a name into a loaded
/// domain that declares no such instance, and a bare name, are still N-REF-OPEN (REQ-00967-1).
TEST_F(TestDomainBridge, AnExtendOrARefIntoADomainNotLoadedListsTheDomainAndIsNoFinding) {
  std::string out, err;
  ASSERT_EQ(check({at("cinema-min").string(), at("bridge").string(),
                (fs::path(DD_ENGINE_FIXTURES) / "empty.json").string()},
               out, err),
            0)
      << err;
  EXPECT_NE(out.find("\"not_read\": [\n    \"driftspec\"\n  ]"), std::string::npos) << out;
  ASSERT_EQ(check({at("cinema-min").string(), at("bridge").string(), at("external.instances.json").string()}, out, err), 0)
      << err;
  EXPECT_EQ(out, text(at("external.findings.json")));
}
