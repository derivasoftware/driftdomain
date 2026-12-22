#include "drift/dd/DomainFacts.hpp"

#include <map>

#ifndef DRIFTDOMAIN_VERSION
#define DRIFTDOMAIN_VERSION ""
#endif

namespace drift {
namespace dd {

using drift::core::facts::Containment;
using drift::core::facts::FactBase;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;

const Json& DomainFacts::member(const Json& x, const char* name) {
  static const Json none = Json::array();
  return x.is_object() && x.contains(name) && !x.at(name).is_null() ? x.at(name) : none;
}

FactBase DomainFacts::of(const Json& document, const std::string& revision) {
  FactBase out;
  const struct {
    const char* name;
    Perspective perspective;
  } kinds[] = {{"domain", Perspective::Static},     {"enum", Perspective::Static},     {"trait", Perspective::Static},
               {"entity", Perspective::Static},     {"attribute", Perspective::Static}, {"ref", Perspective::Static},
               {"rule", Perspective::Logic},        {"transition", Perspective::Dynamic}, {"check", Perspective::Logic},
               {"code", Perspective::Logic},        {"relation", Perspective::Static},  {"type", Perspective::Static},
               {"words", Perspective::View},        {"tag", Perspective::View},
               {"drawn", Perspective::View}};
  for (const auto& k : kinds)  // an attribute's rules are known by their place
    out.kind(k.name, k.perspective, std::string(k.name) == "attribute" ? Containment::Ordered : Containment::Keyed);
  out.relationKind("inherits", false);
  out.relationKind("ref", false);

  std::map<std::string, int> seen;  // a key declared again is told apart by its place: key#2, key#3
  const auto unique = [&](const std::string& key) {
    const int n = ++seen[key];
    return n == 1 ? key : key + "#" + std::to_string(n);
  };
  drift::core::facts::Frame frame;
  for (const Json& dom : member(document, "domains")) {
    const std::string d = dom.at("name").get<std::string>();
    frame.roots.push_back(d);
    declare(out, unique(d), "domain", "", Json::object(), {});
    for (const Json& en : member(dom, "enums")) declare(out, unique(d + ":" + en.at("name").get<std::string>()), "enum", d, en, {"name"});
    for (const char* group : {"traits", "entities"}) {
      const char* kind = std::string(group) == "traits" ? "trait" : "entity";
      for (const Json& x : member(dom, group)) {
        const std::string key = unique(d + ":" + x.at("name").get<std::string>());
        declare(out, key, kind, d, x, {"name", "attributes", "refs", "rules", "transitions", "drawn"});  // those are its children
        if (x.contains("drawn")) declare(out, key + "#drawn", "drawn", key, x.at("drawn"), {});  // how it is drawn (DS-1353)
        if (x.contains("parent") && x.at("parent").is_string() && !x.at("parent").get<std::string>().empty())
          out.relation("inherits", key, qualified(d, x.at("parent").get<std::string>()), "");
        for (const Json& a : member(x, "attributes")) {
          const std::string at = unique(key + "." + a.at("name").get<std::string>());
          declare(out, at, "attribute", key, a, {"name", "rules"});
          int i = 0;
          for (const Json& rule : member(a, "rules")) declare(out, unique(at + "#rule" + std::to_string(i++)), "rule", at, Json{{"body", rule}}, {});
        }
        for (const Json& r : member(x, "refs")) {
          declare(out, unique(key + "." + r.at("name").get<std::string>()), "ref", key, r, {"name", "rules"});
          const Json& target = r.contains("target") ? r.at("target") : Json();
          if (target.is_string()) out.relation("ref", key, qualified(d, target.get<std::string>()), "");
          if (target.is_array())  // a union: one relation to each kind it names
            for (const Json& t : target)
              if (t.is_string()) out.relation("ref", key, qualified(d, t.get<std::string>()), "");
        }
        for (const Json& t : member(x, "transitions")) declare(out, unique(key + "~" + text(t)), "transition", key, Json{{"t", t}}, {});
        for (const Json& rule : member(x, "rules")) declare(out, unique(key + "#rule:" + text(rule)), "rule", key, Json{{"body", rule}}, {});
      }
    }
    for (const Json& ch : member(dom, "checks")) declare(out, unique(d + ":check:" + ch.at("code").get<std::string>()), "check", d, ch, {"code"});
    for (const Json& co : member(dom, "codes")) declare(out, unique(d + ":code:" + co.at("code").get<std::string>()), "code", d, co, {"code"});
    for (const Json& r : member(dom, "relations")) declare(out, unique(d + ":relation:" + r.at("name").get<std::string>()), "relation", d, r, {"name"});
    for (const Json& t : member(dom, "types")) declare(out, unique(d + ":type:" + t.at("name").get<std::string>()), "type", d, t, {"name"});
    for (const Json& t : member(dom, "tags")) declare(out, unique(d + ":tag:" + t.at("name").get<std::string>()), "tag", d, t, {"name"});
    for (const char* part : {"words"})
      if (dom.contains(part) && dom.at(part).is_object())
        for (const auto& [k, v] : dom.at(part).items()) declare(out, unique(d + ":" + part + ":" + k), part, d, Json{{"value", v}}, {});
  }
  frame.tool = "driftdomain";
  frame.engine = DRIFTDOMAIN_VERSION;
  frame.revision = revision;
  out.frame(frame);
  out.seal();
  return out;
}

void DomainFacts::declare(FactBase& out, const std::string& key, const char* kind, const std::string& parent, const Json& written,
                          std::initializer_list<const char*> skip) {
  out.entity(key, kind, parent);
  for (const auto& [name, value] : written.items()) {
    bool skipped = false;
    for (const char* s : skip) skipped = skipped || name == s;
    if (!skipped) field(out, key, kind, name, value);
  }
}

void DomainFacts::field(FactBase& out, const std::string& key, const char* kind, const std::string& name, const Json& value) {
  if (value.is_null()) return;  // written null: no value
  if (out.fieldNamed(kind, name) == FactBase::none()) out.field(kind, name, classOf(name));
  out.value(key, name, text(value));
}

std::string DomainFacts::qualified(const std::string& domain, const std::string& written) {
  return written.find(':') == std::string::npos ? domain + ":" + written : written;
}

FieldClass DomainFacts::classOf(const std::string& field) {
  // concept and tags say how a reader takes an entity, and no instance is judged by them (DS-1376)
  if (field == "concept" || field == "tags") return FieldClass::Prose;
  return field == "meaning" || field == "message" || field == "fix" || field == "note" ? FieldClass::Prose : FieldClass::Semantic;
}

std::string DomainFacts::text(const Json& value) { return value.is_string() ? value.get<std::string>() : value.dump(); }

}  // namespace dd
}  // namespace drift
