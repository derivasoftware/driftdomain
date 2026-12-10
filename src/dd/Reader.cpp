#include "drift/dd/Reader.hpp"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <utility>

#include "drift/core/parse/Parser.hpp"
#include "drift/dd/DdLanguage.hpp"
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

Json Reader::document(const std::vector<std::string>& paths) {
  std::vector<std::pair<std::string, std::string>> texts;
  for (const std::string& path : paths) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw ReadError(path + ": cannot be read");
    std::ostringstream text;
    text << in.rdbuf();
    texts.emplace_back(path, text.str());
  }
  return documentOf(texts);
}

Json Reader::documentOf(const std::vector<std::pair<std::string, std::string>>& texts) {
  drift::core::parse::Parser parser(DdLanguage::language());
  const std::vector<drift::core::parse::ParsedFile> parsed = parser.parseAll(texts);
  std::vector<SyntaxTree> trees;
  for (const drift::core::parse::ParsedFile& file : parsed) {
    if (file.hasEncodingError)
      throw ReadError(file.path + ":" + std::to_string(file.errorLine) + ":" + std::to_string(file.errorColumn) + ": not UTF-8");
    trees.emplace_back(file);
    if (ts_node_has_error(trees.back().root()))
      throw ReadError(trees.back().place(SyntaxTree::firstError(trees.back().root())) + ": syntax error");
  }
  return DocumentReader(trees).document();
}

std::string Reader::written(const Json& document) { return document.dump(2, ' ', false) + "\n"; }

}  // namespace dd
}  // namespace drift
