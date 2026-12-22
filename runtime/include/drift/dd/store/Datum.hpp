#ifndef DRIFTDOMAIN_DD_STORE_DATUM_HPP
#define DRIFTDOMAIN_DD_STORE_DATUM_HPP

#include <cstddef>
#include <cstdint>
#include <string_view>

namespace drift {
namespace dd {
namespace store {

/// A value as the C layer gives it and takes it (DS-1373): its type and what it holds, each member of a list or a map a
/// value too. Its layout is that of every C layer's <prefix>_value, and it is read and written where a caller has one: so
/// it may alias.
struct [[gnu::may_alias]] Datum {
  /// The numbers are the C layer's: one is never given another meaning.
  enum Type : std::int32_t {
    None = 0,
    Bool = 1,
    Int = 2,
    Natural = 3,  ///< an int past what 64 bits with a sign hold
    Float = 4,
    Text = 5,
    List = 6,  ///< a list or a set
    Map = 7,   ///< each key, a text, then its value
  };

  std::int32_t type;
  std::size_t size;  ///< a text's bytes, a list's members, a map's keys
  union Held {
    std::int32_t truth;
    std::int64_t whole;
    std::uint64_t natural;
    double real;
    const char* text;
    const Datum* items;
  };
  Held as;

  void none() { made(None, 0).whole = 0; }
  void is(bool value) {
    made(Bool, 0).whole = 0;
    as.truth = value ? 1 : 0;
  }
  void is(std::int64_t value) { made(Int, 0).whole = value; }
  void is(std::uint64_t value) { made(Natural, 0).natural = value; }
  void is(double value) { made(Float, 0).real = value; }
  void is(std::string_view value) { made(Text, value.size()).text = value.data() ? value.data() : ""; }
  /// The members of a list or a map, at `items`: `count` of a list, twice as many of a map.
  void holds(Type of, const Datum* items, std::size_t count) { made(of, count).items = items; }

 private:
  Held& made(Type of, std::size_t count) {
    type = of;
    size = count;
    return as;
  }
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_DATUM_HPP
