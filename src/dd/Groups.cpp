#include "drift/dd/Groups.hpp"

#include <map>

#include "drift/dd/Absent.hpp"
#include "drift/dd/Evaluator.hpp"

namespace drift {
namespace dd {

bool Groups::keyOf(const Json& by, const std::string& member, int instance, std::string& key) const {
  Evaluator ev(workspace_, inProgress_);
  ev.vars.emplace_back(member, instance);
  try {
    const Value v = ev.eval(by);
    key = v.form == Value::Form::Entity ? "#" + std::to_string(v.entity) : (v.raw.is_null() ? v.text : v.raw.dump()) + "|" + v.text;
    return true;
  } catch (const Absent&) {
    return false;
  }
}

std::vector<Value> Groups::of(const Json& groups) const {
  const int kind = groups.at("_kind").get<int>();
  const std::string member = groups.at("member").get<std::string>();
  std::vector<std::string> order;
  std::map<std::string, Value> by;
  for (int i = 0; i < workspace_.count(); ++i) {
    const Instance& in = workspace_.instance(i);
    std::string key;
    if (in.kind < 0 || !workspace_.model().isA(in.kind, kind) || !keyOf(groups.at("by"), member, i, key)) continue;
    if (!by.count(key)) {
      order.push_back(key);
      Value group = Value::ofList(Json::array());
      group.entity = i;
      by[key] = group;
    }
    by[key].seq.push_back(i);
    by[key].raw.push_back(in.name);
  }
  std::vector<Value> out;
  for (const std::string& key : order) out.push_back(by[key]);
  return out;
}

}  // namespace dd
}  // namespace drift
