// The driftspec domain marks what ds's metamodel marks (DS-1093, the Owner's decision 3 of 2026-12-11): the relations
// ds makes from what is written are the ones the domain marks derived, and the kinds whose children ds knows by their
// place are the ones the domain's ordered contains refs hold. And each kind is held where ds's metamodel lets it be
// (DS-984): a kind ds names is contained by the kinds ds gives as its parents, a module's attribute among them (ds's
// REQ-00981-1). ds's side is tests/fixtures/engine/driftspec/ds/metamodel.json, the marks and parents of ds's export
// (README); the domain's is what dd facts gives over domains/driftspec.
#include <gtest/gtest.h>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "drift/dd/Commands.hpp"
#include "drift/dd/Json.hpp"

namespace fs = std::filesystem;
using drift::dd::Commands;
using drift::dd::Json;

class TestDsMarksParity : public ::testing::Test {
 public:
  static fs::path domain() { return fs::path(DD_ENGINE_FIXTURES).parent_path().parent_path().parent_path() / "domains" / "driftspec"; }

  /// What ds's export marks: the relations it makes, the kinds that keep their children's order.
  static void dsMarks(std::set<std::string>& out_derived, std::set<std::string>& out_ordered) {
    std::ifstream in(fs::path(DD_ENGINE_FIXTURES) / "driftspec" / "ds" / "metamodel.json");
    const Json metamodel = Json::parse(in);
    for (const Json& r : metamodel["relations"])
      if (r["derived"].get<bool>()) out_derived.insert(r["kind"].get<std::string>());
    for (const Json& k : metamodel["kinds"])
      if (k["ordered"].get<bool>()) out_ordered.insert(k["kind"].get<std::string>());
  }

  /// What the domain marks, as dd facts gives it: derived relation kinds, and the kinds with ordered children by the
  /// last part of their name (ds's kind names).
  static void domainMarks(std::set<std::string>& out_derived, std::set<std::string>& out_ordered) {
    std::istringstream none;
    std::ostringstream out;
    std::ostringstream err;
    ASSERT_EQ(Commands::run({"facts", domain().string()}, none, out, err), 0) << err.str();
    const Json facts = Json::parse(out.str());
    for (const Json& r : facts["relation_kinds"])
      if (r["derived"].get<bool>()) out_derived.insert(r["name"].get<std::string>());
    for (const Json& k : facts["kinds"]) {
      if (k["children"] != "ordered") continue;
      const std::string name = k["name"].get<std::string>();
      out_ordered.insert(name.substr(name.find_last_of(".:") + 1));
    }
  }

  static std::string last(const std::string& name) { return name.substr(name.find_last_of(".:") + 1); }

  /// What ds's export gives as each kind's parents, by ds's kind name.
  static std::map<std::string, std::set<std::string>> dsParents() {
    std::ifstream in(fs::path(DD_ENGINE_FIXTURES) / "driftspec" / "ds" / "metamodel.json");
    const Json metamodel = Json::parse(in);
    std::map<std::string, std::set<std::string>> out;
    for (const Json& k : metamodel["kinds"]) {
      std::set<std::string>& parents = out[k["kind"].get<std::string>()];  // a kind nothing holds (a diagram) is ds's too
      for (const Json& p : k["parents"]) parents.insert(p.get<std::string>());
    }
    return out;
  }

  /// The kinds that contain each kind, as dd facts --domain gives the domain's declarations: a kind holds what a
  /// contains ref of its own, of a kind it descends from or of a trait of either names, and the kinds descending from
  /// that; both by the last part of their name, as ds names its kinds.
  static std::map<std::string, std::set<std::string>> domainParents() {
    std::istringstream none;
    std::ostringstream said;
    std::ostringstream err;
    EXPECT_EQ(Commands::run({"facts", "--domain", domain().string()}, none, said, err), 0) << err.str();
    const Json facts = Json::parse(said.str());
    const auto local = [](const std::string& key) { return key.substr(key.find(':') + 1); };
    std::map<std::string, std::string> base;                 // a kind and the kind it descends from
    std::map<std::string, std::vector<std::string>> traits;  // a kind and its traits
    std::map<std::string, std::set<std::string>> contains;   // a kind or a trait and what its contains refs name
    for (const Json& e : facts["entities"]) {
      const std::string kind = e["kind"].get<std::string>();
      if (kind == "entity") {
        const std::string name = local(e["key"].get<std::string>());
        const Json& values = e["values"];
        base[name] = values.contains("parent") ? values["parent"].get<std::string>() : "";
        if (values.contains("traits"))
          for (const Json& t : Json::parse(values["traits"].get<std::string>())) traits[name].push_back(t.get<std::string>());
      } else if (kind == "ref" && e["values"].contains("base") && e["values"]["base"] == "contains") {
        std::istringstream targets(e["values"]["target"].get<std::string>());
        for (std::string t; std::getline(targets, t, '|');) {
          t.erase(0, t.find_first_not_of(' '));
          t.erase(t.find_last_not_of(' ') + 1);
          contains[local(e["parent"].get<std::string>())].insert(t);
        }
      }
    }
    const auto lineage = [&base](std::string kind) {
      std::vector<std::string> out;
      for (; base.count(kind); kind = base.at(kind)) out.push_back(kind);
      return out;
    };
    std::map<std::string, std::set<std::string>> out;
    for (const auto& holder : base) {
      std::set<std::string> owners;
      for (const std::string& k : lineage(holder.first)) {
        owners.insert(k);
        for (const std::string& t : traits[k]) owners.insert(t);
      }
      for (const std::string& owner : owners)
        for (const std::string& target : contains[owner])
          for (const auto& child : base) {
            const std::vector<std::string> up = lineage(child.first);
            if (std::find(up.begin(), up.end(), target) != up.end()) out[last(child.first)].insert(last(holder.first));
          }
    }
    return out;
  }
};

TEST_F(TestDsMarksParity, MarksTheRelationsDsMakesDerivedAndTheKindsThatKeepOrderOrdered) {
  std::set<std::string> dsDerived, dsOrdered, domainDerived, domainOrdered;
  dsMarks(dsDerived, dsOrdered);
  domainMarks(domainDerived, domainOrdered);
  ASSERT_FALSE(dsDerived.empty());
  EXPECT_EQ(domainDerived, dsDerived);
  EXPECT_EQ(domainOrdered, dsOrdered);
}

// a kind ds does not have (a box, a common base) holds nothing ds checks: only ds's kinds, as holders and as held
TEST_F(TestDsMarksParity, HoldsEachKindWhereDsHoldsIt) {
  const std::map<std::string, std::set<std::string>> ds = dsParents();
  ASSERT_FALSE(ds.empty());
  ASSERT_TRUE(ds.count("attribute"));
  std::map<std::string, std::set<std::string>> domain = domainParents();
  std::set<std::string> dsKinds;
  for (const auto& k : ds) dsKinds.insert(k.first);
  for (const auto& k : ds) {
    std::set<std::string> held;
    for (const std::string& p : domain[k.first])
      if (dsKinds.count(p)) held.insert(p);
    EXPECT_EQ(held, k.second) << k.first << " is held by other kinds than ds's metamodel gives it";
  }
}
