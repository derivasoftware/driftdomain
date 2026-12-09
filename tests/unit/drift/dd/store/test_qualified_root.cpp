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
