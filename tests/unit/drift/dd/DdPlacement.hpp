#ifndef DRIFTDOMAIN_TESTS_DDPLACEMENT_HPP
#define DRIFTDOMAIN_TESTS_DDPLACEMENT_HPP

#include <functional>
#include <map>
#include <string>

#include "drift/core/layout/EngineFactory.hpp"
#include "drift/core/layout/Graph.hpp"
#include "drift/core/scene/Placer.hpp"
#include "drift/core/scene/SceneDocument.hpp"
#include "drift/dd/ScenePlacer.hpp"

namespace drift {
namespace dd {
namespace testing {

/// Where dd placed every box before the core alone placed the scene (DS-1348): dd's frames packed by the layout's
/// packing engine, by identity; a frame drawn as nothing, a module's room, is there too and named by no node. The tests
/// hold the core's placement to it, box by box: the acceptance of DS-1333's proposal, kept.
inline std::map<std::string, drift::core::layout::Box> ddBoxes(const ScenePlacer& placer) {
  drift::core::layout::Graph graph;
  graph.root = &placer.frames();
  const drift::core::layout::Placement placed = drift::core::layout::EngineFactory::packing()->place(graph);
  std::map<std::string, drift::core::layout::Box> out;
  std::size_t next = 1;  // the engine numbers the frames in the order the graph is read, the top one 0
  std::function<void(const drift::core::layout::Frame&)> walk = [&](const drift::core::layout::Frame& f) {
    const std::size_t number = next++;
    out[f.id] = number < placed.boxes.size() ? placed.boxes[number] : drift::core::layout::Box{};
    for (const drift::core::layout::Frame& k : f.kids) walk(k);
  };
  for (const drift::core::layout::Frame& k : placer.frames().kids) walk(k);
  return out;
}

/// Each node's box as the core places the scene, every member drawn, by identity.
inline std::map<std::string, drift::core::layout::Box> coreBoxes(const drift::core::scene::SceneDocument& doc) {
  const drift::core::scene::PlacedScene placed = drift::core::scene::Placer(doc, doc.placement).place({});
  std::map<std::string, drift::core::layout::Box> out;
  for (std::size_t i = 0; i < doc.nodes.size(); ++i) out[doc.nodes[i].id] = placed.boxes[i];
  return out;
}

}  // namespace testing
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_TESTS_DDPLACEMENT_HPP
