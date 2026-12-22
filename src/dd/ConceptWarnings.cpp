#include "drift/dd/ConceptWarnings.hpp"

#include <algorithm>

#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

std::vector<std::string> ConceptWarnings::of(const Json& document) {
  ConceptWarnings warnings(document);
  for (const Json& domain : SceneFacts::list(document, "domains"))
    for (const Json& e : SceneFacts::list(domain, "entities"))
      if (e.value("concept", false)) warnings.entity(SceneFacts::text(domain, "name"), e);
  return warnings.warnings_;
}

ConceptWarnings::ConceptWarnings(const Json& document) {
  for (const Json& t : SceneFacts::list(document, "traits")) traits_[SceneFacts::text(t, "name")] = &t;
  for (const Json& domain : SceneFacts::list(document, "domains")) {
    const std::string name = SceneFacts::text(domain, "name");
    for (const Json& e : SceneFacts::list(domain, "entities")) entities_[qualified(name, SceneFacts::text(e, "name"))] = &e;
    for (const Json& t : SceneFacts::list(domain, "traits")) traits_[qualified(name, SceneFacts::text(t, "name"))] = &t;
    for (const Json& c : SceneFacts::list(domain, "checks")) check(name, c);
  }
  for (const Json& layer : SceneFacts::list(document, "layers"))  // the attributes a layer adds may bring rules
    for (const Json& extension : SceneFacts::list(layer, "extensions"))
      if (ruled(extension)) checked_.insert(SceneFacts::text(extension, "entity"));
}

void ConceptWarnings::check(const std::string& domain, const Json& written) {
  const Json& bindings = SceneFacts::list(written, "for");
  if (bindings.empty()) ranged(domain, written);
  for (const Json& b : bindings) {
    checked_.insert(qualified(domain, SceneFacts::text(b, "entity")));
    for (const char* over : {"cycles", "groups"})
      if (b.contains(over)) checked_.insert(qualified(domain, SceneFacts::text(b.at(over), "entity")));
  }
}

void ConceptWarnings::ranged(const std::string& domain, const Json& expression) {
  if (expression.is_object() && expression.contains("quant") && expression.contains("entity"))
    checked_.insert(qualified(domain, SceneFacts::text(expression, "entity")));
  if (expression.is_structured())
    for (const Json& inner : expression) ranged(domain, inner);
}

void ConceptWarnings::entity(const std::string& domain, const Json& written) {
  const std::string name = SceneFacts::text(written, "name");
  std::string at;  // a document written by hand may say no place
  if (written.contains("location"))
    at = SceneFacts::text(written.at("location"), "file") + ":" + std::to_string(written.at("location").value("line", 1)) + ": ";
  if (SceneFacts::text(written, "meaning").find_first_not_of(" \t\n") == std::string::npos)
    warnings_.push_back(at + "concept " + name + " has no meaning written: say what it is after its header");
  const std::vector<std::string> line = chain(qualified(domain, name));
  const auto above =
      std::find_if(line.begin() + 1, line.end(), [&](const std::string& a) { return entities_.at(a)->value("concept", false); });
  if (above != line.end()) {
    const bool own = above->compare(0, domain.size() + 1, domain + ":") == 0;
    warnings_.push_back(at + "concept " + name + " inherits from the concept " + (own ? above->substr(domain.size() + 1) : *above) +
                        ": a concept stands by itself");
  }
  if (!reached(line)) warnings_.push_back(at + "concept " + name + " has no check and no rule, its own or inherited");
}

std::vector<std::string> ConceptWarnings::chain(const std::string& qualified) const {
  std::vector<std::string> out;
  for (std::string at = qualified; entities_.count(at) && std::find(out.begin(), out.end(), at) == out.end();) {  // a loop ends
    out.push_back(at);
    at = ConceptWarnings::qualified(at.substr(0, at.find(':')), SceneFacts::text(*entities_.at(at), "parent"));
  }
  return out;
}

bool ConceptWarnings::reached(const std::vector<std::string>& chain) const {
  for (const std::string& name : chain) {
    const Json& e = *entities_.at(name);
    if (checked_.count(name) || ruled(e)) return true;
    for (const Json& t : SceneFacts::list(e, "traits")) {
      const std::string written = t.get<std::string>();
      const std::string own = qualified(name.substr(0, name.find(':')), written);
      const auto found = traits_.count(own) ? traits_.find(own) : traits_.find(written);
      if (checked_.count(own) || (found != traits_.end() && ruled(*found->second))) return true;
    }
  }
  return false;
}

bool ConceptWarnings::ruled(const Json& declared) {
  if (!SceneFacts::list(declared, "rules").empty()) return true;
  for (const char* members : {"attributes", "refs"})
    for (const Json& m : SceneFacts::list(declared, members))
      if (!SceneFacts::list(m, "rules").empty()) return true;
  return false;
}

std::string ConceptWarnings::qualified(const std::string& domain, const std::string& name) {
  return name.find(':') == std::string::npos ? domain + ":" + name : name;
}

}  // namespace dd
}  // namespace drift
