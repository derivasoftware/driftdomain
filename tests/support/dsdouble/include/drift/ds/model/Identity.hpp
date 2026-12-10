// A double of ds's model (see Kind.hpp).
#ifndef DRIFTDOMAIN_DSDOUBLE_MODEL_IDENTITY_HPP
#define DRIFTDOMAIN_DSDOUBLE_MODEL_IDENTITY_HPP

#include <string>
#include <utility>

namespace drift {
namespace ds {
namespace model {

/// An entity's identity, as ds's Identity reads it: here only diagramName, what a message names a diagram or a step by
/// (its id without diagram:, DS-1031).
class Identity {
 public:
  explicit Identity(std::string text) : text_(std::move(text)) {}
  std::string diagramName() const { return text_.rfind(kDiagram, 0) == 0 ? text_.substr(kDiagram.size()) : text_; }

 private:
  static inline const std::string kDiagram = "diagram:";
  std::string text_;
};

}  // namespace model
}  // namespace ds
}  // namespace drift

#endif
