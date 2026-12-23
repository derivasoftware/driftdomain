#include "drift/dd/DesignFacts.hpp"

#include <algorithm>

#include "drift/dd/Model.hpp"
#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

using drift::core::facts::Containment;
using drift::core::facts::FieldClass;
using drift::core::facts::Perspective;

DesignFacts::DesignFacts(const Json& document) {
  for (const char* kind : {"domain", "module", "entity", "trait", "enum", "attribute", "ref", "tag", "diagnostic", "rule", "definition"}) {
    base_.kind(kind, Perspective::Static, Containment::Keyed);
    for (const char* field : {"@name", "@flags", "meaning", "type", "multiplicity", "base", "inverse", "severity", "fix", "note"})
      base_.field(kind, field, FieldClass::Semantic);
  }
  for (const char* relation : {"contains", "base", "items", "target", "tagged", "about"}) base_.relationKind(relation, false);

  for (const Json& t : SceneFacts::list(document, "traits")) {  // written outside every domain
    const std::string name = SceneFacts::text(t, "name");
    if (!put(name, "trait", "", name, t)) continue;
    traits_[name] = &t;
    members(name, "", t);
  }
  for (const Json& domain : SceneFacts::list(document, "domains")) {
    const std::string d = SceneFacts::text(domain, "name");
    put(d, "domain", "", d, Json::object());
    for (const Json& t : SceneFacts::list(domain, "tags")) put(d + ":tag:" + SceneFacts::text(t, "name"), "tag", d, SceneFacts::text(t, "name"), t);
    const struct {
      const char* list;
      const char* kind;
    } declared[] = {{"enums", "enum"}, {"traits", "trait"}, {"entities", "entity"}};
    for (const auto& group : declared)
      for (const Json& x : SceneFacts::list(domain, group.list)) {
        const std::string name = SceneFacts::text(x, "name");
        const std::string id = qualified(d, name);
        if (!put(id, group.kind, moduleOf(d, name), SceneFacts::own(name), x)) continue;
        names_.insert(SceneFacts::own(name));
        if (group.kind == std::string("enum")) continue;
        (group.kind == std::string("entity") ? entities_ : traits_)[id] = &x;
        members(id, d, x);
      }
  }
  for (const Json& layer : SceneFacts::list(document, "layers")) {
    const std::string l = SceneFacts::text(layer, "name");
    for (const Json& r : SceneFacts::list(layer, "relations")) {
      const std::string from = SceneFacts::end(r, "from");
      const std::string id = from + "." + SceneFacts::text(r, "name") + "@" + l;
      if (!entities_.count(from) || !put(id, "ref", from, SceneFacts::text(r, "name"), r)) continue;
      held_[from].push_back(id);
      targets(id, "", r.at("to").value("entity", Json()));
    }
    for (const Json& e : SceneFacts::list(layer, "extensions"))  // the attributes a layer adds
      if (entities_.count(SceneFacts::text(e, "entity"))) members(SceneFacts::text(e, "entity"), "", e);
  }
  for (const auto& [ref, domain, name] : targets_) base_.relation("target", ref, named(domain, name), "");
  const std::set<std::string> core = Model::bases().at("entities").get<std::set<std::string>>();  // no trait of that name is meant
  for (const auto& entity : entities_) {
    const std::vector<std::string> up = line(entity.first);
    under(entity.first, up);
    for (std::size_t i = 1; i < up.size(); ++i) base_.relation("base", entity.first, up[i], "");
    const std::string d = entity.first.substr(0, entity.first.find(':'));
    const std::string parent = SceneFacts::text(*entity.second, "parent");
    if (up.size() == 1 && !parent.empty() && !core.count(parent) && traits_.count(named(d, parent))) base_.relation("base", entity.first, named(d, parent), "");
    for (const Json& t : SceneFacts::list(*entity.second, "tags")) base_.relation("tagged", entity.first, d + ":tag:" + t.get<std::string>(), "");
    items(entity.first, up);
    for (const auto& ref : anyKind_) base_.relation("target", ref.first, entity.first, "");  // any kind: this one too
  }
  for (const Json& domain : SceneFacts::list(document, "domains")) diagnostics(SceneFacts::text(domain, "name"), domain);
}

bool DesignFacts::put(const std::string& id, const std::string& kind, const std::string& parent, const std::string& name, const Json& written) {
  PlacedDesign at{kind, name, {}, placed_.size()};
  if (written.contains("location")) {  // a document written by hand may say no place
    at.location.file = SceneFacts::text(written.at("location"), "file");
    at.location.line = written.at("location").value("line", 1);
  }
  if (!placed_.emplace(id, at).second) return false;
  base_.entity(id, kind, parent);
  value(id, "@name", name);
  std::string flags;
  for (const auto& [key, set] : written.items())
    if (set.is_boolean() && set.get<bool>()) flags += (flags.empty() ? "" : ",") + key;
  if (!flags.empty()) value(id, "@flags", flags);
  if (kind != "rule" && kind != "definition")
    for (const char* text : {"meaning", "inverse", "severity", "fix", "note"}) value(id, text, SceneFacts::text(written, text));
  return true;
}

void DesignFacts::value(const std::string& id, const std::string& field, const std::string& text) {
  if (text.find_first_not_of(" \t\n") != std::string::npos) base_.value(id, field, text);  // blank says nothing
}

std::string DesignFacts::moduleOf(const std::string& domain, const std::string& name) {
  std::string in = domain;
  for (std::size_t dot = name.find('.'); dot != std::string::npos; dot = name.find('.', dot + 1)) {
    const std::string path = name.substr(0, dot);
    const std::string id = domain + ":module:" + path;
    put(id, "module", in, SceneFacts::own(path), Json::object());
    in = id;
  }
  return in;
}

void DesignFacts::members(const std::string& id, const std::string& domain, const Json& written) {
  for (const Json& a : SceneFacts::list(written, "attributes")) {
    const std::string name = SceneFacts::text(a, "name");
    if (!put(id + "." + name, "attribute", id, name, a)) continue;
    if (a.contains("type")) value(id + "." + name, "type", SceneFacts::typeName(a.at("type")));
    held_[id].push_back(id + "." + name);
  }
  for (const Json& r : SceneFacts::list(written, "refs")) {
    const std::string name = SceneFacts::text(r, "name");
    if (!put(id + "." + name, "ref", id, name, r)) continue;
    value(id + "." + name, "multiplicity", SceneFacts::multiplicity(r));
    value(id + "." + name, "base", SceneFacts::text(r, "base"));
    held_[id].push_back(id + "." + name);
    targets(id + "." + name, domain, r.value("target", Json()));
  }
}

void DesignFacts::targets(const std::string& ref, const std::string& domain, const Json& target) {
  for (const Json& t : target.is_array() ? target : Json::array({target})) {
    if (!t.is_string()) continue;
    if (t == "*")
      anyKind_[ref];
    else
      targets_.push_back({ref, domain, t.get<std::string>()});
  }
}

void DesignFacts::items(const std::string& entity, const std::vector<std::string>& up) {
  std::set<std::string> had;
  const auto give = [&](const std::string& holder) {
    for (const std::string& member : held_[holder])
      if (had.insert(member).second) base_.relation("items", entity, member, "");
  };
  for (const std::string& at : up) {
    give(at);
    for (const Json& t : SceneFacts::list(*entities_.at(at), "traits")) {
      const std::string own = qualified(at.substr(0, at.find(':')), t.get<std::string>());
      give(traits_.count(own) ? own : t.get<std::string>());
    }
  }
}

void DesignFacts::diagnostics(const std::string& domain, const Json& written) {
  for (const Json& c : SceneFacts::list(written, "codes")) put(domain + ":code:" + SceneFacts::text(c, "code"), "diagnostic", domain, SceneFacts::text(c, "code"), c);
  for (const Json& c : SceneFacts::list(written, "checks")) {
    const std::string code = domain + ":code:" + SceneFacts::text(c, "code");
    put(code, "diagnostic", domain, SceneFacts::text(c, "code"), c);
    const Json& bindings = SceneFacts::list(c, "for");
    if (bindings.empty()) ranged(code, domain, c);
    for (const Json& b : bindings) {
      about(code, qualified(domain, SceneFacts::text(b, "entity")));
      for (const char* over : {"cycles", "groups"})
        if (b.contains(over)) about(code, qualified(domain, SceneFacts::text(b.at(over), "entity")));
    }
  }
}

void DesignFacts::ranged(const std::string& code, const std::string& domain, const Json& expression) {
  if (expression.is_object() && expression.contains("quant") && expression.contains("entity"))
    about(code, qualified(domain, SceneFacts::text(expression, "entity")));
  if (!expression.is_structured()) return;
  for (const Json& inner : expression) ranged(code, domain, inner);
}

void DesignFacts::about(const std::string& code, const std::string& bound) {
  const auto reached = below_.find(bound);
  if (reached == below_.end()) return;
  for (const std::string& entity : reached->second) base_.relation("about", code, entity, "");
}

void DesignFacts::under(const std::string& entity, const std::vector<std::string>& up) {
  const auto reach = [&](const std::string& bound) {
    std::vector<std::string>& below = below_[bound];
    if (below.empty() || below.back() != entity) below.push_back(entity);
  };
  for (const std::string& at : up) {
    reach(at);
    for (const Json& t : SceneFacts::list(*entities_.at(at), "traits")) reach(qualified(at.substr(0, at.find(':')), t.get<std::string>()));
  }
}

std::vector<std::string> DesignFacts::line(const std::string& entity) const {
  std::vector<std::string> out;
  for (std::string at = entity; entities_.count(at) && std::find(out.begin(), out.end(), at) == out.end();) {  // a loop ends
    out.push_back(at);
    at = qualified(at.substr(0, at.find(':')), SceneFacts::text(*entities_.at(at), "parent"));
  }
  return out;
}

std::string DesignFacts::rule(const std::string& domain, const Json& written) { return formula("rule", domain, written); }

std::string DesignFacts::definition(const std::string& domain, const Json& written) { return formula("definition", domain, written); }

std::string DesignFacts::formula(const char* kind, const std::string& domain, const Json& written) {
  std::string in = domain;
  for (const Json& m : SceneFacts::list(written, "modules")) in += (in == domain ? ":module:" : ".") + m.get<std::string>();
  const std::string name = SceneFacts::text(written, "name");
  const std::string id = domain + ":" + kind + ":" + name;
  if (put(id, kind, in, name, written)) value(id, "severity", SceneFacts::text(written, "severity"));
  return id;
}

const drift::core::facts::FactBase& DesignFacts::facts() {
  if (!base_.sealed()) base_.seal();
  return base_;
}

drift::core::rules::FactWords DesignFacts::words() {
  drift::core::rules::FactWords out;
  out.contains = "contains";  // none is written: what an entity is declared in holds it
  out.calls = "@calls";
  out.name = "@name";
  out.flags = "@flags";
  out.expected = "@expected";
  out.location = "@location";
  out.param = "@param.";
  out.arg = "@arg.";
  return out;
}

std::string DesignFacts::named(const std::string& name, const std::string& domain, const std::vector<std::string>& modules, bool tag) const {
  if (name.find(':') != std::string::npos) return holds(name) ? name : "";
  if (tag && holds(domain + ":tag:" + name)) return domain + ":tag:" + name;
  for (std::size_t depth = modules.size() + 1; depth-- > 0;) {
    std::string path;
    for (std::size_t i = 0; i < depth; ++i) path += modules[i] + ".";
    if (holds(domain + ":" + path + name)) return domain + ":" + path + name;
    if (holds(domain + ":module:" + path + name)) return domain + ":module:" + path + name;
  }
  for (const char* kind : {":tag:", ":code:"})
    if (holds(domain + kind + name)) return domain + kind + name;
  const auto top = placed_.find(name);  // a trait written outside every domain
  return top != placed_.end() && top->second.kind == "trait" ? name : "";
}

std::string DesignFacts::said(const std::string& id, const std::string& domain) const {
  const auto at = placed_.find(id);
  if (at == placed_.end()) return id;
  const std::string& kind = at->second.kind;
  if (kind == "tag" || kind == "diagnostic") return at->second.name;
  if (kind == "module") return id.substr(id.find(":module:") + 8);
  return id.compare(0, domain.size() + 1, domain + ":") == 0 ? id.substr(domain.size() + 1) : id;
}

std::string DesignFacts::box(const std::string& id) const {
  const auto at = placed_.find(id);
  if (at == placed_.end()) return "";
  const std::string& kind = at->second.kind;
  if (kind == "entity" || kind == "trait" || kind == "enum") return id;
  if (kind != "attribute" && kind != "ref") return "";
  return id.substr(0, id.size() - at->second.name.size() - 1 - (id.find('@') == std::string::npos ? 0 : id.size() - id.find('@')));
}

std::string DesignFacts::kindSaid(const std::string& id) const {
  const auto at = placed_.find(id);
  if (at == placed_.end()) return "";
  const auto entity = entities_.find(id);
  return entity != entities_.end() && entity->second->value("concept", false) ? "concept" : at->second.kind;
}

drift::core::finding::Location DesignFacts::location(const std::string& id) const {
  const auto at = placed_.find(id);
  return at == placed_.end() ? drift::core::finding::Location{} : at->second.location;
}

std::size_t DesignFacts::order(const std::string& id) const {
  const auto at = placed_.find(id);
  return at == placed_.end() ? placed_.size() : at->second.order;
}

std::string DesignFacts::named(const std::string& domain, const std::string& name) const {
  const std::string own = qualified(domain, name);
  return !entities_.count(own) && !traits_.count(own) && traits_.count(name) ? name : own;
}

std::string DesignFacts::qualified(const std::string& domain, const std::string& name) {
  return domain.empty() || name.empty() || name.find(':') != std::string::npos ? name : domain + ":" + name;
}

}  // namespace dd
}  // namespace drift
