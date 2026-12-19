#include "drift/dd/CheckRunner.hpp"

#include <algorithm>

#include "drift/dd/Absent.hpp"
#include "drift/dd/Cycles.hpp"
#include "drift/dd/Groups.hpp"
#include "drift/dd/Template.hpp"

namespace drift {
namespace dd {

void CheckRunner::run() {
  for (const CheckDecl& check : workspace_.model().checks()) {
    check_ = &check;
    instances_.clear();
    for (const auto& var : check.vars) {
      std::vector<int> of;
      for (int i = 0; i < workspace_.count(); ++i)
        if (workspace_.instance(i).kind >= 0 && workspace_.model().isA(workspace_.instance(i).kind, var.second)) of.push_back(i);
      instances_.push_back(of);
    }
    pick_.assign(check.vars.size(), -1);
    element_.assign(check.vars.size(), Value{});
    bind(0);
  }
}

Evaluator CheckRunner::evaluator(std::size_t upto) const {
  Evaluator ev(workspace_, inProgress_);
  for (std::size_t k = 0; k < upto; ++k)
    if (check_->ins[k].is_null())
      ev.vars.emplace_back(check_->vars[k].first, pick_[k]);
    else
      ev.vals.emplace_back(check_->vars[k].first, element_[k]);
  return ev;
}

void CheckRunner::bindOver(std::size_t n, const std::vector<Value>& members) {
  for (const Value& x : members) {
    element_[n] = x;
    bind(n + 1);
  }
}

void CheckRunner::bind(std::size_t n) {
  if (n == check_->vars.size()) return finding();
  const Json& in = check_->ins[n];
  if (in.is_null()) {
    for (const int i : instances_[n]) {
      pick_[n] = i;
      bind(n + 1);
    }
    return;
  }
  if (in.contains("groups")) return bindOver(n, Groups(workspace_, inProgress_).of(in.at("groups")));
  if (in.contains("cycles")) return bindOver(n, Cycles(workspace_).of(in.at("cycles")));
  std::vector<Value> members;
  try {
    Evaluator ev = evaluator(n);
    members = ev.elements(in);
  } catch (const Absent&) {
    return;
  }
  bindOver(n, members);
}

bool CheckRunner::reports(Evaluator& ev) const {
  try {
    const bool where = !check_->hasWhere || ev.eval(check_->where).holds();
    const bool holds = check_->hasAssert && ev.eval(check_->expr).holds();
    if (!where || (check_->hasAssert && (check_->never ? !holds : holds))) return false;
    for (const auto& value : check_->values) ev.vals.emplace_back(value.first, ev.eval(value.second));  // read by the message as {name}
    return true;
  } catch (const Absent&) {
    return false;
  }
}

void CheckRunner::finding() {
  Evaluator ev = evaluator(check_->vars.size());
  if (!reports(ev)) return;
  if (check_->vars.empty()) {  // a check with no for: one finding with no subject
    const std::string message = Template(ev).fill(check_->message, check_->domain, -1);
    if (check_->located)  // at the check itself, where the domain writes it (DS-1328)
      findings_.emitFree(check_->code, message, check_->location);
    else
      findings_.emitFree(check_->code, message);
    return;
  }
  const int about = subject(ev);
  if (about < 0) return;
  place(ev, workspace_.instance(about), Template(ev).fill(check_->message, check_->domain, about), bound(about));
}

// the other instances the finding binds, by key: those binds names, in its order (DS-1126); with none, every
// variable the check bound to an instance, in the order of its variables (DS-1083); the subject left out, each once
std::vector<std::string> CheckRunner::bound(int about) const {
  std::vector<std::string> out;
  std::vector<std::size_t> order;
  for (const std::string& name : check_->binds)
    for (std::size_t k = 0; k < check_->vars.size(); ++k)
      if (check_->vars[k].first == name) order.push_back(k);
  if (check_->binds.empty())
    for (std::size_t k = 0; k < check_->vars.size(); ++k) order.push_back(k);
  for (const std::size_t k : order) {
    const int i = check_->ins[k].is_null() ? pick_[k] : (element_[k].form == Value::Form::Entity ? element_[k].entity : -1);
    if (i < 0 || i == about) continue;
    const std::string& key = workspace_.instance(i).qualified;
    if (std::find(out.begin(), out.end(), key) == out.end()) out.push_back(key);
  }
  return out;
}

// place at P: an entity's line, or closing(c), where the ref that closes the cycle is written; with none, or one
// absent or unwritten, the finding is at its subject, never dropped (DS-1048)
void CheckRunner::place(Evaluator& ev, const Instance& about, const std::string& message,
                        const std::vector<std::string>& bound) const {
  try {
    const Json& at = check_->place;
    if (check_->hasPlace && at.value("call", "") == "closing") {
      const Value cycle = ev.eval(at.at("args")[0]);
      if (!cycle.place.is_null()) return findings_.emitAt(check_->code, about, location(cycle.place), message, bound);
    } else if (check_->hasPlace) {
      const Value v = ev.eval(at);
      if (v.form == Value::Form::Entity && v.entity >= 0)
        return findings_.emitAt(check_->code, about, workspace_.instance(v.entity), message, bound);
    }
  } catch (const Absent&) {
  }
  findings_.emit(check_->code, about, message, bound);
}

drift::core::finding::Location CheckRunner::location(const Json& written) {
  drift::core::finding::Location out;
  out.file = written.at("file").get<std::string>();
  out.line = written.at("line").get<int>();
  return out;
}

// report at E: an entity, or a ref (its owner); else the first binding (a cycle or group: where it starts)
int CheckRunner::subject(Evaluator& ev) const {
  const int first = check_->ins[0].is_null() ? pick_[0] : element_[0].entity;
  if (!check_->hasSubject) return first;
  try {
    const Json& at = check_->subject;
    if (at.contains("path") && at.at("path").size() == 2) {
      const int owner = ev.var(at.at("path")[0].get<std::string>());
      const int kind = owner >= 0 ? workspace_.instance(owner).kind : -1;
      if (kind >= 0 && workspace_.model().refOf(kind, at.at("path")[1].get<std::string>())) return owner;
    }
    const Value v = ev.eval(at);
    return v.form == Value::Form::Entity ? v.entity : -1;
  } catch (const Absent&) {
    return -1;
  }
}

}  // namespace dd
}  // namespace drift
