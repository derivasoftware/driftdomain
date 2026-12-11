// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_WRITTENTYPE_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_WRITTENTYPE_HPP

#include <cctype>
#include <string>
#include <utility>

namespace drift {
namespace ds {
namespace model {

/// A type as it is written, as ds's WrittenType: unqualified() drops every word followed by :: (std::set<int> is set<int>)
/// and keeps the rest as written, spaces too; the generated check drops those itself (DS-958).
class WrittenType {
 public:
  explicit WrittenType(std::string text) : text_(std::move(text)) {}
  std::string unqualified() const {
    std::string out;
    std::string word;
    for (std::size_t i = 0; i < text_.size(); ++i) {
      const char c = text_[i];
      if (std::isalnum(static_cast<unsigned char>(c)) != 0 || c == '_') {
        word += c;
        continue;
      }
      if (c == ':' && i + 1 < text_.size() && text_[i + 1] == ':') {
        word.clear();  // a qualifier: dropped with its ::
        ++i;
        continue;
      }
      out += word;
      word.clear();
      out += c;
    }
    return out + word;
  }

 private:
  std::string text_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
