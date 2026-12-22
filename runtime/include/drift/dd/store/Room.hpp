#ifndef DRIFTDOMAIN_DD_STORE_ROOM_HPP
#define DRIFTDOMAIN_DD_STORE_ROOM_HPP

#include <algorithm>
#include <cstddef>
#include <memory>
#include <utility>
#include <vector>

#include "drift/dd/store/Datum.hpp"

namespace drift {
namespace dd {
namespace store {

/// Where the members of the values a call gives or takes are written (DS-1373): places in a row that do not move while
/// more are taken, used again once emptied. A copy starts empty.
class Room {
 public:
  Room() = default;
  Room(const Room&) {}

  Datum* take(std::size_t count) {
    if (blocks_.empty() || used_ + count > blocks_.back().second) {
      const std::size_t size = std::max(count, blocks_.empty() ? kFirst : 2 * blocks_.back().second);
      blocks_.emplace_back(std::make_unique<Datum[]>(size), size);
      used_ = 0;
    }
    Datum* out = blocks_.back().first.get() + used_;
    used_ += count;
    return out;
  }
  /// Every place free again; of the blocks, the first alone is kept.
  void clear() {
    if (blocks_.size() > 1) blocks_.resize(1);
    used_ = 0;
  }

 private:
  static constexpr std::size_t kFirst = 64;

  std::vector<std::pair<std::unique_ptr<Datum[]>, std::size_t>> blocks_;  // each block and its size
  std::size_t used_ = 0;
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_ROOM_HPP
