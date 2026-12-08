#ifndef DRIFTDOMAIN_TESTS_PARSEDDD_HPP
#define DRIFTDOMAIN_TESTS_PARSEDDD_HPP

#include <deque>
#include <string>
#include <utility>
#include <vector>

#include "drift/core/parse/Parser.hpp"
#include "drift/dd/DdLanguage.hpp"
#include "drift/dd/SyntaxTree.hpp"

/// .dd texts parsed through driftcore for a test, each kept alive as long as the trees read from it.
class ParsedDd {
 public:
  ParsedDd() : parser_(drift::dd::DdLanguage::language()) {}

  /// The tree of one text, its file named `path`.
  drift::dd::SyntaxTree tree(const std::string& text, const std::string& path = "t.dd") {
    files_.push_back(parser_.parseText(path, text));
    return drift::dd::SyntaxTree(files_.back());
  }
  /// The trees of several (path, text), in that order.
  std::vector<drift::dd::SyntaxTree> trees(const std::vector<std::pair<std::string, std::string>>& texts) {
    std::vector<drift::dd::SyntaxTree> out;
    for (const auto& [path, text] : texts) out.push_back(tree(text, path));
    return out;
  }
  /// The first node of `type` under `node`, in pre-order.
  static TSNode first(TSNode node, const std::string& type) {
    if (drift::dd::SyntaxTree::type(node) == type) return node;
    for (const TSNode child : drift::dd::SyntaxTree::named(node)) {
      const TSNode hit = first(child, type);
      if (!drift::dd::SyntaxTree::absent(hit)) return hit;
    }
    return TSNode{};
  }

 private:
  drift::core::parse::Parser parser_;
  std::deque<drift::core::parse::ParsedFile> files_;
};

#endif  // DRIFTDOMAIN_TESTS_PARSEDDD_HPP
