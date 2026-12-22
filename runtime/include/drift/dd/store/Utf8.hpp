#ifndef DRIFTDOMAIN_DD_STORE_UTF8_HPP
#define DRIFTDOMAIN_DD_STORE_UTF8_HPP

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string_view>

namespace drift {
namespace dd {
namespace store {

/// Whether bytes are UTF-8, as the JSON library judges a text it writes: no overlong form, no surrogate, nothing past
/// U+10FFFF (DS-1373).
class Utf8 {
 public:
  static bool valid(std::string_view text) {
    for (std::size_t i = 0; i < text.size();) {
      if (ascii(text, i)) {
        i += sizeof(std::uint64_t);
        continue;
      }
      const std::size_t size = character(text, i);
      if (size == 0) return false;
      i += size;
    }
    return true;
  }

 private:
  // eight characters of one byte each, as most texts are whole
  static bool ascii(std::string_view text, std::size_t at) {
    if (text.size() - at < sizeof(std::uint64_t)) return false;
    std::uint64_t eight = 0;
    std::memcpy(&eight, text.data() + at, sizeof eight);
    return (eight & 0x8080808080808080u) == 0;
  }
  // the bytes of the character at a place, 0 when it is none
  static std::size_t character(std::string_view text, std::size_t at) {
    const auto byte = [&](std::size_t i) { return at + i < text.size() ? static_cast<unsigned char>(text[at + i]) : 0u; };
    const unsigned first = byte(0), second = byte(1);
    const auto follows = [&](std::size_t i) { return (byte(i) & 0xC0u) == 0x80u; };
    if (first < 0x80) return 1;
    if (first >= 0xC2 && first <= 0xDF) return follows(1) ? 2 : 0;
    if (first >= 0xE0 && first <= 0xEF) {
      const bool taken = (first == 0xE0 && second < 0xA0) || (first == 0xED && second > 0x9F);
      return !taken && follows(1) && follows(2) ? 3 : 0;
    }
    if (first >= 0xF0 && first <= 0xF4) {
      const bool taken = (first == 0xF0 && second < 0x90) || (first == 0xF4 && second > 0x8F);
      return !taken && follows(1) && follows(2) && follows(3) ? 4 : 0;
    }
    return 0;
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_UTF8_HPP
