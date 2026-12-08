#pragma once

#include <map>
#include <set>
#include <string>
#include <vector>

#include "drift/dd/store/rules/Facts.hpp"

/// A language and a model written by hand, for the rules' unit tests: kinds, flags, relations with the kinds they
/// leave and reach, fields, and entities with their kind and the fields they write.
class FakeFacts : public drift::dd::store::rules::Facts {
 public:
  struct Relation {
    std::set<std::string> from, to;  // empty: any
  };
  std::set<std::string> kindNames{"class", "module", "requirement", "rule", "definition"};
  std::set<std::string> flags{"abstract"};
  std::map<std::string, Relation> relations{{"uses", {{"class"}, {"class"}}}, {"satisfies", {{"rule", "class"}, {"requirement"}}},
                                            {"contains", {}}};
  std::map<std::string, drift::dd::store::rules::FieldSpec> fieldSpecs{{"status", {true, true, {"draft", "approved"}}},
                                                                        {"title", {true, false, {}}}};
  std::map<std::string, std::string> entities{{"p", "module"},         {"p@m", "module"},         {"p@m::C", "class"},
                                              {"p@m::D", "class"},     {"REQ-00001-1", "requirement"}, {"p@m::r", "rule"},
                                              {"p@m::reaches", "definition"}};
  std::map<std::string, std::map<std::string, std::string>> writes{{"REQ-00001-1", {{"status", "draft"}, {"note", "x"}}}};

  bool kind(const std::string& w) const override { return kindNames.count(w); }
  std::vector<std::string> kinds() const override { return {kindNames.begin(), kindNames.end()}; }
  bool flag(const std::string& w) const override { return flags.count(w); }
  bool relation(const std::string& w) const override { return relations.count(w); }
  bool joins(const std::string& r, const std::string& k, bool from) const override {
    const auto& ends = from ? relations.at(r).from : relations.at(r).to;
    return ends.empty() || ends.count(k);
  }
  drift::dd::store::rules::FieldSpec field(const std::string& n) const override {
    const auto it = fieldSpecs.find(n);
    return it == fieldSpecs.end() ? drift::dd::store::rules::FieldSpec{} : it->second;
  }
  std::set<std::string> fields() const override {
    std::set<std::string> out;
    for (const auto& f : fieldSpecs) out.insert(f.first);
    return out;
  }
  bool declared(const std::string& id) const override { return entities.count(id); }
  std::string kindOf(const std::string& id) const override {
    const auto it = entities.find(id);
    return it == entities.end() ? "" : it->second;
  }
  bool written(const std::string& f) const override {
    for (const auto& e : writes)
      if (e.second.count(f)) return true;
    return false;
  }
  bool written(const std::string& f, const std::string& v) const override {
    for (const auto& e : writes) {
      const auto it = e.second.find(f);
      if (it != e.second.end() && it->second == v) return true;
    }
    return false;
  }
  std::set<std::string> writtenFields() const override {
    std::set<std::string> out;
    for (const auto& e : writes)
      for (const auto& f : e.second) out.insert(f.first);
    return out;
  }
};
