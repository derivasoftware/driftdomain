#include "drift/dd/Reader.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

#include "drift/core/parse/Parser.hpp"
#include "drift/dd/DdLanguage.hpp"
#include "drift/dd/DesignInstances.hpp"
#include "drift/dd/DesignRules.hpp"
#include "drift/dd/DocumentReader.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

std::vector<std::string> Reader::files(const std::vector<std::string>& named) {
  std::vector<std::string> out;
  for (const std::string& path : named) {
    if (!std::filesystem::is_directory(path)) {
      out.push_back(path);
      continue;
    }
    std::vector<std::string> found;
    for (const auto& entry : std::filesystem::recursive_directory_iterator(path))
      if (entry.is_regular_file() && entry.path().extension() == ".dd") found.push_back(entry.path().generic_string());
    std::sort(found.begin(), found.end());
    out.insert(out.end(), found.begin(), found.end());
  }
  return out;
}

std::vector<std::pair<std::string, std::string>> Reader::texts(const std::vector<std::string>& paths) {
  std::vector<std::pair<std::string, std::string>> texts;
  for (const std::string& path : paths) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw ReadError(path + ": cannot be read");
    std::ostringstream text;
    text << in.rdbuf();
    texts.emplace_back(path, text.str());
  }
  return texts;
}

Json Reader::document(const std::vector<std::string>& paths, bool clauses) { return documentOf(texts(paths), clauses); }

Json Reader::instancesOf(const std::vector<std::string>& paths, const Json& language) {
  return parsed(texts(paths), false, [&](const std::vector<SyntaxTree>& trees) {
    DesignRules::warned(DocumentReader(trees).document());  // what dd read refuses is refused the same
    return DesignInstances(trees, language).document();
  });
}

Json Reader::documentOf(const std::vector<std::pair<std::string, std::string>>& texts, bool clauses) {
  return parsed(texts, clauses, [](const std::vector<SyntaxTree>& trees) { return DocumentReader(trees).document(); });
}

Json Reader::parsed(const std::vector<std::pair<std::string, std::string>>& texts, bool clauses,
                    const std::function<Json(const std::vector<SyntaxTree>&)>& read) {
  drift::core::parse::Parser parser(DdLanguage::language());
  const std::vector<drift::core::parse::ParsedFile> parsed = parser.parseAll(texts);
  const std::vector<std::string> named = sources(texts);
  std::vector<SyntaxTree> trees;
  for (const drift::core::parse::ParsedFile& file : parsed) {
    if (file.hasEncodingError)
      throw ReadError(file.path + ":" + std::to_string(file.errorLine) + ":" + std::to_string(file.errorColumn) + ": not UTF-8");
    trees.emplace_back(file);
    trees.back().source(named[trees.size() - 1]);
    trees.back().clauses(clauses);
    if (ts_node_has_error(trees.back().root()))
      throw ReadError(trees.back().syntaxError());
  }
  return read(trees);
}

// each file under the deepest folder holding them all, so a document names its files the same wherever the folder is
// read from: a folder's files by their path inside it, a file read alone by its name (DS-1328)
std::vector<std::string> Reader::sources(const std::vector<std::pair<std::string, std::string>>& texts) {
  std::vector<std::filesystem::path> folders;
  for (const auto& text : texts) folders.push_back(std::filesystem::path(text.first).lexically_normal().parent_path());
  std::filesystem::path common = folders.empty() ? std::filesystem::path() : folders.front();
  for (const std::filesystem::path& folder : folders) {
    std::filesystem::path shared;
    auto a = common.begin();
    for (auto b = folder.begin(); a != common.end() && b != folder.end() && *a == *b; ++a, ++b) shared /= *a;
    common = shared;
  }
  std::vector<std::string> out;
  for (const auto& text : texts)
    out.push_back(std::filesystem::path(text.first).lexically_normal().lexically_relative(common).generic_string());
  return out;
}

std::string Reader::written(const Json& document) { return document.dump(2, ' ', false) + "\n"; }

}  // namespace dd
}  // namespace drift
