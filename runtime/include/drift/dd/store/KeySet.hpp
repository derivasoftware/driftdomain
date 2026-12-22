#ifndef DRIFTDOMAIN_DD_STORE_KEYSET_HPP
#define DRIFTDOMAIN_DD_STORE_KEYSET_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <vector>

namespace drift {
namespace dd {
namespace store {

/// A set of an instance's keys, each a member name's number in its store's key table (Store::key), fixed when the store
/// is generated (DS-1133): a bit per name, the first 256 held in place, any further ones in words it allocates. A
/// negative number is no name the store declares, and no set holds it.
class KeySet {
 public:
  KeySet() = default;
  KeySet(std::initializer_list<int> keys) {
    for (const int k : keys) insert(k);
  }

  void insert(int key) {
    if (key < 0) return;
    const auto at = static_cast<std::size_t>(key);
    if (at < kInPlace * 64) {
      inPlace_[at / 64] |= bit(at);
      return;
    }
    const std::size_t word = at / 64 - kInPlace;
    if (more_.size() <= word) more_.resize(word + 1, 0);
    more_[word] |= bit(at);
  }

  void erase(int key) {
    if (!count(key)) return;
    const auto at = static_cast<std::size_t>(key);
    (at < kInPlace * 64 ? inPlace_[at / 64] : more_[at / 64 - kInPlace]) &= ~bit(at);
  }

  /// 1 when the set holds the key, else 0, as std::set::count gives it.
  std::size_t count(int key) const {
    if (key < 0) return 0;
    const auto at = static_cast<std::size_t>(key);
    if (at < kInPlace * 64) return (inPlace_[at / 64] & bit(at)) ? 1 : 0;
    const std::size_t word = at / 64 - kInPlace;
    return word < more_.size() && (more_[word] & bit(at)) ? 1 : 0;
  }

  /// Each key it holds given to `work`, the lowest first.
  template <class Work>
  void each(Work work) const {
    for (std::size_t i = 0; i < kInPlace + more_.size(); ++i) {
      const std::uint64_t held = i < kInPlace ? inPlace_[i] : more_[i - kInPlace];
      for (std::size_t at = 0; held >> at; ++at) {
        if (held & bit(at)) work(static_cast<int>(i * 64 + at));
        if (at == 63) break;
      }
    }
  }

 private:
  static constexpr std::size_t kInPlace = 4;
  static std::uint64_t bit(std::size_t at) { return std::uint64_t{1} << (at % 64); }

  std::array<std::uint64_t, kInPlace> inPlace_{};
  std::vector<std::uint64_t> more_;
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_KEYSET_HPP
