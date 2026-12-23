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

drift::core::scene::SceneView SceneWords::view(bool run) {
  using drift::core::scene::Draws;
  using drift::core::scene::ListOf;
  drift::core::scene::SceneView v;
  v.tool = "dd";
  v.perspectives = {{"structure", "structure", "what there is: the entities, what they hold and what they refer to"},
                    {"logic", "logic", "what is checked: the diagnostics of the data and the rules of the design", Draws::Rules, "diagnostics"}};
  v.buttons = {{"diagnostics", "diagnostics", "what is looked for in the data", Draws::Rules, "diagnostics"},
               {"rules", "rules", "what the design keeps", Draws::Rules, "rules"}};
  const std::string data = "They speak of the data";
  v.panels = {{"diagnostics", "diagnostics", "hue-2", ListOf::Rules, {"diagnostic"},
               run ? data + "." : data + ". None was run: it takes instances beside the domain and the domain's wheel."},
              {"rules", "rules", "hue-6", ListOf::Rules, {"rule"}, "They speak of the design.", "driftdomain:"},
              {"findings", "findings", "warn", ListOf::Findings},
              {"conversation", "conversation", "agent", ListOf::Conversation}};
  v.card = {{"contents", "contents", "hue-1", ListOf::Contents}, {"relations", "relations", "r-agg", ListOf::Relations}, v.panels[0], v.panels[1]};
  for (std::size_t i : {2u, 3u}) v.card[i].lines = true;
  v.card[2].note = v.card[3].note = "";
  v.counts = {{"entities", "ENTITIES", "hue-1", ListOf::Contents},
              {"diagnostics", "DIAGNOSTICS", "hue-2", ListOf::Rules, {"diagnostic"}, "", "", "diagnostics"},
              {"rules", "RULES", "hue-6", ListOf::Rules, {"rule"}, "", "driftdomain:", "rules"}};
  v.large = 3;
  v.words = {{"box", "entity"},          {"boxes", "entities"},  {"diagnostics chip", "DIAG"}, {"package", "domain"}, {"row", "attribute"},
             {"rows", "attributes"},     {"rules chip", "RULE"}, {"rules folded", "of dd's own, which every domain keeps"}};
  return v;
}

drift::core::scene::StyleSource SceneWords::style() {
  return {drift::core::scene::StyleLayer::Tool, "", 1, "kind domain: letter D, chip DOM\n"};
}

drift::core::scene::SceneDocument SceneWords::declared(const Json& ir) {
  drift::core::scene::SceneDocument d;
  d.kinds = kinds();
  d.tags = tags(ir);
  return d;
}

}  // namespace dd
}  // namespace drift
