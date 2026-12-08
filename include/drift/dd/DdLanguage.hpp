#ifndef DRIFTDOMAIN_DD_DDLANGUAGE_HPP
#define DRIFTDOMAIN_DD_DDLANGUAGE_HPP

#include <memory>

#include "drift/core/parse/Language.hpp"

namespace drift {
namespace dd {

/// The metadomain's language as driftcore reads it (DS-598): the .dd grammar (grammar/, the PoC's, unchanged), its
/// files' extension and its grammar's field names, handed to driftcore's parser as driftspec hands its own.
class DdLanguage {
 public:
  /// The one language of .dd files, made once.
  static std::shared_ptr<const drift::core::parse::Language> language();
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DDLANGUAGE_HPP
