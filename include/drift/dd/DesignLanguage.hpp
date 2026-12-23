#ifndef DRIFTDOMAIN_DD_DESIGNLANGUAGE_HPP
#define DRIFTDOMAIN_DD_DESIGNLANGUAGE_HPP

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/rules/Evaluator.hpp"
#include "drift/dd/DesignFacts.hpp"

namespace drift {
namespace dd {

/// The metadomain as the core's evaluator reads a tool's language.
class DesignLanguage : public drift::core::rules::IDomain {
 public:
  static const std::set<std::string>& kinds() {
    static const std::set<std::string> kKinds = {"entity", "trait", "enum", "attribute", "ref", "module", "tag", "diagnostic"};
    return kKinds;
  }
  /// What a rule asks of a thing with `is`, beside its kind: the marks its construct writes.
  static const std::set<std::string>& flags() {
    static const std::set<std::string> kFlags = {"concept", "abstract", "top", "ordered", "derived"};
    return kFlags;
  }
  bool isKind(const std::string& name) const override { return kinds().count(name) > 0; }
  bool isConstantKind(const std::string& name) const override { static_cast<void>(name); return false; }  // DesignRules reads every name already
  bool isNamespaceKind(const std::string& name) const override { static_cast<void>(name); return false; }
  bool isRelation(const std::string& name) const override { return ends().count(name) > 0; }
  bool joins(const std::string& relation, const std::string& kind, bool from) const override {
    const auto end = ends().find(relation);
    if (end == ends().end()) return true;
    const std::set<std::string>& may = from ? end->second.first : end->second.second;
    return may.count(kind) > 0;
  }
  const std::vector<std::string>& fields() const override { return fields_; }
  bool declares(const std::string& field) const override { return std::find(fields_.begin(), fields_.end(), field) != fields_.end(); }
  bool isList(const std::string& field) const override { static_cast<void>(field); return false; }
  const std::vector<std::string>* values(const std::string& field) const override { static_cast<void>(field); return nullptr; }
  const std::string& severityField() const override { return severity_; }
  const std::string& warningValue() const override { return warning_; }
  bool intoUnread(const std::string& name) const override { static_cast<void>(name); return false; }

 private:
  using Ends = std::map<std::string, std::pair<std::set<std::string>, std::set<std::string>>>;
  static const Ends& ends() {
    static const Ends kEnds = {{"base", {{"entity"}, {"entity", "trait"}}},
                               {"items", {{"entity"}, {"attribute", "ref"}}},
                               {"target", {{"ref"}, {"entity", "trait"}}},
                               {"tagged", {{"entity"}, {"tag"}}},
                               {"about", {{"diagnostic"}, {"entity"}}}};
    return kEnds;
  }
  std::vector<std::string> fields_{"base", "fix", "inverse", "meaning", "multiplicity", "note", "severity", "type"};
  std::string severity_ = "severity";
  std::string warning_ = "warning";
};

/// Every name was read before: an identity is its own.
class DesignNames : public drift::core::rules::INames {
 public:
  explicit DesignNames(const DesignFacts& facts) : facts_(facts) {}
  std::string resolve(const std::string& name, const std::string& scope) const override { static_cast<void>(scope); return facts_.holds(name) ? name : ""; }

 private:
  const DesignFacts& facts_;
};

/// Where each thing of a design is written.
class DesignPlaces : public drift::core::rules::IPlaces {
 public:
  explicit DesignPlaces(const DesignFacts& facts) : facts_(facts) {}
  drift::core::finding::Location of(const std::string& id) const override { return facts_.location(id); }

 private:
  const DesignFacts& facts_;
};

/// Keeps the breaches; a rule states no table and is restated by none.
class DesignOutput : public drift::core::rules::IOutput {
 public:
  void breach(const std::string& rule, drift::core::rules::Breach breach) override { breaches.emplace_back(rule, std::move(breach)); }
  void tabulate(const std::string& rule, drift::core::rules::Tabulated tabulated) override { static_cast<void>(rule); static_cast<void>(tabulated); }
  void speak(const std::string& rule, const std::string& said) override { static_cast<void>(rule); static_cast<void>(said); }
  void restate(const std::string& rule, const drift::core::rules::Formula& formula) override { static_cast<void>(rule); static_cast<void>(formula); }
  std::vector<std::pair<std::string, drift::core::rules::Breach>> breaches;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DESIGNLANGUAGE_HPP
