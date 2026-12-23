#ifndef DRIFTDOMAIN_DD_STORE_LIVE_HPP
#define DRIFTDOMAIN_DD_STORE_LIVE_HPP

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <new>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#include "drift/dd/store/Data.hpp"
#include "drift/dd/store/Datum.hpp"
#include "drift/dd/store/DocumentShape.hpp"
#include "drift/dd/store/Field.hpp"
#include "drift/dd/store/Image.hpp"
#include "drift/dd/store/Instance.hpp"
#include "drift/dd/store/KindRow.hpp"
#include "drift/dd/store/Ojson.hpp"
#include "drift/dd/store/Refusal.hpp"
#include "drift/dd/store/Relation.hpp"
#include "drift/dd/store/Room.hpp"
#include "drift/dd/store/StoreFinding.hpp"
#include "drift/dd/store/Utf8.hpp"

namespace drift {
namespace dd {
namespace store {

/// A generated store that is made, changed and checked again: what its C layer calls (DS-1363). An entity is a
/// number, an instance's id and one, never given to another: a deleted one's is refused from then on. The values are the
/// store's structs' own and a ref is the names it writes, as in a document, so check() finds what dd check finds over the same
/// data. A write keeps the relations settled; only what a new or a deleted instance makes other names name is resolved
/// again, whole, at the next read of a relation. Every member refuses with a Refusal.
/// The store's own tables are out of a caller's reach, and no member gives a way to them, so nothing is written that writes()
/// does not count: what a face keeps and whether a check still stands rest on it (DS-1381). A class derived from this one
/// reaches the tables, and writes none.
template <class Store>
class Live : protected Store {
 public:
  using Entity = std::uint32_t;
  using Store::failing;
  using Store::keptApart;

  // ---- entities --------------------------------------------------------------------------------------------------
  Entity create(int kind, std::string_view name) {
    ++writes_;
    const KindRow& row = kindRow(kind);
    if (row.abstract) throw Refusal(Status::Abstract, row.qname + " is abstract: an instance is of a kind derived from it");
    const std::string bare = named(name);
    Ojson written{{"kind", row.qname}, {"name", bare}};
    const std::string domain = row.qname.substr(0, row.qname.find(':'));
    if (heldAs(kind - 1, domain + ":" + bare) >= 0) throw Refusal(Status::Exists, row.qname + " " + bare + " is in the store");
    const std::size_t before = this->instances.size();
    try {
      const int id = this->take(written);
      if (renames_(id)) stale_ = true;
      return entity(id);
    } catch (...) {
      cut(before);
      throw;
    }
  }

  /// An entity with those fields, each as set writes it: made whole or not at all (DS-1373).
  Entity create(int kind, std::string_view name, const std::int32_t* fields, const Datum* values, std::size_t count) {
    const std::size_t before = this->instances.size();
    const Entity made = create(kind, name);
    try {
      for (std::size_t i = 0; i < count; ++i) set(made, fields[i], Data::json(values[i]));
    } catch (...) {
      cut(before);
      throw;
    }
    return made;
  }

  void erase(Entity e) {
    const int id = idOf(e);
    ++writes_;
    refresh();
    if (sharesName(id) || this->revisions.carried(this->at(id).kind)) stale_ = true;
    for (Relation* r : this->relations()) {
      for (const int to : std::vector<int>(r->targets(id))) r->unrelate(id, to);
      for (const int from : std::vector<int>(r->sources(id))) r->unrelate(from, id);
    }
    this->open.insert(this->at(id).name);  // what named it names nothing now
    this->open.insert(this->at(id).qname());
    this->empty(id);
    drop(id);
    unheld_ = true;
  }

  /// The entity of the kind, or of one derived from it, with that name, bare or domain:name; the first loaded.
  Entity find(int kind, std::string_view name) const {
    kindRow(kind);
    const std::string written(name);
    int found = heldAs(kind - 1, written);
    for (const std::string& domain : this->loaded) {
      const int id = heldAs(kind - 1, domain + ":" + written);
      if (id >= 0 && (found < 0 || id < found)) found = id;
    }
    return found < 0 ? 0 : entity(found);
  }

  /// The first entity after `after` (0: from the start) of the kind or of one derived from it (0: of any), in the order they
  /// were made; 0 for none. `after` may be deleted.
  Entity next(int kind, Entity after) const {
    if (kind != 0) kindRow(kind);
    for (std::size_t i = after; i < this->instances.size(); ++i)
      if (!this->instances[i].erased && (kind == 0 || descends(this->instances[i].kind, kind - 1))) return static_cast<Entity>(i + 1);
    return 0;
  }

  /// The entity's kind; 0 for a loaded instance of a kind no domain of the store declares.
  int kindOf(Entity e) const { return this->at(idOf(e)).kind + 1; }
  std::string_view nameOf(Entity e) const { return this->at(idOf(e)).name; }

  // ---- a document ------------------------------------------------------------------------------------------------
  /// Every instance of a dd-ir/0 document added; all of them, or none when it is refused.
  void add(std::string_view json) {
    Ojson document;
    try {
      document = Ojson::parse(json.begin(), json.end());
    } catch (const nlohmann::json::exception& e) {
      throw Refusal(Status::Document, std::string("not JSON: ") + e.what());
    }
    addDocument(std::move(document));
  }
  void addDocument(Ojson document) {
    ++writes_;
    DocumentShape::hold(document);
    for (const Ojson& in : document.at("instances")) {
      const std::string kind = in.at("kind").template get<std::string>(), name = in.at("name").template get<std::string>();
      const int id = Store::kind_id(kind);
      if (id < 0) continue;
      if (Store::kinds()[static_cast<std::size_t>(id)].abstract)
        throw Refusal(Status::Abstract, "instance " + name + " is of " + kind + ", which is abstract: an instance is of a kind derived from it");
      if (heldAs(id, kind.substr(0, kind.find(':')) + ":" + name) >= 0) throw Refusal(Status::Exists, kind + " " + name + " is in the store");
    }
    const std::size_t before = this->instances.size();
    stale_ = true;
    try {
      Store::read(std::move(document));
    } catch (...) {
      cut(before);
      throw;
    }
  }

  // ---- fields ----------------------------------------------------------------------------------------------------
  template <class T>
  T get(Entity e, int field) {
    const Field f = read(e, field);
    return as<T>(f.type->value(f.member), e, field, *f.type);
  }
  /// The value whole, whatever its type: its texts the store's own, its members kept until the next value given so
  /// (DS-1373). No value is an answer as common as a value, so it is not thrown.
  Status give(Entity e, int field, Datum& out) {
    const Field f = settledField(e, field);
    if (!this->at(idOf(e)).present.count(field - 1)) {
      error_ = valueless(e, field);
      return Status::Absent;
    }
    room_.clear();
    f.type->give(f.member, out, room_);
    return Status::Ok;
  }
  template <class T>
  T item(Entity e, int field, std::size_t at) {
    const Field f = within(e, field, at);
    return as<T>(f.type->item(f.member, at), e, field, *f.type);
  }
  std::size_t size(Entity e, int field) {
    const Field f = read(e, field);
    if (!f.type->collection()) throw Refusal(Status::Type, written(idOf(e), field) + " is a " + f.type->text() + ", no collection");
    return f.type->size(f.member);
  }
  std::string_view itemKey(Entity e, int field, std::size_t at) {
    const Field f = within(e, field, at);
    return f.type->key(f.member, at);
  }
  /// A value as JSON text, kept until the next one is asked for.
  std::string_view json(Entity e, int field) {
    const Field f = read(e, field);
    return json_ = f.type->json(f.member).dump();
  }
  std::string_view itemJson(Entity e, int field, std::size_t at) {
    const Field f = within(e, field, at);
    return json_ = f.type->itemJson(f.member, at).dump();
  }

  void setText(Entity e, int field, std::string_view value) { set(e, field, Ojson(utf8(value))); }
  void setFloat(Entity e, int field, double value) {
    if (!std::isfinite(value)) throw Refusal(Status::Type, written(idOf(e), field) + " takes a finite number");
    set(e, field, Ojson(value));
  }
  void setJson(Entity e, int field, std::string_view json) {
    Ojson value;
    try {
      value = Ojson::parse(json.begin(), json.end());
    } catch (const nlohmann::json::exception& refused) {
      throw Refusal(Status::Argument, std::string("not JSON: ") + refused.what());
    }
    set(e, field, value);
  }
  /// The value written, read as load reads it; refused, and nothing changed, when it is not of the field's type.
  void set(Entity e, int field, const Ojson& value) {
    const int id = idOf(e), key = field - 1;
    const Field f = fieldOf(id, field);
    if (!f.type->write(f.member, value)) throw Refusal(Status::Type, written(id, field) + " is not a " + f.type->text() + f.type->outside(value));
    ++writes_;
    Instance& in = instance(id);
    const std::string name(Store::key_name(key));
    if (writes(in, name)) this->both.insert({id, key});
    in.keys.insert(key);
    in.present.insert(key);
    settled(id, key, name);
    this->note_attribute(id, name, &value);
    if (f.held) unheld_ = true;
  }
  /// The field as on a new entity: its default, or no value.
  void unset(Entity e, int field) {
    const int id = idOf(e), key = field - 1;
    const Field f = fieldOf(id, field);
    ++writes_;
    Instance& in = instance(id);
    const std::string name(Store::key_name(key));
    this->both.erase({id, key});
    if (!writes(in, name)) in.keys.erase(key);
    initial(in, key, f);
    settled(id, key, name);
    this->note_attribute(id, name, nullptr);
    if (f.held) unheld_ = true;
  }

  // ---- refs ------------------------------------------------------------------------------------------------------
  /// The ref names the target too, bare when that names it, else domain:name; nothing when it named it.
  void relate(Entity e, int ref, Entity target) {
    const int id = idOf(e), to = idOf(target), key = ref - 1;
    Relation& r = refOf(id, ref);
    refresh();
    if (r.holds(id, to)) return;
    const Instance& named = this->at(to);
    const int bare = this->target(id, key, named.name);
    if (bare == to) return name(id, key, r, named.name, to);
    const int qualified = this->target(id, key, named.qname());
    if (qualified == to) return name(id, key, r, named.qname(), to);
    if (qualified == -2) throw Refusal(Status::Type, written(id, ref) + " takes no " + kindName(named));
    throw Refusal(Status::Ambiguous, written(id, ref) + ": " + named.qname() + " names " + (qualified < 0 ? "nothing" : this->at(qualified).qname()) + " there");
  }
  /// The ref writes a name, which may name nothing yet.
  void relate(Entity e, int ref, std::string_view text) {
    const int id = idOf(e), key = ref - 1;
    Relation& r = refOf(id, ref);
    const std::string t = named(text);
    refresh();
    const int to = this->target(id, key, t);
    if (to == -2) throw Refusal(Status::Type, written(id, ref) + " takes no entity " + t + " names");
    const std::vector<std::string>& names = this->wrote(id, std::string(Store::key_name(key)));
    if (std::find(names.begin(), names.end(), t) == names.end()) name(id, key, r, t, to);
  }
  /// The ref names the target no more, by any name; nothing when it did not.
  void unrelate(Entity e, int ref, Entity target) {
    const int id = idOf(e), to = idOf(target), key = ref - 1;
    Relation& r = refOf(id, ref);
    refresh();
    if (!r.holds(id, to)) return;
    unname(id, key, [&](const std::string& t) { return this->target(id, key, t) == to; });
    r.unrelate(id, to);
  }
  void unrelate(Entity e, int ref, std::string_view text) {
    const int id = idOf(e), key = ref - 1;
    Relation& r = refOf(id, ref);
    refresh();
    const std::string t(text);
    const int to = this->target(id, key, t);
    unname(id, key, [&](const std::string& w) { return w == t; });
    const auto& left = this->wrote(id, std::string(Store::key_name(key)));
    if (to >= 0 && std::none_of(left.begin(), left.end(), [&](const std::string& w) { return this->target(id, key, w) == to; })) r.unrelate(id, to);
  }
  void clear(Entity e, int ref) {
    const int id = idOf(e);
    Relation& r = refOf(id, ref);
    refresh();
    unname(id, ref - 1, [](const std::string&) { return true; });
    for (const int to : std::vector<int>(r.targets(id))) r.unrelate(id, to);
  }
  /// The entities the ref names, in the order written, up to `room` of them into `out`; how many there are.
  std::size_t targets(Entity e, int ref, Entity* out, std::size_t room) {
    const int id = idOf(e);
    const Relation& r = refOf(id, ref);
    refresh();
    return give(r.inOrder(id), out, room);
  }
  /// The entities whose refs of that inverse name this one, in the order they were made.
  std::size_t sources(Entity e, int inverse, Entity* out, std::size_t room) {
    const int id = idOf(e);
    refresh();
    std::vector<int> from;
    if (!Store::sources(id, inverse - 1, from))
      throw Refusal(Status::Member, kindName(this->at(id)) + " has no inverse " + std::string(Store::inverse_name(inverse - 1)));
    return give(from, out, room);
  }

  // ---- check -----------------------------------------------------------------------------------------------------
  /// The free checks, the rules and the checks of the domains over what the store holds now; how many findings, in the
  /// order of dd check's document. They stay until the next check.
  std::size_t check() {
    checked_.reset();
    this->findings.clear();
    try {
      again();
      this->free_checks();
      this->resolve();
      stale_ = unheld_ = false;
      Store::check();
      this->sortFindings();
    } catch (...) {
      this->findings.clear();
      stale_ = true;
      throw;
    }
    checked_ = writes_;
    return this->findings.size();
  }
  /// One of the last check's findings, whatever was written after it.
  const StoreFinding& finding(std::size_t at) const {
    if (at >= this->findings.size()) throw Refusal(Status::Argument, "no finding " + std::to_string(at) + (checked_ ? "" : ": the store has not been checked"));
    return this->findings[at];
  }
  /// The findings of what the store holds now as dd check writes them, kept until the next one is asked for: checked first
  /// when nobody has, or when something was written since, so no old answer passes for this one (DS-1381).
  std::string_view findingsJson() {
    if (checked_ != writes_) check();
    return document_ = this->document();
  }

  // ---- another store --------------------------------------------------------------------------------------------
  /// The store as one text, kept until the next JSON is asked for (Image, DS-1373).
  std::string_view save() { return json_ = Image<Store>::written(*this); }
  /// The store an image was written of, in this one, which holds nothing: its entities at their numbers.
  void restore(std::string_view image) {
    if (!this->instances.empty()) throw Refusal(Status::Exists, "a store that holds entities is not restored from an image");
    ++writes_;
    try {
      Image<Store>::read(*this, image);
    } catch (const std::bad_alloc&) {
      cut(0);
      throw;
    } catch (const std::exception& e) {
      cut(0);
      throw Refusal(Status::Document, std::string("no image of a store: ") + e.what());
    }
    stale_ = true;
  }
  /// How many calls that may change what a read gives there have been: what was read stands while it does.
  const std::uint64_t& writes() const noexcept { return writes_; }

  // ---- the boundary ----------------------------------------------------------------------------------------------
  /// A call's work done, with the status it gives when it gives one; its refusal or any other exception turned into a
  /// status and the store's error text.
  template <class Work>
  static std::int32_t run(Live* live, Work&& work) noexcept {
    if (!live) return static_cast<std::int32_t>(Status::Argument);
    try {
      if constexpr (std::is_same_v<decltype(work(*live)), Status>) {
        return static_cast<std::int32_t>(std::forward<Work>(work)(*live));
      } else {
        std::forward<Work>(work)(*live);
        return static_cast<std::int32_t>(Status::Ok);
      }
    } catch (const Refusal& refused) {
      return live->said(refused.status, refused.what());
    } catch (const std::bad_alloc&) {
      return live->said(Status::Memory, "out of memory");
    } catch (const std::exception& e) {
      return live->said(Status::Internal, e.what());
    } catch (...) {
      return live->said(Status::Internal, "an unknown error");
    }
  }
  const char* error() const noexcept { return error_.c_str(); }

  /// An output or an input a call needs.
  template <class T>
  static T& need(T* pointer) {
    if (!pointer) throw Refusal(Status::Argument, "a null pointer");
    return *pointer;
  }
  static std::string_view input(const char* data, std::size_t size) {
    if (!data && size) throw Refusal(Status::Argument, "a null pointer");
    return data ? std::string_view(data, size) : std::string_view();
  }

 private:
  static Entity entity(int id) { return static_cast<Entity>(id) + 1; }
  Instance& instance(int id) { return this->instances[static_cast<std::size_t>(id)]; }

  int idOf(Entity e) const {
    if (e == 0 || e > this->instances.size() || this->instances[e - 1].erased) throw Refusal(Status::Gone, "no entity " + std::to_string(e) + " in the store");
    return static_cast<int>(e - 1);
  }
  static const KindRow& kindRow(int kind) {
    if (kind < 1 || static_cast<std::size_t>(kind) > Store::kinds().size()) throw Refusal(Status::Argument, "no kind " + std::to_string(kind));
    return Store::kinds()[static_cast<std::size_t>(kind - 1)];
  }
  static std::string kindName(const Instance& in) { return in.kind < 0 ? "an entity of an unknown kind" : Store::kinds()[static_cast<std::size_t>(in.kind)].qname; }
  static bool descends(int kind, int ancestor) {
    for (int k = kind; k >= 0; k = Store::kinds()[static_cast<std::size_t>(k)].parent)
      if (k == ancestor) return true;
    return false;
  }
  // the first instance of a qualified name that is of the kind or of one derived from it, or -1
  int heldAs(int kind, const std::string& qualified) const {
    const auto found = this->byName.find(qualified);
    if (found != this->byName.end())
      for (const int id : found->second)
        if (descends(this->at(id).kind, kind)) return id;
    return -1;
  }
  // the instance's field or ref as a message names it
  std::string written(int id, int member) const { return this->at(id).name + "." + std::string(Store::key_name(member - 1)); }
  std::string valueless(Entity e, int field) const { return written(idOf(e), field) + " has no value"; }
  // the field, a held value come down to it
  Field settledField(Entity e, int field) {
    const Field f = fieldOf(idOf(e), field);
    if (f.held && (stale_ || unheld_)) refresh(true);
    return f;
  }
  // the field, with a value; its member is the store's own
  Field read(Entity e, int field) {
    const Field f = settledField(e, field);
    if (!this->at(idOf(e)).present.count(field - 1)) throw Refusal(Status::Absent, valueless(e, field));
    return f;
  }
  Field fieldOf(int id, int field) { return found(this->field(id, field - 1), id, "field", field); }
  Relation& refOf(int id, int ref) { return *found(this->relation(id, ref - 1), id, "ref", ref); }
  template <class T>
  T found(T member, int id, const char* what, int number) const {
    if (member) return member;
    const std::string name(Store::key_name(number - 1));
    if (name.empty()) throw Refusal(Status::Argument, std::string("no ") + what + " " + std::to_string(number));
    throw Refusal(Status::Member, kindName(this->at(id)) + " has no " + what + " " + name);
  }
  Field within(Entity e, int field, std::size_t at) {
    if (at >= size(e, field)) throw Refusal(Status::Argument, written(idOf(e), field) + " has no member " + std::to_string(at));
    return read(e, field);
  }
  template <class T>
  T as(const Scalar& value, Entity e, int field, const FieldType& type) const {
    if (const T* held = std::get_if<T>(&value)) return *held;
    throw Refusal(Status::Type, written(idOf(e), field) + " is a " + type.text() + ", read as another type");
  }
  static std::string utf8(std::string_view text) {
    if (!Utf8::valid(text)) throw Refusal(Status::Argument, "a text that is no UTF-8");
    return std::string(text);
  }
  static std::string named(std::string_view name) {
    if (name.empty()) throw Refusal(Status::Argument, "an empty name");
    return utf8(name);
  }
  static std::size_t give(const std::vector<int>& ids, Entity* out, std::size_t room) {
    if (room) need(out);
    for (std::size_t i = 0; i < ids.size() && i < room; ++i) out[i] = entity(ids[i]);
    return ids.size();
  }

  static bool writes(const Instance& in, const std::string& ref) {
    const auto names = in.written.find(ref);
    return names != in.written.end() && !names->second.empty();
  }
  static void initial(Instance& in, int key, const Field& f) {
    f.type->copy(f.member, f.initial);
    if (f.defaulted) in.present.insert(key);
    else in.present.erase(key);
  }
  // what was found of the attribute's old value is found no more
  void settled(int id, int key, const std::string& name) {
    this->refused.erase({id, key});
    instance(id).outside.erase(name);
    auto& said = this->reopened;
    said.erase(std::remove_if(said.begin(), said.end(), [&](const auto& r) { return r.id == id && r.attribute == name; }), said.end());
  }

  void name(int id, int key, Relation& r, const std::string& text, int to) {
    ++writes_;
    Instance& in = instance(id);
    const std::string ref(Store::key_name(key));
    if (in.keys.count(key) && !writes(in, ref)) this->both.insert({id, key});
    in.keys.insert(key);
    in.written[ref].push_back(text);
    this->note_ref(id, ref, true);
    if (to >= 0) r.relate(id, to);
    else this->open.insert(text);
    unheld_ = true;
  }
  template <class Named>
  void unname(int id, int key, Named gone) {
    ++writes_;
    Instance& in = instance(id);
    const std::string ref(Store::key_name(key));
    const auto held = in.written.find(ref);
    if (held == in.written.end()) return;
    const auto places = in.wroteAt.find(ref);
    std::vector<std::string> left;
    for (const std::string& t : held->second) {
      if (!gone(t)) left.push_back(t);
      else if (places != in.wroteAt.end()) places->second.erase(t);
    }
    unheld_ = true;
    if (!left.empty()) {
      held->second = std::move(left);
      return;
    }
    in.written.erase(held);
    if (!this->both.erase({id, key})) in.keys.erase(key);
    this->note_ref(id, ref, false);
  }

  // whether another instance answers to a name of this one's: names written before may name the other
  bool sharesName(int id) const {
    const Instance& in = this->at(id);
    for (const std::string& domain : this->loaded) {
      const auto same = this->byName.find(domain + ":" + in.name);
      if (same != this->byName.end() && !(same->second.size() == 1 && same->second.front() == id)) return true;
    }
    return false;
  }
  // whether a name written before a new instance was made names it, or another through it
  bool renames_(int id) {
    const Instance& in = this->at(id);
    if (this->revisions.carried(in.kind) && (!this->revisions.add(in, id) || !this->open.empty())) return true;
    return this->open.count(in.name) || this->open.count(in.qname()) || sharesName(id);
  }

  // an instance taken out: its value and all that is kept of it by its id, its number left to no other
  void drop(int id) {
    const auto same = this->byName.find(this->at(id).qname());
    if (same != this->byName.end()) {
      same->second.erase(std::remove(same->second.begin(), same->second.end(), id), same->second.end());
      if (same->second.empty()) this->byName.erase(same);
    }
    for (auto* kept : {&this->refused, &this->both}) kept->erase(kept->lower_bound({id, 0}), kept->lower_bound({id + 1, 0}));
    this->foreign.erase(id);
    auto& said = this->reopened;
    said.erase(std::remove_if(said.begin(), said.end(), [&](const auto& r) { return r.id == id; }), said.end());
    instance(id) = Instance{};
    instance(id).erased = true;
  }
  // a call that failed half way: the instances it added taken out, no caller having their numbers
  void cut(std::size_t before) {
    for (std::size_t i = before; i < this->instances.size(); ++i) drop(static_cast<int>(i));
    this->shorten(before);
    stale_ = true;
  }

  // everything resolved from the names again, and each held value as if none had come down (DS-962)
  void again() {
    this->forget();
    for (const int key : Store::held_keys())
      for (std::size_t i = 0; i < this->instances.size(); ++i) {
        Instance& in = this->instances[i];
        if (in.keys.count(key)) continue;
        const Field f = this->field(static_cast<int>(i), key);
        if (f) initial(in, key, f);
      }
  }
  // the relations as the names now stand, and with `held` the held values too; the last check's findings are kept
  void refresh(bool held = false) {
    if (!stale_ && !(held && unheld_)) return;
    std::vector<StoreFinding> findings = std::move(this->findings);
    std::vector<std::string> unread = std::move(this->notRead);
    again();
    this->resolve();
    stale_ = unheld_ = false;
    this->findings = std::move(findings);
    this->notRead = std::move(unread);
  }

  std::int32_t said(Status status, const char* message) noexcept {
    try {
      error_ = message;
    } catch (...) {
      error_.clear();
    }
    return static_cast<std::int32_t>(status);
  }

  bool stale_ = false;   // a name may name another instance than its relation holds
  bool unheld_ = false;  // a held value may come from another holder
  std::uint64_t writes_ = 0;
  std::optional<std::uint64_t> checked_;  // the writes there had been at the last check; none before one
  Room room_;  // the members of the last value given whole
  std::string error_;
  std::string json_;
  std::string document_;
};

}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_LIVE_HPP
