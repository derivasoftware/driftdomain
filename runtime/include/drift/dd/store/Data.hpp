#ifndef DRIFTDOMAIN_DD_STORE_DATA_HPP
#define DRIFTDOMAIN_DD_STORE_DATA_HPP

#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <string_view>

#include "drift/dd/store/Datum.hpp"
#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/Refusal.hpp"
#include "drift/dd/store/Room.hpp"
#include "drift/dd/store/Utf8.hpp"

namespace drift {
namespace dd {
namespace store {

/// A value of the C layer as the JSON a store reads, and a record a store holds as JSON as a value (DS-1373).
class Data {
 public:
  /// The value as JSON, its texts copied; refused when a caller could not have written it as JSON.
  static Ojson json(const Datum& value, int depth = 0) {
    if (depth > kDeepest) throw Refusal(Status::Argument, "a value nested deeper than " + std::to_string(kDeepest));
    switch (value.type) {
      case Datum::None: return nullptr;
      case Datum::Bool: return value.as.truth != 0;
      case Datum::Int: return value.as.whole;
      case Datum::Natural: return value.as.natural;
      case Datum::Float:
        if (!std::isfinite(value.as.real)) throw Refusal(Status::Type, "a number that is not finite");
        return value.as.real;
      case Datum::Text: return text(value);
      case Datum::List: {
        Ojson out = Ojson::array();
        out.get_ref<Ojson::array_t&>().reserve(value.size);
        for (std::size_t i = 0; i < value.size; ++i) out.push_back(json(member(value, i), depth + 1));
        return out;
      }
      case Datum::Map: {
        Ojson out = Ojson::object();
        for (std::size_t i = 0; i < value.size; ++i) {
          const Datum& key = member(value, 2 * i);
          if (key.type != Datum::Text) throw Refusal(Status::Argument, "a map's key that is no text");
          out[text(key)] = json(member(value, 2 * i + 1), depth + 1);
        }
        return out;
      }
      default: throw Refusal(Status::Argument, "no type of value " + std::to_string(value.type));
    }
  }

  /// The JSON as a value, its texts where the JSON has them, its members in `room`.
  static void of(const Ojson& json, Datum& out, Room& room) {
    switch (json.type()) {
      case Ojson::value_t::boolean: return out.is(json.get<bool>());
      case Ojson::value_t::number_integer: return out.is(json.get<std::int64_t>());
      case Ojson::value_t::number_unsigned: return natural(json.get<std::uint64_t>(), out);
      case Ojson::value_t::number_float: return out.is(json.get<double>());
      case Ojson::value_t::string: return out.is(std::string_view(json.get_ref<const std::string&>()));
      case Ojson::value_t::array: {
        Datum* items = room.take(json.size());
        out.holds(Datum::List, items, json.size());
        for (const Ojson& one : json) of(one, *items++, room);
        return;
      }
      case Ojson::value_t::object: {
        Datum* items = room.take(2 * json.size());
        out.holds(Datum::Map, items, json.size());
        for (const auto& [key, one] : json.get_ref<const Ojson::object_t&>()) {
          (items++)->is(std::string_view(key));
          of(one, *items++, room);
        }
        return;
      }
      default: return out.none();
    }
  }

 private:
  static constexpr int kDeepest = 500;  // a value that holds itself ends there

  static void natural(std::uint64_t value, Datum& out) {
    if (value > static_cast<std::uint64_t>(INT64_MAX)) out.is(value);
    else out.is(static_cast<std::int64_t>(value));
  }
  static const Datum& member(const Datum& value, std::size_t at) {
    if (!value.as.items) throw Refusal(Status::Argument, "a null pointer");
    return value.as.items[at];
  }
  static std::string text(const Datum& value) {
    if (!value.as.text && value.size) throw Refusal(Status::Argument, "a null pointer");
    const std::string_view held = value.as.text ? std::string_view(value.as.text, value.size) : std::string_view();
    if (!Utf8::valid(held)) throw Refusal(Status::Argument, "a text that is no UTF-8");
    return std::string(held);
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_DATA_HPP
