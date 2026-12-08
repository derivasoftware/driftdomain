#include "drift/dd/Relation.hpp"

namespace drift {
namespace dd {

void Relation::add(int from, int to) {
  pairs_.emplace_back(from, to);
  forward_[from].push_back(to);
  backward_[to].push_back(from);
}

const std::vector<int>* Relation::forward(int from) const {
  const auto found = forward_.find(from);
  return found == forward_.end() ? nullptr : &found->second;
}

const std::vector<int>* Relation::backward(int to) const {
  const auto found = backward_.find(to);
  return found == backward_.end() ? nullptr : &found->second;
}

}  // namespace dd
}  // namespace drift
