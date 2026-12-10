#include <gtest/gtest.h>

#include <fstream>
#include <string>

#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/QualifiedRoot.hpp"

using drift::dd::store::Ojson;
using drift::dd::store::QualifiedRoot;

/// The one split rule (DS-957): a written name's domain prefix is the one the table the engine, the runtime and the
/// generator are held to gives; a path's :: is no domain.
TEST(TestQualifiedRoot, ANamesDomainPrefixIsTheOneTheSharedTableGives) {
  std::ifstream in(std::string(DD_ENGINE_FIXTURES) + "/roots.json");
  const Ojson table = Ojson::parse(in);
  for (const auto& [name, root] : table.at("roots").items()) EXPECT_EQ(QualifiedRoot::of(name), root.get<std::string>()) << name;
  EXPECT_EQ(QualifiedRoot::of("driftspec:shop@store::Order"), "driftspec");
  EXPECT_EQ(QualifiedRoot::of("shop@store::Order"), "");
}

/// A name's local part, after its domain and its spec (DS-957): what a kind's pattern and its revision read.
TEST(TestQualifiedRoot, ANamesLocalPartIsWhatFollowsItsDomainAndItsSpec) {
  EXPECT_EQ(QualifiedRoot::local("REQ-00001-1"), "REQ-00001-1");
  EXPECT_EQ(QualifiedRoot::local("alpha:REQ-00001-1"), "REQ-00001-1");
  EXPECT_EQ(QualifiedRoot::local("driftspec:alpha:REQ-00001-1"), "REQ-00001-1");
  EXPECT_EQ(QualifiedRoot::local("driftspec:shop@store::Order"), "shop@store::Order");
  EXPECT_EQ(QualifiedRoot::local("shop@store::Order"), "shop@store::Order");
  EXPECT_EQ(QualifiedRoot::local("http://host"), "http://host");
  EXPECT_EQ(QualifiedRoot::local("a:b:c:REQ-1"), "c:REQ-1");  // a domain and a spec at most
}
