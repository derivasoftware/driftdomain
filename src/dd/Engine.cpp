#include "drift/dd/Engine.hpp"

#include "drift/dd/CheckRunner.hpp"
#include "drift/dd/FreeChecks.hpp"
#include "drift/dd/HeldValues.hpp"
#include "drift/dd/InstanceLoader.hpp"
#include "drift/dd/IrLoader.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/RuleLanguage.hpp"
#include "drift/dd/RuleRunner.hpp"

#include <utility>

namespace drift {
namespace dd {

void Engine::loadIr(const Json& ir) {
  IrLoader(model_).load(ir);
  codes_ = std::make_unique<Codes>(model_);
  findings_ = std::make_unique<Findings>(model_, *codes_);
}

void Engine::loadInstances(const Json& document) {
  if (!codes_) throw LoadError("instances loaded before a domain document");
  InstanceLoader(model_, workspace_).load(document);
}

void Engine::loadInstances(Json&& document) {
  if (!codes_) throw LoadError("instances loaded before a domain document");
  InstanceLoader(model_, workspace_).load(std::move(document));
}

std::vector<Reported> Engine::run() {
  if (!findings_) throw LoadError("run before a domain document is loaded");
  findings_->clear();
  workspace_.reset();
  inProgress_.clear();
  unread_.clear();
  for (const std::string& external : model_.externals()) unread_.refer(external);  // the extends' domains not loaded
  FreeChecks checks(model_, workspace_, *findings_, unread_);
  checks.run();
  HeldValues(model_, workspace_).run();  // after the written values and the relations, before any rule reads one
  checks.heldMissing();                   // a required held attribute, once what it holds is settled (DS-1061)
  RuleRunner(workspace_, *findings_, inProgress_).run();
  RuleLanguage(workspace_, *findings_).run();  // the rules and definitions the document writes (DS-960)
  CheckRunner(workspace_, *findings_, inProgress_).run();
  return findings_->sorted();
}

bool Engine::fails(const std::vector<Reported>& findings) const { return findings_->fails(findings); }

std::string Engine::severityName(const Reported& reported) const {
  return codes_->catalogue().severityOf(reported.finding.severity).name;
}

std::string Engine::written(const std::vector<Reported>& findings) const { return findings_->written(findings, unread_.names()); }

}  // namespace dd
}  // namespace drift
