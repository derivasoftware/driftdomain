// DS-1204, REQ-01803-1, REQ-01804-1: a ref to a trait, which no instance can keep, and an entity whose base is one, refused where it is written by a rule of dd's own
// domain, in dd read, dd scene and dd check; dd facts, which evaluates no rule, takes it.
#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;

namespace {

const std::string kTold = " breaks rule ref-names-entities: A ref names entities, never a trait, which no instance is; name the entities that have it (t = ";
const char* const kHeld = "domain d {\n  trait t { attribute n: text }\n  entity e : static {\n    trait t\n    ref one -> e [0..1]\n    ref any -> * [0..*]\n  }\n}\n";

class TestDdTraitRefs : public ::testing::Test {
 protected:
  std::string file(const std::string& text) const {
    const std::string path = ::testing::TempDir() + "dd-trait-refs.dd";
    std::ofstream(path) << text;
    return path;
  }
  int run(const std::vector<std::string>& arguments) {
    std::ostringstream out, err;
    const int exit = Commands::run(arguments, out, err);
    out_ = out.str();
    err_ = err.str();
    return exit;
  }
  std::string out_;
  std::string err_;
};

}  // namespace

TEST_F(TestDdTraitRefs, ARefToATraitIsRefusedAtItsLineAndNothingIsWritten) {
  const std::string broken = file(
      "trait top { attribute n: text }\ndomain d {\n  trait t { attribute n: text }\n  entity e : static {\n"
      "    ref r -> t [0..1]\n    ref s -> e | t [0..1]\n    ref u -> top [0..1]\n  }\n}\n");
  const std::string told = "dd-trait-refs.dd:5: ref e.r" + kTold + "t)\ndd-trait-refs.dd:6: ref e.s" + kTold + "t)\ndd-trait-refs.dd:7: ref e.u" + kTold + "top)\n";
  EXPECT_EQ(run({"read", broken}), 1);
  EXPECT_EQ(out_, "");
  EXPECT_EQ(err_, told);
  EXPECT_EQ(run({"read", "--as", DD_METADOMAIN, broken}), 1);
  EXPECT_EQ(out_ + err_, told);
  EXPECT_EQ(run({"scene", broken}), 2);  // the exit dd scene refuses with
  EXPECT_EQ(out_ + err_, told);
  EXPECT_EQ(run({"check", broken}), 1);
  EXPECT_EQ(out_.compare(0, 36, "error: dd-trait-refs.dd:5: ref e.r b"), 0) << out_;
  EXPECT_EQ(run({"facts", "--domain", broken}), 0) << err_;  // no rule is evaluated there
}

TEST_F(TestDdTraitRefs, ALayersRelationToATraitIsRefusedNamingBoth) {
  EXPECT_EQ(run({"read", file("domain a { entity x : static { } }\ndomain b { trait t { attribute n: text } }\n"
                              "layer both uses a, b {\n  relation goes : traces {\n    from a:x many\n    to b:t many\n  }\n}\n")}), 1);
  EXPECT_EQ(out_ + err_, "ref x.goes@both" + kTold + "b:t)\n");
}

/// REQ-01804-1: told of the entity that writes it and not of those that inherit from it; a base of the core is one, whatever
/// trait is named as it.
TEST_F(TestDdTraitRefs, AnEntityWhoseBaseIsATraitIsRefusedAtItsLine) {
  const std::string broken = file(
      "trait top { attribute n: text }\ndomain d {\n  trait t { attribute n: text }\n  trait view { attribute n: text }\n"
      "  entity a : t { }\n  entity b : a { }\n  entity c : top { }\n  entity ok : view { }\n}\n");
  const std::string rule = " breaks rule base-is-an-entity: An entity inherits from an entity, never from a trait; write the trait inside it, trait NAME (t = ";
  EXPECT_EQ(run({"read", broken}), 1);
  EXPECT_EQ(out_ + err_, "dd-trait-refs.dd:5: entity a" + rule + "t)\ndd-trait-refs.dd:7: entity c" + rule + "top)\n");
  EXPECT_EQ(run({"scene", broken}), 2);
  EXPECT_EQ(out_ + err_, "dd-trait-refs.dd:5: entity a" + rule + "t)\ndd-trait-refs.dd:7: entity c" + rule + "top)\n");
  EXPECT_EQ(run({"check", broken}), 1);
  EXPECT_EQ(out_ + err_, "error: dd-trait-refs.dd:5: entity a" + rule + "t)\nerror: dd-trait-refs.dd:7: entity c" + rule + "top)\n");
  EXPECT_EQ(run({"check", file("domain d {\n  entity a : nobody { }\n}\n")}), 2);  // no rule's: said as it was
  EXPECT_EQ(err_, "dd: entity d:a: unknown parent nobody\n");
  EXPECT_EQ(run({"read", file("domain d {\n  trait view { attribute n: text }\n  entity ok : view { }\n}\n")}), 0) << err_;
}

/// A trait had, a ref to an entity that has it and a ref to any kind are held; so is the domain's own entity named as a
/// trait written outside it.
TEST_F(TestDdTraitRefs, ARefToEntitiesOrToAnyKindIsTaken) {
  EXPECT_EQ(run({"read", file(kHeld)}), 0) << err_;
  EXPECT_EQ(err_, "");
  EXPECT_EQ(run({"read", file("trait e { attribute n: text }\ndomain d {\n  entity f : static {\n    ref r -> e [0..1]\n  }\n  entity e : static { }\n}\n")}), 0) << err_;
}
