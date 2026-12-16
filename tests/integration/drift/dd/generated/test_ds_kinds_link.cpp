// ds's whole table of kinds (DS-1189), generated at build time from domains/driftspec (python -m
// driftdomain.ir.dsgenerator --only kinds) as one MetamodelKinds.cpp, compiled and linked against a double of ds's
// Metamodel (tests/support/dstables): every kind once, in the order of the mapping's table, which is the order ds's
// metamodel lists them in; top where the domain marks a kind top; the artefacts' fields opening with artefact()'s.
// And the whole table as ds's export records it (tests/fixtures/engine/driftspec/ds/metamodel.json, at DS_VERSION), so the
// domain and ds cannot drift apart unseen.
#include <gtest/gtest.h>

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>
#include <nlohmann/json.hpp>
#include <string>
#include <vector>

#include "drift/ds/model/Metamodel.hpp"

using drift::ds::model::FieldSource;
using drift::ds::model::FieldSpec;
using drift::ds::model::FieldType;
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
  /// What ds's export writes for a kind (its name lowercased) and for a field's type and source.
  static std::string lower(std::string text) {
    std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return text;
  }
  static std::string typeOf(FieldType type) {
    static const char* const kNames[] = {"text", "name", "names", "type", "params", "number", "status", "patterns", "records"};
    return kNames[static_cast<std::size_t>(type)];
  }
  static std::string sourceOf(FieldSource source) {
    static const char* const kNames[] = {"written", "syntax", "derived"};
    return kNames[static_cast<std::size_t>(source)];
  }
  /// A kind as ds's export records it: ds appends a note to every kind that has none (REQ-00032-2).
  static Json exported(const Json& identity, KindSpec spec) {
    if (std::none_of(spec.fields.begin(), spec.fields.end(), [](const FieldSpec& f) { return f.name == "note"; }))
      spec.fields.push_back({"note", FieldType::Text, FieldSource::Written, "a remark kept with the declaration"});
    Json fields = Json::array();
    for (const FieldSpec& f : spec.fields)
      fields.push_back(
          {{"name", f.name}, {"type", typeOf(f.type)}, {"source", sourceOf(f.source)}, {"meaning", f.meaning}, {"values", f.values}});
    Json parents = Json::array();
    for (Kind parent : spec.parents) parents.push_back(lower(nameOf(identity, parent)));
    return {{"kind", lower(nameOf(identity, spec.kind))},
            {"meaning", spec.meaning},
            {"top", spec.top},
            {"flags", spec.flags},
            {"parents", parents},
            {"fields", fields}};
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

/// REQ-01658-1: the generated table is ds's, kind by kind and field by field, as ds's export records it at DS_VERSION. The
/// one difference declared: ds 0.3.169 still writes attribute's meaning with its card, " (DS-26)", which the domain drops
/// (DS-1189); the driftspec half of DS-1189 drops it in ds, and the recording at the next DS_VERSION loses this line.
TEST_F(TestDsKindsLink, TheTableIsDsTableAsDsExportRecordsIt) {
  const Json mapping = read(DS_MAPPING);
  Json recorded = read(DS_METAMODEL).at("table");
  for (Json& kind : recorded)
    if (kind.at("kind") == "attribute") {
      std::string meaning = kind.at("meaning").get<std::string>();
      const std::string card = " (DS-26)";
      if (meaning.size() > card.size() && meaning.ends_with(card)) kind["meaning"] = meaning.substr(0, meaning.size() - card.size());
    }
  const std::vector<KindSpec> table = Metamodel::build();
  ASSERT_EQ(table.size(), recorded.size());
  for (std::size_t i = 0; i < table.size(); ++i) {
    const Json generated = exported(mapping.at("identity"), table[i]);
    EXPECT_EQ(generated, recorded[i]) << "kind " << i << ": generated " << generated.dump(1) << "\nrecorded " << recorded[i].dump(1);
  }
}
