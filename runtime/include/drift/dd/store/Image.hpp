#ifndef DRIFTDOMAIN_DD_STORE_IMAGE_HPP
#define DRIFTDOMAIN_DD_STORE_IMAGE_HPP

#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "drift/dd/store/Field.hpp"
#include "drift/dd/store/Instance.hpp"
#include "drift/dd/store/Ojson.hpp"

namespace drift {
namespace dd {
namespace store {

/// A generated store written as one text, and read back into an empty one (DS-1373): each instance at its id as a document
/// writes it, a deleted one as null, and beside them what a store knows of an instance that its values do not say: the
/// values refused when read, the names its kind does not declare, what was written twice. Members go by their names, so a
/// domain that has grown since reads it as it reads a document. The names are left to resolve.
template <class Store>
class Image {
 public:
  static std::string written(const Store& s) {
    Ojson out{{"dd-image", kVersion}, {"instances", Ojson::array()}, {"unknown", Ojson::array()}, {"outside", Ojson::array()},
              {"refused", Ojson::array()}, {"reopened", Ojson::array()}};
    for (std::size_t i = 0; i < s.instances.size(); ++i) {
      const int id = static_cast<int>(i);
      const Instance& in = s.at(id);
      out["instances"].push_back(in.erased ? Ojson() : instance(s, id));
      if (!in.unknown.empty()) out["unknown"].push_back(Ojson::array({id, in.unknown}));
      for (const auto& [name, values] : in.outside) out["outside"].push_back(Ojson::array({id, name, values}));
    }
    for (const auto& [id, key] : s.refused) out["refused"].push_back(Ojson::array({id, Store::key_name(key)}));
    for (const auto& r : s.reopened) out["reopened"].push_back(Ojson::array({r.id, r.attribute, r.message}));
    return out.dump();
  }

  /// Throws, the store left half made, when the text is no image.
  static void read(Store& s, const std::string_view text) {
    Ojson image = Ojson::parse(text.begin(), text.end());
    if (image.at("dd-image") != kVersion) throw std::runtime_error("of another version");
    for (Ojson& in : image.at("instances")) {
      if (in.is_null()) s.gap();
      else s.take(in);
    }
    for (const Ojson& u : image.at("unknown")) of(s, u).unknown = u.at(1).get<std::vector<std::string>>();
    for (const Ojson& o : image.at("outside")) of(s, o).outside[o.at(1).get<std::string>()] = o.at(2).get<std::vector<std::string>>();
    for (const Ojson& r : image.at("refused")) {
      const int key = Store::key(r.at(1).get<std::string>());
      if (key < 0) continue;  // the domain has it no more
      of(s, r).present.erase(key);  // its default is no value of it either
      s.refused.insert({r.at(0).get<int>(), key});
    }
    for (const Ojson& r : image.at("reopened")) {
      of(s, r);
      s.reopened.push_back({r.at(0).get<int>(), r.at(1).get<std::string>(), r.at(2).get<std::string>()});
    }
  }

 private:
  static constexpr int kVersion = 1;

  static Instance& of(Store& s, const Ojson& row) { return s.instances.at(row.at(0).get<std::size_t>()); }

  static Ojson instance(const Store& s, int id) {
    const Instance& in = s.at(id);
    Ojson out{{"kind", in.kind < 0 ? s.foreign.at(id) : Store::kinds()[static_cast<std::size_t>(in.kind)].qname}, {"name", in.name}};
    if (in.located) out["location"] = place(in.file, in.line);
    for (const auto& [ref, names] : in.wroteAt)
      for (const auto& [name, at] : names) out["ref_locations"][ref][name] = place(at.first, at.second);
    if (!in.history.empty()) out["history"] = in.history;
    out["attributes"] = Ojson::object();
    out["refs"] = Ojson::object();
    s.as_written(id, out);
    for (const auto& [ref, names] : in.written)
      if (!names.empty()) out["refs"][ref] = names;
    in.keys.each([&](int key) { attribute(s, id, key, out); });
    return out;
  }
  static Ojson place(const std::string& file, std::int64_t line) { return {{"file", file}, {"line", line}}; }

  // a name the instance writes: its value, null for one with none; nothing for what is only a ref
  static void attribute(const Store& s, int id, int key, Ojson& out) {
    const std::string name(Store::key_name(key));
    Ojson& attributes = out["attributes"];
    if (attributes.contains(name) || (out["refs"].contains(name) && !s.both.count({id, key}))) return;
    const Field f = const_cast<Store&>(s).field(id, key);  // read alone
    attributes[name] = f && s.at(id).present.count(key) ? f.type->json(f.member) : Ojson();
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_IMAGE_HPP
