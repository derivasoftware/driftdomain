#include "drift/dd/MeaningJson.hpp"

#include <set>

#include "drift/dd/DomainMeaning.hpp"

namespace drift {
namespace dd {

Json MeaningJson::of(const std::vector<DomainChange>& changes, const std::vector<InstanceHit>& hits,
                     const std::vector<InstanceHit>& reached, const std::vector<NewFinding>& found,
                     const std::vector<InstanceHit>& unobserved) {
  Json out = Json::object();
  out["matching"] = "ladder";
  Json listed = Json::array();
  Json verdicts = {{"breaking", 0}, {"checks", 0}, {"neutral", 0}, {"cosmetic", 0}};
  for (const DomainChange& c : changes) {
    Json one = {{"key", c.key}, {"kind", c.kind}, {"change", c.change}, {"fields", c.fields}, {"verdict", DomainMeaning::name(c.verdict)}};
    if (!c.code.empty()) one["code"] = c.code;
    if (!c.from.empty()) one["from"] = c.from;
    if (!c.rule.empty()) one["rule"] = c.rule;
    listed.push_back(one);
    verdicts[DomainMeaning::name(c.verdict)] = verdicts[DomainMeaning::name(c.verdict)].get<int>() + 1;
  }
  out["changes"] = listed;
  out["verdicts"] = verdicts;
  Json predicted = Json::array();
  std::set<std::string> instances;
  for (const InstanceHit& h : hits) {
    predicted.push_back(hit(h));
    instances.insert(h.instance);
  }
  out["predicted"] = predicted;
  Json reach = Json::array();
  for (const InstanceHit& h : reached) reach.push_back(hit(h));
  out["reached"] = reach;
  Json observed = Json::array();
  Json unattributed = Json::array();
  std::set<std::string> subjects;
  int schema = 0;
  int check = 0;
  int fallback = 0;
  for (const NewFinding& f : found) {
    const Json one = {{"code", f.code}, {"subject", f.subject}, {"message", f.message}, {"cause", f.cause}, {"key", f.key}, {"fallback", f.fallback}};
    observed.push_back(one);
    subjects.insert(f.subject);
    if (f.fallback) ++fallback;
    if (f.cause == "schema") ++schema;
    else if (f.cause == "check") ++check;
    else unattributed.push_back(one);
  }
  out["observed"] = observed;
  out["unattributed"] = unattributed;
  Json missed = Json::array();
  for (const InstanceHit& h : unobserved) missed.push_back(hit(h));
  out["unobserved"] = missed;
  out["counts"] = {{"instances_predicted", instances.size()}, {"instances_observed", subjects.size()},
                   {"reached", reached.size()},
                   {"observed", found.size()}, {"by_schema", schema}, {"by_fallback", fallback}, {"by_check", check},
                   {"unattributed", unattributed.size()}, {"unobserved", unobserved.size()}};
  return out;
}

Json MeaningJson::hit(const InstanceHit& h) {
  return {{"instance", h.instance}, {"why", h.why}, {"key", h.key}};
}

}  // namespace dd
}  // namespace drift
