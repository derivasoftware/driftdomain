#include "drift/dd/MeaningCount.hpp"

#include <algorithm>
#include <map>
#include <regex>
#include <set>
#include <tuple>

#include "drift/dd/ValueCheck.hpp"
#include "drift/dd/store/QualifiedRoot.hpp"

namespace drift {
namespace dd {

std::vector<InstanceHit> MeaningCount::predicted(const Engine& before, const Engine& after,
                                                 const std::vector<DomainChange>& changes) {
  std::vector<InstanceHit> out;
  std::map<std::string, std::regex> patterns;  // each name pattern compiled once
  const Workspace& ws = before.workspace();
  for (int id = 0; id < ws.count(); ++id) {
    const Instance& in = ws.instance(id);
    if (in.kind < 0 || ws.idOf(in.qualified) != id) continue;  // of no kind the earlier version knew; a name once
    const KindDecl& was = before.model().kind(in.kind);
    const std::vector<std::string> keys = lineage(before.model(), in.kind);
    const int now = after.model().kindId(was.qualified);
    if (now < 0) {
      out.push_back({in.qualified, "kind removed: " + was.qualified, keyOf(changes, keys, "")});
      continue;
    }
    const KindDecl& is = after.model().kind(now);
    if (is.abstract && !was.abstract) out.push_back({in.qualified, "made abstract: " + was.qualified, keyOf(changes, keys, "")});
    const std::string local = drift::dd::store::QualifiedRoot::local(in.name);
    if (is.pattern && is.pattern != was.pattern && !std::regex_search(local, compiled(patterns, *is.pattern)) &&
        (!was.pattern || std::regex_search(local, compiled(patterns, *was.pattern))))
      out.push_back({in.qualified, "name pattern: " + *is.pattern, keyOf(changes, keys, "")});
    attributes(before, after, in, now, keys, changes, out);
    refs(before, after, id, now, keys, changes, out);
  }
  return out;
}

void MeaningCount::attributes(const Engine& before, const Engine& after, const Instance& in, int now,
                              const std::vector<std::string>& lineage, const std::vector<DomainChange>& changes,
                              std::vector<InstanceHit>& out) {
  for (const auto& written : in.attributes.items()) {
    const AttributeDecl* was = before.model().attributeOf(in.kind, written.key());
    if (!was || !ValueCheck::fits(before.model(), was->type, written.value())) continue;  // refused before too
    const AttributeDecl* is = after.model().attributeOf(now, written.key());
    if (!is)
      out.push_back({in.qualified, "attribute removed: " + written.key(), keyOf(changes, lineage, written.key())});
    else if (!ValueCheck::fits(after.model(), is->type, written.value())) {
      std::string key = memberKey(changes, lineage, written.key());
      if (key.empty() && is->type.enumeration >= 0) {  // a value its enum no longer holds: the enum's change
        const std::string suffix = ":" + after.model().enumAt(is->type.enumeration).name;
        for (const DomainChange& c : changes)
          if (c.kind == "enum" && c.key.size() >= suffix.size() &&
              c.key.compare(c.key.size() - suffix.size(), suffix.size(), suffix) == 0) {
            key = c.key;
            break;
          }
      }
      if (key.empty()) key = keyOf(changes, lineage, "");
      out.push_back({in.qualified, "value refused: " + written.key(), key});
    }
  }
  for (const AttributeDecl& is : after.model().kind(now).attributes)
    if (!in.attributes.contains(is.name) && required(&is) && !required(before.model().attributeOf(in.kind, is.name)) &&
        !(is.held && holds(after, in.qualified, is.name)))  // a held one it holds from a container (DS-1061)
      out.push_back({in.qualified, "attribute required: " + is.name, keyOf(changes, lineage, is.name)});
}

void MeaningCount::refs(const Engine& before, const Engine& after, int id, int now, const std::vector<std::string>& lineage,
                        const std::vector<DomainChange>& changes, std::vector<InstanceHit>& out) {
  const Instance& in = before.workspace().instance(id);
  for (const int r : before.model().kind(in.kind).refs) {
    const RefDecl& was = before.model().ref(r);
    const long long n = in.refs.contains(was.name) ? static_cast<long long>(in.refs.at(was.name).size()) : 0;
    const RefDecl* is = after.model().refOf(now, was.name);
    const auto within = [n](const RefDecl& ref) { return n >= ref.min && (ref.max < 0 || n <= ref.max); };
    if (!is) {
      if (n > 0) out.push_back({in.qualified, "ref removed: " + was.name, keyOf(changes, lineage, was.name)});
      continue;
    }
    if (within(was) && !within(*is)) out.push_back({in.qualified, "ref bounds: " + was.name, keyOf(changes, lineage, was.name)});
    const std::vector<int>* targets = before.workspace().relation(was.id).forward(id);
    if (!targets) continue;
    for (const int t : *targets) {
      const Instance& to = before.workspace().instance(t);
      if (to.kind < 0 || !before.model().accepts(was, to.kind, to.kindText)) continue;
      const int k = after.model().kindId(before.model().kind(to.kind).qualified);
      if (k < 0 || after.model().accepts(*is, k, to.kindText)) continue;
      out.push_back({in.qualified, "ref target: " + was.name, keyOf(changes, lineage, was.name)});
      break;
    }
  }
  for (const int r : after.model().kind(now).refs) {
    const RefDecl& is = after.model().ref(r);
    if (before.model().refOf(in.kind, is.name) || is.min == 0) continue;
    const long long n = in.refs.contains(is.name) ? static_cast<long long>(in.refs.at(is.name).size()) : 0;
    if (n < is.min) out.push_back({in.qualified, "ref required: " + is.name, keyOf(changes, lineage, is.name)});
  }
}

std::vector<InstanceHit> MeaningCount::reached(const Engine& before, const Engine& after,
                                               const std::vector<DomainChange>& changes) {
  std::vector<InstanceHit> out;
  const Workspace& ws = before.workspace();
  for (int id = 0; id < ws.count(); ++id) {
    const Instance& in = ws.instance(id);
    if (in.kind < 0 || ws.idOf(in.qualified) != id) continue;
    const int now = after.model().kindId(before.model().kind(in.kind).qualified);
    if (now < 0) continue;
    for (const auto& written : in.attributes.items()) {
      const AttributeDecl* was = before.model().attributeOf(in.kind, written.key());
      const AttributeDecl* is = after.model().attributeOf(now, written.key());
      if (!is || !ValueCheck::fits(after.model(), is->type, written.value())) continue;
      const bool refused = !was || !ValueCheck::fits(before.model(), was->type, written.value());
      if (refused)
        out.push_back({in.qualified, "value accepted: " + written.key(),
                       keyOf(changes, lineage(after.model(), now), written.key())});
      else if (is->clause != was->clause && !is->clause.empty())  // its text is now read as a clause of the rule language
        out.push_back({in.qualified, "read as " + is->clause + ": " + written.key(),
                       keyOf(changes, lineage(after.model(), now), written.key())});
    }
  }
  return out;
}

std::vector<NewFinding> MeaningCount::observed(const std::vector<Reported>& was, const std::vector<Reported>& is) {
  std::map<std::pair<std::string, std::string>, int> before;  // by code and subject: a message reworded is prose
  for (const Reported& r : was) ++before[{r.finding.code, r.finding.subject}];
  std::vector<NewFinding> out;
  for (const Reported& r : is) {
    int& left = before[{r.finding.code, r.finding.subject}];
    if (left > 0)
      --left;
    else
      out.push_back({r.finding.code, r.finding.subject, r.finding.message, "", ""});
  }
  std::sort(out.begin(), out.end(), [](const NewFinding& a, const NewFinding& b) {
    return std::tie(a.subject, a.code, a.message) < std::tie(b.subject, b.code, b.message);
  });
  return out;
}

void MeaningCount::attribute(std::vector<NewFinding>& found, const std::vector<InstanceHit>& hits,
                             const std::vector<InstanceHit>& reached, const std::vector<DomainChange>& changes) {
  std::map<std::string, std::vector<const InstanceHit*>> on;  // instance -> what reaches it, then its predicted hits
  for (const InstanceHit& h : reached) on[h.instance].push_back(&h);
  for (const InstanceHit& h : hits) on[h.instance].push_back(&h);
  for (NewFinding& f : found) {
    for (const DomainChange& c : changes)
      if (c.verdict == Verdict::Checks && !c.code.empty() && c.code == f.code) {
        f.cause = "check";
        f.key = c.key;
        break;
      }
    if (!f.cause.empty()) continue;
    const auto it = on.find(f.subject);
    if (it == on.end()) continue;
    f.cause = "schema";
    f.key = it->second.front()->key;
    f.fallback = true;  // no hit its code names: what reaches it, else its first hit
    for (const InstanceHit* h : it->second)
      if (says(f.code, h->why)) {
        f.key = h->key;
        f.fallback = false;
        break;
      }
  }
}

const std::regex& MeaningCount::compiled(std::map<std::string, std::regex>& outPatterns, const std::string& pattern) {
  auto it = outPatterns.find(pattern);
  if (it == outPatterns.end()) it = outPatterns.emplace(pattern, std::regex(pattern)).first;
  return it->second;
}

bool MeaningCount::says(const std::string& code, const std::string& why) {
  static const std::map<std::string, std::vector<std::string>> by = {
      {"E-ATTR-UNKNOWN", {"attribute removed", "ref removed"}}, {"E-ATTR-TYPE", {"value refused"}},
      {"E-ATTR-MISSING", {"attribute required"}},           {"E-MULTIPLICITY", {"ref bounds", "ref required"}},
      {"E-KIND-UNKNOWN", {"kind removed"}},                  {"E-NAME-PATTERN", {"name pattern"}}};
  // a code no free check reports is a check's or a rule's, which reads the instance as the schema now says: a value
  // now accepted or read otherwise reaches it (DS-1065), and an attribute or a ref no longer declared is one it now
  // sees as unknown (DS-1080)
  static const std::vector<std::string> kDomainCheck = {"value accepted", "read as", "attribute removed", "ref removed"};
  const auto it = by.find(code);
  const std::vector<std::string>& whys = it == by.end() ? kDomainCheck : it->second;
  for (const std::string& w : whys)
    if (why.compare(0, w.size(), w) == 0) return true;
  return false;
}

std::vector<InstanceHit> MeaningCount::unobserved(const std::vector<InstanceHit>& hits, const std::vector<NewFinding>& found) {
  std::set<std::string> seen;
  for (const NewFinding& f : found) seen.insert(f.subject);
  std::vector<InstanceHit> out;
  for (const InstanceHit& h : hits)
    if (!seen.count(h.instance)) out.push_back(h);
  return out;
}

std::vector<std::string> MeaningCount::lineage(const Model& model, int kind) {
  std::vector<std::string> out;
  for (int k = kind; k >= 0; k = model.kind(k).parent) {
    const KindDecl& decl = model.kind(k);
    out.push_back(decl.qualified);
    const std::string domain = decl.qualified.substr(0, decl.qualified.find(':'));
    if (decl.source.is_object() && decl.source.contains("traits"))
      for (const Json& t : decl.source.at("traits"))
        if (t.is_string()) out.push_back(Model::qualify(t.get<std::string>(), domain));
  }
  return out;
}

std::string MeaningCount::keyOf(const std::vector<DomainChange>& changes, const std::vector<std::string>& lineage,
                                const std::string& member) {
  const std::string key = member.empty() ? std::string() : memberKey(changes, lineage, member);
  if (!key.empty()) return key;
  for (const std::string& owner : lineage)
    for (const DomainChange& c : changes)
      if (c.key == owner || c.from == owner) return c.key;
  return "";
}

std::string MeaningCount::memberKey(const std::vector<DomainChange>& changes, const std::vector<std::string>& lineage,
                                    const std::string& member) {
  for (const std::string& owner : lineage)
    for (const DomainChange& c : changes)
      if (c.key == owner + "." + member || c.from == owner + "." + member) return c.key;  // a moved one by where it was
  return "";
}

bool MeaningCount::holds(const Engine& after, const std::string& qualified, const std::string& attribute) {
  const int id = after.workspace().idOf(qualified);
  return id >= 0 && after.workspace().instance(id).values.count(attribute) > 0;
}

bool MeaningCount::required(const AttributeDecl* attribute) {
  return attribute && !attribute->optional && !attribute->hasDefault;
}

}  // namespace dd
}  // namespace drift
