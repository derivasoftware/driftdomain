#ifndef DRIFTDOMAIN_DD_STORE_DOCUMENTSHAPE_HPP
#define DRIFTDOMAIN_DD_STORE_DOCUMENTSHAPE_HPP

#include <string>

#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/Refusal.hpp"

namespace drift {
namespace dd {
namespace store {

/// Whether a JSON value is a dd-ir/0 instance document, judged as the engine's InstanceLoader judges it and refused in
/// its words, before a store takes any of it (DS-1363). An instance of an abstract kind is the store's to refuse.
class DocumentShape {
 public:
  static void hold(const Ojson& document) {
    if (!document.is_object() || !document.contains("ir") || document.at("ir") != "dd-ir/0") refuse("not a dd-ir/0 instance document");
    if (!document.contains("instances") || !document.at("instances").is_array()) refuse("instances: not an array");
    for (const Ojson& in : document.at("instances")) instance(in);
  }

 private:
  [[noreturn]] static void refuse(const std::string& why) { throw Refusal(Status::Document, why); }

  static bool text(const Ojson& in, const char* key) { return in.contains(key) && in.at(key).is_string(); }

  static void instance(const Ojson& in) {
    if (!in.is_object() || !text(in, "kind") || !text(in, "name")) refuse("an instance lacks kind or name");
    const std::string who = "instance " + in.at("name").get<std::string>() + ": ";
    if ((in.contains("attributes") && !in.at("attributes").is_object()) || (in.contains("refs") && !in.at("refs").is_object()) ||
        (in.contains("history") && !in.at("history").is_array()))
      refuse(who + "attributes, refs or history of the wrong shape");
    if (in.contains("refs"))
      for (const auto& ref : in.at("refs").items()) {
        if (!ref.value().is_array()) refuse(who + "ref " + ref.key() + " is not a list");
        for (const Ojson& target : ref.value())
          if (!target.is_string()) refuse(who + "ref " + ref.key() + " names a non-string");
      }
    if (in.contains("ref_locations") && !places(in.at("ref_locations")))
      refuse(who + "ref_locations is not {ref: {target: {file, line}}}");
    if (in.contains("location") && !located(in.at("location"))) refuse(who + "bad location");
  }

  static bool places(const Ojson& by) {
    if (!by.is_object()) return false;
    for (const auto& ref : by.items()) {
      if (!ref.value().is_object()) return false;
      for (const auto& target : ref.value().items())
        if (!located(target.value())) return false;
    }
    return true;
  }

  static bool located(const Ojson& l) {
    return l.is_object() && text(l, "file") && l.contains("line") && l.at("line").is_number_integer();
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_DOCUMENTSHAPE_HPP
