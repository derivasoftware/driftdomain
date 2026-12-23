// A layer's extension adds to an entity it does not own and never changes it (DS-1004).
#include <gtest/gtest.h>

#include <string>

#include "ParsedDd.hpp"
#include "drift/dd/DocumentReader.hpp"
#include "drift/dd/ExtensionClashes.hpp"
#include "drift/dd/ReadError.hpp"

using namespace drift::dd;

namespace {

const char* kDomain = R"(domain d {
  trait named { attribute title: text }
  entity base { attribute owner: text? }
  entity req : base { trait named  attribute status: text? }
  entity theme : req { attribute level: text? }
})";

std::string clashes(const std::string& layer) {
  ParsedDd parsed;
  const auto trees = parsed.trees({{"d.dd", kDomain}, {"l.dd", layer}});
  try {
    DocumentReader(trees).document();  // reading the set refuses what found() says, with its other refusals
  } catch (const ReadError& e) {
    return e.what();
  }
  return "";
}

}  // namespace

/// An attribute the entity has, its own, a parent's or a trait's, is a clash at the extension's attribute, naming where
/// the entity has it; every one at once. A new attribute, or an entity of a domain not read, is none.
TEST(TestExtensionClashes, RefusesEachAttributeTheEntityAlreadyHasNamingWhereItHasIt) {
  const std::string said = clashes(R"(layer l uses d {
  extend d:req {
    attribute status: text
    attribute owner: text
    attribute title: text
    attribute added: text?
  }
})");
  EXPECT_NE(said.find("l.dd:3:15: extend d:req declares status, which d:req already has from entity d:req"), std::string::npos) << said;
  EXPECT_NE(said.find("l.dd:4:15: extend d:req declares owner, which d:req already has from entity d:base"), std::string::npos) << said;
  EXPECT_NE(said.find("l.dd:5:15: extend d:req declares title, which d:req already has from trait named"), std::string::npos) << said;
  EXPECT_EQ(said.find("added"), std::string::npos) << said;
  EXPECT_EQ(clashes("layer l uses far {\n  extend far:thing {\n    attribute title: text\n  }\n}"), "");
}

/// An entity a domain that is read does not declare is refused at the extend: a misspelling never passes in silence.
TEST(TestExtensionClashes, RefusesAnEntityTheDomainReadDoesNotDeclareAtTheExtend) {
  const std::string said = clashes("layer l uses d {\n  extend d:reqq {\n    attribute added: text?\n  }\n}");
  EXPECT_NE(said.find("l.dd:2:10: extend d:reqq names no entity of d, which is read"), std::string::npos) << said;
}

/// A descendant that declares the attribute, and a second extension of the entity, an ancestor or a descendant adding
/// it, clash at the later extension's attribute, naming the other.
TEST(TestExtensionClashes, RefusesAnAttributeADescendantOrAnotherExtensionAlreadyAdds) {
  const std::string said = clashes(R"(layer l uses d {
  extend d:req {
    attribute level: text
    attribute added: text?
  }
  extend d:theme {
    attribute added: text?
  }
})");
  EXPECT_NE(said.find("l.dd:3:15: extend d:req declares level, which d:req already has from entity d:theme"), std::string::npos) << said;
  EXPECT_NE(said.find("l.dd:7:15: extend d:theme declares added, which d:theme already has from extend d:req at l.dd:4:15"),
            std::string::npos)
      << said;
}

/// An extend with no domain prefix is refused at the extend: a layer extends another domain's entity, domain:entity.
TEST(TestExtensionClashes, RefusesAnExtendThatNamesNoDomainAtTheExtend) {
  const std::string said = clashes("layer l uses d {\n  extend req {\n    attribute added: text?\n  }\n}");
  EXPECT_NE(said.find("l.dd:2:10: extend req names no domain; a layer extends another domain's entity, domain:entity"),
            std::string::npos)
      << said;
}

/// A file with a bare name a diagnostic reads and a clash says both at once, one a line, in one refusal (DS-1001's and
/// DS-1004's refusals together).
TEST(TestExtensionClashes, ARefusalHoldsTheClashesWithTheBareNamesADiagnosticReads) {
  const std::string said = clashes(R"(layer l uses d {
  extend d:req {
    attribute status: text
  }
}
domain e {
  entity thing { attribute n: int? }
  diagnostic W-BARE : warning {
    for thing t
    values { v: n }
    message "{t} {v}"
  }
})");
  EXPECT_NE(said.find("'n' is an attribute or ref, which no variable here binds"), std::string::npos) << said;
  EXPECT_NE(said.find("\nl.dd:3:15: extend d:req declares status"), std::string::npos) << said;
}
