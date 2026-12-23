#include "drift/dd/SceneBuilder.hpp"

#include <map>

#include "drift/dd/RuleViews.hpp"
#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/SceneLooks.hpp"
#include "drift/dd/ScenePlacer.hpp"
#include "drift/dd/SceneWords.hpp"

namespace drift {
namespace dd {

using drift::core::scene::Link;
using drift::core::scene::SceneDocument;

SceneBuilder::SceneBuilder(const Json& ir, const Json& instances) : ir_(ir), instances_(instances) {}

SceneDocument SceneBuilder::build(const std::vector<Reported>& found, bool run) const {
  SceneDocument doc;
  // the words dd writes, declared to driftcore, which writes each node's role and tags and composes each row's label;
  // a kind's perspective is a tag of its unit, no category keyed by its identity (DS-1335)
  const SceneDocument words = SceneWords::declared(ir_);
  doc.kinds = words.kinds;
  doc.tags = words.tags;
  const SceneDocument placed = ScenePlacer(ir_, instances_).place();
  doc.nodes = placed.nodes;
  doc.placement = placed.placement;  // the core places the scene from the nodes' measures (DS-1347)
  std::set<std::string> drawn;
  for (const auto& n : doc.nodes) drawn.insert(n.id);
  for (const Json& domain : SceneFacts::list(ir_, "domains")) {
    for (const char* list : {"entities", "traits"})
      for (const Json& d : SceneFacts::list(domain, list)) links(SceneFacts::text(domain, "name"), d, drawn, doc.links);
  }
  for (const Json& layer : SceneFacts::list(ir_, "layers"))  // a layer's relation, from its row to the entity it reaches (DS-1345)
    for (const Json& rel : SceneFacts::list(layer, "relations")) {
      const std::string from =
          ScenePlacer::row(SceneFacts::end(rel, "from"), "ref@" + SceneFacts::text(layer, "name"), SceneFacts::text(rel, "name"));
      const std::string to = SceneFacts::end(rel, "to");
      if (drawn.count(from) && drawn.count(to)) doc.links.push_back(Link{from, to, "refs", 1, SceneFacts::reach(rel), {}});
    }
  inherited(doc);
  const bool ran = run || !found.empty();
  doc.view = SceneWords::view(ran);
  RuleViews rules(ir_, ran);
  rules.breach(found, instances_);
  doc.rules = rules.rules();
  // dd's layer first, the metadomain's drawn blocks, generated and checked in (DS-1353); then the domains' style blocks,
  // the design's layer, in the order the files are read and each file's by line: driftcore reads them, resolves them
  // and places the scene by what they say (DS-1336)
  doc.styles = SceneLooks::domain();
  doc.styles.push_back(SceneWords::style());
  for (const Json& block : SceneFacts::list(ir_, "styles"))
    doc.styles.push_back(
        {drift::core::scene::StyleLayer::Design, SceneFacts::text(block, "file"), block.value("line", 1), SceneFacts::text(block, "text")});
  return doc;
}

void SceneBuilder::inherited(SceneDocument& out_doc) {
  std::multimap<std::string, Link> from;
  for (const Link& l : out_doc.links) from.emplace(l.from, l);
  for (const auto& n : out_doc.nodes) {
    if (n.from.empty()) continue;
    const auto [first, last] = from.equal_range(n.from + n.id.substr(n.id.find('#')));  // the row it is where it is declared
    for (auto it = first; it != last; ++it) {
      out_doc.links.push_back(it->second);
      out_doc.links.back().from = n.id;
    }
  }
}

void SceneBuilder::links(const std::string& domain, const Json& declared, const std::set<std::string>& drawn,
                         std::vector<Link>& out) const {
  const std::string unit = ScenePlacer::id(domain, SceneFacts::text(declared, "name"));
  const auto add = [&](const std::string& from, const std::string& to, const std::string& kind, const std::string& multiplicity) {
    if (drawn.count(from) && drawn.count(to)) out.push_back(Link{from, to, kind, 1, multiplicity, {}});
  };
  const std::string base = SceneFacts::text(declared, "parent");
  if (!base.empty()) add(unit, ScenePlacer::id(domain, base), "inherits", "");
  for (const Json& t : SceneFacts::list(declared, "traits")) add(unit, ScenePlacer::id(domain, t.get<std::string>()), "realises", "");
  for (const Json& r : SceneFacts::list(declared, "refs")) {
    const std::string kind = SceneFacts::text(r, "base") == "contains" ? "owns" : "refs";
    for (const std::string& target : SceneFacts::targets(r))
      add(ScenePlacer::row(unit, "ref", SceneFacts::text(r, "name")), ScenePlacer::id(domain, target), kind, SceneFacts::multiplicity(r));
  }
}

}  // namespace dd
}  // namespace drift
