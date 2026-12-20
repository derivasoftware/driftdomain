#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/ScenePlacer.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <set>

#include "drift/core/layout/EngineFactory.hpp"
#include "drift/core/layout/Graph.hpp"
#include "drift/core/layout/Placement.hpp"
#include "drift/core/text/Text.hpp"

namespace drift {
namespace dd {

namespace layout = drift::core::layout;
using drift::core::scene::Node;
using drift::core::scene::PlacementProfile;
using drift::core::scene::SceneDocument;

std::string ScenePlacer::id(const std::string& domain, const std::string& name) { return domain + ":" + name; }

std::string ScenePlacer::row(const std::string& unit, const std::string& kind, const std::string& member) {
  return unit + "#" + kind + ":" + member;
}

// the frames below, said as the core's profile: the same measures, so the core places the same boxes (DS-1347)
PlacementProfile ScenePlacer::profile() {
  PlacementProfile p;
  p.unit.head = kHead;
  p.unit.step = kRow;
  p.unit.rowH = kRow;
  p.unit.inset = 0;
  p.unit.pad = kUnitPadBottom;
  p.unit.minW = kUnitMinW;
  p.unit.maxW = kUnitMaxW;
  p.unit.minH = kUnitMinH;
  p.iface = p.unit;  // a domain draws no interface
  p.root = {};
  p.root.gap = 120;
  p.root.factor = 1.6;
  p.package = {};
  p.package.left = p.package.right = p.package.bottom = 60;
  p.package.top = 90 + kLabelRoom;
  p.package.gap = 70;
  p.package.factor = 2.2;  // wider than tall, as a screen is
  p.module = {};
  p.module.left = p.module.right = p.module.bottom = 24;
  p.module.top = 46;
  p.module.gap = 22;
  p.module.factor = 1.5;
  p.module.atLeast = 260;
  p.room = {};
  p.room.top = kLabelRoom;
  p.room.factor = 1;
  p.sortByHeight = false;  // dd gives a module's units tallest first, as it reads them
  p.trees = false;
  p.treesFirst = false;
  p.ports = false;
  p.inheritOrder = false;
  p.roomForModules = true;
  return p;
}

double ScenePlacer::headWidth(const std::string& text) {
  return static_cast<double>(drift::core::text::characters(text)) * kHeadCharWidth + kHeadRoom;
}

double ScenePlacer::rowWidth(const std::string& text) {
  return static_cast<double>(drift::core::text::characters(text)) * kRowCharWidth + kRowRoom;
}

ScenePlacer::ScenePlacer(const Json& ir, const Json& instances) : words_(SceneWords::declared(ir)) {
  root_.arrangement = layout::Frame::Arrangement::Shelves;
  root_.gap = 120;
  root_.factor = 1.6;
  static const std::vector<std::pair<std::string, std::string>> kDeclared = {{"entities", "entity"}, {"traits", "trait"}, {"enums", "enum"}};
  for (const Json& domain : SceneFacts::list(ir, "domains")) {
    const std::string name = SceneFacts::text(domain, "name");
    facts_.emplace(name, SceneFacts(domain, instances));
    for (const auto& [list, stereotype] : kDeclared) {
      for (const Json& d : SceneFacts::list(domain, list.c_str())) {
        const std::string declared = SceneFacts::text(d, "name");
        const std::size_t dot = declared.rfind('.');
        units_[name][dot == std::string::npos ? std::string() : declared.substr(0, dot)].emplace_back(&d, stereotype);
      }
    }
  }
  layers(ir);
  for (const Json& domain : SceneFacts::list(ir, "domains")) root_.kids.push_back(package(domain));
}

// a layer owns no domain: what it brings is drawn on the units of the domains it uses, each row marked with it (DS-1345)
void ScenePlacer::layers(const Json& ir) {
  for (const Json& layer : SceneFacts::list(ir, "layers")) {
    const std::string name = SceneFacts::text(layer, "name");
    for (const Json& rel : SceneFacts::list(layer, "relations")) {
      const std::string from = SceneFacts::end(rel, "from");
      if (!from.empty() && !SceneFacts::end(rel, "to").empty())
        related_[from].emplace_back(name, SceneFacts::text(rel, "name"), SceneFacts::relation(rel, name));
    }
    for (const Json& ext : SceneFacts::list(layer, "extensions")) {
      for (Json a : SceneFacts::list(ext, "attributes")) {
        a["source"] = "layer " + name;
        added_[SceneFacts::text(ext, "entity")].emplace_back(name, SceneFacts::text(a, "name"), SceneFacts::attribute(a));
      }
    }
  }
}

layout::Frame ScenePlacer::package(const Json& domain) {
  const std::string name = SceneFacts::text(domain, "name");
  layout::Frame f = shelves(name, 60, 90 + kLabelRoom, 70);
  f.factor = 2.2;  // wider than tall, as a screen is
  std::set<std::string> tops;
  for (const auto& [path, units] : units_[name]) tops.insert(path.substr(0, path.find('.')));
  node(name, "package", "", name, "domain");
  nodes_[name].measures.head = headWidth(name);  // what it asks for when folded to its head
  for (const std::string& top : tops) {
    if (top.empty()) {
      for (const auto& [declared, stereotype] : units_[name][""]) f.kids.push_back(unit(name, *declared, stereotype, name));
      continue;
    }
    f.kids.push_back(module(name, top, name));
  }
  return f;
}

layout::Frame ScenePlacer::module(const std::string& domain, const std::string& path, const std::string& parent) {
  const std::string mid = id(domain, path);
  layout::Frame f = shelves(mid, 24, 46, 22);
  f.atLeast = 260;
  f.factor = 1.5;
  node(mid, "module", parent, SceneFacts::own(path), "module");
  nodes_[mid].measures.head = headWidth(SceneFacts::own(path));
  std::vector<layout::Frame> units;
  for (const auto& [declared, stereotype] : units_[domain][path]) units.push_back(unit(domain, *declared, stereotype, mid));
  std::stable_sort(units.begin(), units.end(), [](const layout::Frame& a, const layout::Frame& b) { return a.h > b.h; });
  f.kids = std::move(units);
  for (const auto& [under, ignored] : units_[domain]) {
    const bool child = under.size() > path.size() && under.compare(0, path.size() + 1, path + ".") == 0 &&
                       under.find('.', path.size() + 1) == std::string::npos;
    if (child) f.kids.push_back(room(module(domain, under, mid)));
  }
  return f;
}

std::string ScenePlacer::far(const std::string& domain, const Json& declared) const {
  const auto module = [](const std::string& name) { return name.substr(0, name.rfind('.') == std::string::npos ? 0 : name.rfind('.')); };
  const std::string own = module(SceneFacts::text(declared, "name"));
  std::vector<std::string> bases;
  const std::string parent = SceneFacts::text(declared, "parent");
  if (!parent.empty()) bases.push_back(parent);
  for (const Json& t : SceneFacts::list(declared, "traits")) bases.push_back(t.get<std::string>());
  std::string written;
  for (const std::string& base : bases)
    if (module(base) != own) written += (written.empty() ? " ◁ " : ", ") + facts_.at(domain).unit(base);
  return written;
}

layout::Frame ScenePlacer::unit(const std::string& domain, const Json& declared, const std::string& stereotype,
                                const std::string& parent) {
  const std::string name = SceneFacts::text(declared, "name");
  const std::string uid = id(domain, name);
  struct Row {
    std::string id, name, stereotype;
    ScenePart part;
    std::string label;
  };
  std::vector<Row> rows;  // by its order
  for (const Json& a : SceneFacts::list(declared, "attributes")) {
    const std::string member = SceneFacts::text(a, "name");
    rows.push_back({row(uid, "attr", member), member, "attribute", SceneFacts::attribute(a), ""});
  }
  using Layered = std::map<std::string, std::vector<std::tuple<std::string, std::string, ScenePart>>>;
  const auto layered = [&](const Layered& from, const char* kind, const char* stereo) {
    const auto it = from.find(uid);
    if (it == from.end()) return;
    for (const auto& [layer, member, part] : it->second) rows.push_back({row(uid, std::string(kind) + "@" + layer, member), member, stereo, part, ""});
  };
  layered(added_, "attr", "attribute");
  for (const Json& r : SceneFacts::list(declared, "refs")) {
    const std::string member = SceneFacts::text(r, "name");
    rows.push_back({row(uid, "ref", member), member, "ref", SceneFacts::ref(r), ""});
  }
  layered(related_, "ref", "ref");
  for (const auto& [first, line] : SceneFacts::values(declared))  // several to a row, so an enum is no column
    rows.push_back({row(uid, "value", first), line, "value", ScenePart{drift::core::scene::Member{line, std::nullopt, "", "", "", ""}, {}}, ""});
  for (Row& r : rows) {  // driftcore composes each row's label from its parts, with dd's notation (DS-1335)
    Node n;
    n.kind = "row";
    n.stereotype = r.stereotype;
    n.member = r.part.member;
    n.tags = r.part.tags;
    r.label = words_.label(n);
  }
  const std::string label = facts_.at(domain).unit(name);
  // as wide as the viewer writes them when the box is read (zoom 1): the head in its font after the kind's badge and
  // before the marker, each row in its own after its bullet; measured on the viewer's mono font, 0.602 of its size
  const double head = headWidth(label);
  const double bases = static_cast<double>(drift::core::text::characters(far(domain, declared))) * kFarScale * kHeadCharWidth;
  const double asked = std::max(head, std::min(head + bases, kFarMaxW));
  double wide = asked;
  for (const Row& r : rows) wide = std::max(wide, rowWidth(r.label));
  layout::Frame f;
  f.id = uid;
  f.w = std::max(kUnitMinW, std::min(kUnitMaxW, wide));
  f.h = std::max(kUnitMinH, kHead + static_cast<double>(rows.size()) * kRow + kUnitPadBottom);
  node(uid, "unit", parent, label, stereotype);
  nodes_[uid].measures.head = asked;
  const std::string perspective = facts_.at(domain).perspective(name);  // a kind's perspective, a tag of its unit (DS-1335)
  if (!perspective.empty()) nodes_[uid].tags.push_back({"perspective", perspective});
  for (std::size_t i = 0; i < rows.size(); ++i) {
    layout::Frame r;
    r.id = rows[i].id;
    r.w = f.w;
    r.h = kRow;
    f.kids.push_back(r);
    f.at.push_back({0, kHead + static_cast<double>(i) * kRow});
    node(rows[i].id, "row", uid, rows[i].label, rows[i].stereotype);
    nodes_[rows[i].id].member = rows[i].part.member;
    nodes_[rows[i].id].tags = rows[i].part.tags;
    nodes_[rows[i].id].measures.text = rowWidth(rows[i].label);
    nodes_[rows[i].id].measures.name = rowWidth(rows[i].name);
  }
  return f;
}

// a frame drawn as nothing, with room above the module it holds: where the viewer writes a module's name when its head
// is too short on screen, so that the name lands on no box
layout::Frame ScenePlacer::room(layout::Frame module) {
  layout::Frame f = shelves(module.id + "#room", 0, kLabelRoom, 0);
  f.factor = 1;
  f.kids.push_back(std::move(module));
  return f;
}

layout::Frame ScenePlacer::shelves(const std::string& id, double pad, double head, double gap) {
  layout::Frame f;
  f.id = id;
  f.arrangement = layout::Frame::Arrangement::Shelves;
  f.gap = gap;
  f.factor = 1.6;
  f.left = pad;
  f.top = head;
  f.right = pad;
  f.bottom = pad;
  return f;
}

void ScenePlacer::node(const std::string& id, const std::string& kind, const std::string& parent, const std::string& label,
                       const std::string& stereotype) {
  Node n;
  n.id = id;
  n.kind = kind;
  n.parent = parent;
  n.label = label;
  n.stereotype = stereotype;
  n.visibility = "+";
  n.lean = true;
  nodes_[id] = n;
}

// nodes in drawing order, parents first, which is the order the packing engine numbers the frames in (the root 0), and
// so each node's children in dd's reading order: a module's units tallest first, then its nested modules
SceneDocument ScenePlacer::place() const {
  layout::Graph graph;
  graph.root = &root_;
  const layout::Placement placed = layout::EngineFactory::packing()->place(graph);
  SceneDocument doc;
  std::size_t next = 1;
  std::function<void(const layout::Frame&)> walk = [&](const layout::Frame& f) {
    const std::size_t number = next++;
    const auto it = nodes_.find(f.id);
    if (it != nodes_.end()) {  // a module's room is drawn as nothing
      Node n = it->second;
      n.full = number < placed.boxes.size() ? placed.boxes[number] : layout::Box{};
      n.leanBox = n.full;
      doc.nodes.push_back(n);
    }
    for (const layout::Frame& k : f.kids) walk(k);
  };
  for (const layout::Frame& k : root_.kids) walk(k);
  double x0 = 0, y0 = 0, x1 = 0, y1 = 0;
  for (std::size_t i = 0; i < doc.nodes.size(); ++i) {
    const layout::Box& b = doc.nodes[i].full;
    x0 = i == 0 ? b.x : std::min(x0, b.x), y0 = i == 0 ? b.y : std::min(y0, b.y);
    x1 = i == 0 ? b.x + b.w : std::max(x1, b.x + b.w), y1 = i == 0 ? b.y + b.h : std::max(y1, b.y + b.h);
  }
  doc.world = {x0, y0, x1 - x0, y1 - y0};
  doc.leanWorld = doc.world;
  doc.placement = profile();
  return doc;
}

}  // namespace dd
}  // namespace drift
