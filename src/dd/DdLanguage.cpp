#include "drift/dd/DdLanguage.hpp"

#include <cstdint>

extern "C" const TSLanguage* tree_sitter_dd(void);

namespace drift {
namespace dd {

std::shared_ptr<const drift::core::parse::Language> DdLanguage::language() {
  static const std::shared_ptr<const drift::core::parse::Language> kLanguage = [] {
    auto made = std::make_shared<drift::core::parse::Language>();
    made->grammar = tree_sitter_dd();
    made->extension = ".dd";
    // the grammar's fields in the order of its own ids: a .dd reader names a field by its text, so no enum restates them
    const std::uint32_t count = ts_language_field_count(made->grammar);
    for (std::uint32_t id = 1; id <= count; ++id) made->fields.emplace_back(ts_language_field_name_for_id(made->grammar, static_cast<TSFieldId>(id)));
    made->places = {{"domain", "in a domain"},   {"module", "in a module"}, {"entity", "in an entity"},
                    {"trait", "in a trait"},     {"check", "in a check"},   {"layer", "in a layer"},
                    {"instance", "in an instance"}, {"source_file", "at the top of the file"}};
    made->elsewhere = "at the top of the file";
    return std::shared_ptr<const drift::core::parse::Language>(made);
  }();
  return kLanguage;
}

}  // namespace dd
}  // namespace drift
