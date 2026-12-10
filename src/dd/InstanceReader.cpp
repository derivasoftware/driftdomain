#include "drift/dd/InstanceReader.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>

#include "drift/core/parse/Parser.hpp"
#include "drift/dd/DdLanguage.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/store/QualifiedRoot.hpp"
#include "drift/dd/ReadError.hpp"

namespace drift {
namespace dd {

namespace fs = std::filesystem;

Json InstanceReader::document(const std::string& path, const std::string& domain) {
  const std::vector<std::pair<std::string, std::string>> named = files(path);  // (the file, as the document names it)
  std::vector<std::pair<std::string, std::string>> texts;
  for (const auto& file : named) {
    std::ifstream in(file.first, std::ios::binary);
    if (!in) throw ReadError(file.first + ": cannot be read");
    std::ostringstream text;
    text << in.rdbuf();
    texts.emplace_back(file.first, text.str());
  }
  drift::core::parse::Parser parser(DdLanguage::language());
  const std::vector<drift::core::parse::ParsedFile> parsed = parser.parseAll(texts);
  Json instances = Json::array();
  for (std::size_t i = 0; i < parsed.size(); ++i) {
    if (parsed[i].hasEncodingError)
      throw ReadError(parsed[i].path + ":" + std::to_string(parsed[i].errorLine) + ":" + std::to_string(parsed[i].errorColumn) +
                      ": not UTF-8");
    const SyntaxTree tree(parsed[i]);
    if (ts_node_has_error(tree.root())) throw ReadError(tree.place(SyntaxTree::firstError(tree.root())) + ": syntax error");
    read(tree, named[i].second, domain, instances);
  }
  const std::string workspace = fs::path(path).lexically_normal().filename().empty()
                                    ? fs::path(path).lexically_normal().parent_path().filename().string()
                                    : fs::path(path).lexically_normal().filename().string();
  return Json::object({{"ir", "dd-ir/0"}, {"workspace", workspace}, {"instances", instances}});
}

// a file by its name; a folder's .dd files, walked as the PoC walks them: by folder, then by name, every folder (a hidden
// one too) and no file whose own name starts with a dot
std::vector<std::pair<std::string, std::string>> InstanceReader::files(const std::string& path) {
  if (!fs::is_directory(path)) return {{path, fs::path(path).filename().string()}};
  std::vector<std::pair<std::string, std::string>> found;  // (its folder, its name)
  for (const auto& entry : fs::recursive_directory_iterator(path)) {
    const std::string name = entry.path().filename().string();
    if (entry.is_regular_file() && entry.path().extension() == ".dd" && name.front() != '.')
      found.emplace_back(entry.path().parent_path().generic_string(), name);
  }
  std::sort(found.begin(), found.end());
  std::vector<std::pair<std::string, std::string>> out;
  for (const auto& f : found) {
    const fs::path full = fs::path(f.first) / f.second;
    out.emplace_back(full.generic_string(), full.lexically_relative(path).generic_string());
  }
  return out;
}

void InstanceReader::read(const SyntaxTree& tree, const std::string& relative, const std::string& domain, Json& out) {
  for (const TSNode node : SyntaxTree::named(tree.root(), {"instance"})) {
    std::string kind = tree.text(SyntaxTree::field(node, "kind"));
    if (kind.find(':') == std::string::npos) {
      if (domain.empty())
        throw LoadError(tree.place(node) + ": the kind " + kind + " is bare and several domains are loaded: write it domain:" + kind);
      kind = domain + ":" + kind;
    }
    Json attributes = Json::object();
    Json refs = Json::object();
    for (const TSNode f : SyntaxTree::named(node, {"field"}))
      attributes[tree.key(SyntaxTree::field(f, "key"))] = value(tree, SyntaxTree::field(f, "value"));
    for (const TSNode link : SyntaxTree::named(node, {"link"})) {
      Json& targets = refs[tree.text(SyntaxTree::field(link, "relation"))];
      if (targets.is_null()) targets = Json::array();
      for (const TSNode t : SyntaxTree::fields(link, "target")) targets.push_back(tree.text(t));
    }
    const int line = static_cast<int>(ts_node_start_point(node).row) + 1;
    out.push_back(Json::object({{"kind", kind},
                                {"name", name(tree, node, kind)},
                                {"attributes", attributes},
                                {"refs", refs},
                                {"location", Json::object({{"file", relative}, {"line", line}})}}));
  }
}

// its name as the document writes it: one written with its domain (driftspec:alpha:REQ-00001-1, DS-957) has it taken
// off when it is its kind's, and is refused when it is another; the domain always comes first, so alpha:REQ-00001-1 is
// of the domain alpha
std::string InstanceReader::name(const SyntaxTree& tree, TSNode node, const std::string& kind) {
  const std::string written = tree.text(SyntaxTree::field(node, "name"));
  const std::string root = store::QualifiedRoot::of(written);
  if (root.empty()) return written;
  const std::string own = store::QualifiedRoot::of(kind);
  if (root != own)
    throw LoadError(tree.place(node) + ": " + written + " is written in the domain " + root + ", and its kind " + kind + " is of " +
                    own + ": write another spec's id with its domain first, " + own + ":" + written);
  return written.substr(root.size() + 1);
}

// a literal, or a list of them
Json InstanceReader::value(const SyntaxTree& tree, TSNode node) {
  if (SyntaxTree::type(node) != "list") return tree.literal(node);
  Json out = Json::array();
  for (const TSNode child : SyntaxTree::kids(node)) out.push_back(tree.literal(child));
  return out;
}

}  // namespace dd
}  // namespace drift
