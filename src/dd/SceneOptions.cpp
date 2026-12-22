#include "drift/dd/SceneOptions.hpp"

#include <algorithm>

#include "drift/dd/LoadError.hpp"
#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

SceneOptions::SceneOptions(const std::vector<std::string>& named) {
  static const std::vector<std::string> kValued = {"--instances", "--findings", "-f", "--focus"};
  for (std::size_t i = 0; i < named.size(); ++i) {
    const bool valued = std::find(kValued.begin(), kValued.end(), named[i]) != kValued.end();
    if (valued && i + 1 == named.size()) dangling_ = named[i];  // an option with no value is no domain's path
    if (valued && i + 1 < named.size()) {
      read(named[i], named[i + 1]);
      ++i;
      continue;
    }
    domains_.push_back(named[i]);
  }
  refused_ = refusal();
}

void SceneOptions::read(const std::string& option, const std::string& value) {
  if (option == "--focus") focus_.push_back(value);
  if (option == "-f") format_ = value;
  if (option == "--instances") instances_ = value;
  if (option == "--findings") findings_ = value;
}

std::string SceneOptions::refusal() const {
  if (!dangling_.empty()) return dangling_ + " takes a value";
  if (domains_.empty() || (format_ != "json" && format_ != "html")) return "scene takes a domain, and -f json or html";
  if (!findings_.empty() && instances_.empty()) return "--findings are of the instances: give --instances";
  if (!focus_.empty() && format_ != "html") return "--focus frames a page: give -f html";
  return std::string();
}

const std::string& SceneOptions::refused() const { return refused_; }

const std::vector<std::string>& SceneOptions::domains() const { return domains_; }

const std::string& SceneOptions::instances() const { return instances_; }

const std::string& SceneOptions::findings() const { return findings_; }

bool SceneOptions::page() const { return format_ == "html"; }

drift::core::format::FormatOptions SceneOptions::options(const Json& ir, const drift::core::scene::SceneDocument& scene) const {
  drift::core::format::FormatOptions options;
  const Json& domains = SceneFacts::list(ir, "domains");
  options.title = domains.empty() ? std::string("dd") : SceneFacts::text(domains.at(0), "name");
  for (const std::string& name : focus_) {
    const std::string id = node(name, ir, scene);
    if (id.empty()) throw LoadError("--focus " + name + " names no box of the scene");
    options.focus.push_back(id);
  }
  return options;
}

std::string SceneOptions::node(const std::string& name, const Json& ir, const drift::core::scene::SceneDocument& scene) {
  const auto has = [&](const std::string& id) {
    return std::any_of(scene.nodes.begin(), scene.nodes.end(), [&](const drift::core::scene::Node& n) { return n.id == id; });
  };
  if (has(name)) return name;
  std::vector<std::string> found;
  for (const Json& domain : SceneFacts::list(ir, "domains")) {
    const std::string id = SceneFacts::text(domain, "name") + ":" + name;
    if (has(id)) found.push_back(id);
  }
  if (found.size() > 1)  // a name boxed in two domains is not picked silently (w2:pC's review)
    throw LoadError("--focus " + name + " names a box in more than one domain (" + found.at(0) + ", " + found.at(1) +
                    "): give domain:name");
  return found.empty() ? std::string() : found.at(0);
}

}  // namespace dd
}  // namespace drift
