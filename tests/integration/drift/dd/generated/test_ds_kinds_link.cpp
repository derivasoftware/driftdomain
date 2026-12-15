// ds's whole table of kinds (DS-1189), generated at build time from domains/driftspec (python -m
// driftdomain.ir.dsgenerator --only kinds) as one MetamodelKinds.cpp, compiled and linked against a double of ds's
// Metamodel (tests/support/dstables): every kind once, in the order of the mapping's table, which is the order ds's
// metamodel lists them in; top where the domain marks a kind top; the artefacts' fields opening with artefact()'s.
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/ds/model/Metamodel.hpp"

using drift::ds::model::Kind;
using drift::ds::model::KindSpec;
using drift::ds::model::Metamodel;
using Json = nlohmann::json;

std::vector<KindSpec> Metamodel::build() {
  std::vector<KindSpec> k;
  appendKinds(k);
  return k;
}

class TestDsKindsLink : public ::testing::Test {
 public:
  static Json read(const char* path) {
    std::ifstream in(path);
    return Json::parse(in);
  }
  /// A Kind enumerator's name in the mapping's identity order, the C++ enumerators' own order.
  static std::string nameOf(const Json& identity, Kind kind) { return identity.at(static_cast<std::size_t>(kind)).get<std::string>(); }
  /// The Kind enumerator an entity of the domain is, as the generator matches it: its last segment, dashes dropped.
  static std::string kindOf(const Json& identity, const std::string& entity) {
    std::string shortName = entity.substr(entity.rfind('.') + 1);
    shortName.erase(std::remove(shortName.begin(), shortName.end(), '-'), shortName.end());
    for (const Json& k : identity) {
      std::string lower = k.get<std::string>();
      std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
      if (lower == shortName) return k.get<std::string>();
    }
    return "";
  }
};

/// REQ-01658-1: the table holds every kind once, in the mapping's table order, top where the domain says so.
TEST_F(TestDsKindsLink, EveryKindOnceInTheMappingsTableOrderAndTopWhereTheDomainSaysSo) {
  const Json mapping = read(DS_MAPPING);
  const Json ir = read(DS_IR);
  const Json& identity = mapping.at("identity");
  std::vector<std::string> order;
  for (const KindSpec& spec : Metamodel::build()) order.push_back(nameOf(identity, spec.kind));
  EXPECT_EQ(order, mapping.at("table").get<std::vector<std::string>>());
  std::map<std::string, bool> top;
  for (const Json& e : ir.at("domains").at(0).at("entities")) {
    const std::string kind = kindOf(identity, e.at("name").get<std::string>());
    if (!kind.empty()) top[kind] = e.value("top", false);
  }
  for (const KindSpec& spec : Metamodel::build()) EXPECT_EQ(spec.top, top[nameOf(identity, spec.kind)]) << nameOf(identity, spec.kind);
  for (const KindSpec& spec : Metamodel::build())
    if (spec.kind == Kind::Requirement) {
      ASSERT_FALSE(spec.fields.empty());
      EXPECT_EQ(spec.fields.front().name, "title");
    }
}
