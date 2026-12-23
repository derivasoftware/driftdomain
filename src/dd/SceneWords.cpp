#include "drift/dd/SceneWords.hpp"

#include <functional>
#include <set>
#include <string>

#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

using drift::core::scene::Role;
using drift::core::scene::SceneKind;
using drift::core::scene::SceneTag;
using drift::core::scene::TagFilter;

std::vector<SceneKind> SceneWords::kinds() {
  return {{"domain", Role::Container, "", ""},
          {"module", Role::Container, "", ""},
          {"entity", Role::Type, "", ""},
          {"trait", Role::Contract, "", ""},
          {"enum", Role::Value, "", ""},
          {"attribute", Role::Member, "", "{name}: {type}{mult}{ = default}"},
          {"ref", Role::Member, "", "{name} -> {type} [{mult}]{ : detail}"},
          {"value", Role::Member, "", "{name}"}};
}

const std::set<std::string>& SceneWords::reserved() {
  static const std::set<std::string> words = {"syntax", "derived", "layer", "perspective", "concept"};
  return words;
}

std::vector<SceneTag> SceneWords::tags(const Json& ir) {
  std::set<std::string> words = {"syntax", "derived", "layer"};
  std::function<void(const Json&)> walk = [&](const Json& j) {  // every attribute's source, wherever the IR holds it
    if (j.is_object()) {
      const auto source = j.find("source");
      if (source != j.end() && source->is_string())
        for (const auto& t : SceneFacts::tagsOf(source->get<std::string>())) words.insert(t.name);
      for (const auto& [key, value] : j.items()) walk(value);
    } else if (j.is_array()) {
      for (const Json& v : j) walk(v);
    }
  };
  walk(ir);
  std::vector<SceneTag> out;
  for (const std::string& w : words) out.push_back({w, true});
  out.push_back({"perspective", false});  // a kind's: static, dynamic, logic, view or another root
  // an entity's mark and its domain's groups, for the styles (DS-1376); those some entity has, for the reader to filter
  // by (DS-1377)
  bool marked = false;
  std::set<std::string> used, groups;
  for (const Json& domain : SceneFacts::list(ir, "domains"))
    for (const Json& entity : SceneFacts::list(domain, "entities")) {
      marked = marked || entity.value("concept", false);
      for (const Json& tag : SceneFacts::list(entity, "tags")) used.insert(tag.get<std::string>());
    }
  out.push_back({"concept", false, marked ? TagFilter::Mark : TagFilter::None, "concepts"});
  for (const Json& domain : SceneFacts::list(ir, "domains"))
    for (const Json& tag : SceneFacts::list(domain, "tags")) {
      const std::string name = SceneFacts::text(tag, "name");
      if (!groups.insert(name).second) continue;  // two domains may name a group alike: one word
      out.push_back({name, false, used.count(name) ? TagFilter::Group : TagFilter::None, SceneFacts::text(tag, "meaning")});
    }
  return out;
}

drift::core::scene::SceneDocument SceneWords::declared(const Json& ir) {
  drift::core::scene::SceneDocument d;
  d.kinds = kinds();
  d.tags = tags(ir);
  return d;
}

}  // namespace dd
}  // namespace drift
