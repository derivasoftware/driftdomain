#ifndef DRIFTDOMAIN_DD_RELATION_HPP
#define DRIFTDOMAIN_DD_RELATION_HPP

#include <unordered_map>
#include <utility>
#include <vector>

namespace drift {
namespace dd {

/// One ref's relation table: its (from, to) instance pairs, indexed both ways.
class Relation {
 public:
  void add(int from, int to);
  const std::vector<std::pair<int, int>>& pairs() const { return pairs_; }
  /// What `from` reaches; nullptr when it reaches nothing.
  const std::vector<int>* forward(int from) const;
  /// What reaches `to`; nullptr when nothing does.
  const std::vector<int>* backward(int to) const;

 private:
  std::vector<std::pair<int, int>> pairs_;
  std::unordered_map<int, std::vector<int>> forward_;
  std::unordered_map<int, std::vector<int>> backward_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_RELATION_HPP
