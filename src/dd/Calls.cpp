#include "drift/dd/Calls.hpp"

#include <algorithm>
#include <map>
#include <regex>

#include "drift/dd/Absent.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/store/Values.hpp"

namespace drift {
namespace dd {

Value Calls::call(const Json& expr) {
  static const std::set<std::string> kBeforePredicates = {"empty", "count", "matches", "changed", "no-cycle", "written", "intersects", "base", "revision", "resolved", "stem", "one-edit-apart", "split", "split-outside-quotes", "unique", "if", "member", "each", "unqualified", "outside"};
  static const std::map<std::string, Call> kCalls = {
      {"empty", &Calls::emptyOrCount}, {"count", &Calls::emptyOrCount},     {"matches", &Calls::matches},          {"changed", &Calls::changed},
      {"no-cycle", &Calls::noCycle},   {"written", &Calls::written},        {"intersects", &Calls::intersects},    {"base", &Calls::baseOrRevision},
      {"revision", &Calls::baseOrRevision}, {"resolved", &Calls::resolved}, {"key", &Calls::key},                  {"first", &Calls::firstOrRest},
      {"rest", &Calls::firstOrRest},   {"reachable", &Calls::reachable},    {"names", &Calls::names},              {"kind", &Calls::kind},
      {"plural", &Calls::plural},      {"closure", &Calls::closure},        {"join", &Calls::join},                {"changed-keys", &Calls::changedKeys},
      {"same", &Calls::same},          {"targets", &Calls::targets},        {"unknown", &Calls::unknown},          {"folder", &Calls::folder},
      {"outside", &Calls::outside},
      {"stem", &Calls::spelling},      {"one-edit-apart", &Calls::spelling}, {"split", &Calls::split},
      {"split-outside-quotes", &Calls::split},
      {"unique", &Calls::unique},      {"if", &Calls::choice},
      {"member", &Calls::member},      {"each", &Calls::each},              {"unqualified", &Calls::unqualified}};
  name_ = expr.at("call").get<std::string>();
  const Json& args = expr.at("args");
  if (!kBeforePredicates.count(name_) && ev_.workspace().model().predicate(name_)) return predicate(args);
  const auto found = kCalls.find(name_);
  if (found == kCalls.end()) throw LoadError("unknown call " + name_);
  return (this->*found->second)(args);
}

// its expression over the arguments; a call back into one being evaluated is false
Value Calls::predicate(const Json& args) {
  const PredicateDecl& declared = *ev_.workspace().model().predicate(name_);
  std::string key = name_;
  Evaluator inner(ev_.workspace(), ev_.inProgress());
  for (std::size_t k = 0; k < declared.params.size(); ++k) {
    const Value a = ev_.eval(args[k]);
    if (a.form != Value::Form::Entity) throw Absent{};
    inner.vars.emplace_back(declared.params[k].first, a.entity);
    key += "|" + std::to_string(a.entity);
  }
  std::set<std::string>& inProgress = ev_.inProgress();
  if (inProgress.count(key)) return Value::boolean(false);
  inProgress.insert(key);
  bool out = false;
  try {
    out = inner.eval(declared.expr).holds();
  } catch (const Absent&) {
    inProgress.erase(key);
    throw;
  }
  inProgress.erase(key);
  return Value::boolean(out);
}

Value Calls::emptyOrCount(const Json& args) {
  const Value v = ev_.eval(args[0]);
  std::size_t n = 0;
  if (v.form == Value::Form::Set) n = v.set.size();
  if (v.form == Value::Form::List) n = v.raw.size();
  if (v.form == Value::Form::Text) n = v.text.size();
  if (v.form == Value::Form::Entity) n = 1;
  if (name_ == "empty") return Value::boolean(n == 0);
  return Value::ofNumber(static_cast<double>(n), n);
}

Value Calls::matches(const Json& args) {
  const Value v = ev_.eval(args[0]);
  const bool named = v.form == Value::Form::Enum || v.form == Value::Form::Text;
  const std::string text = named ? v.text : v.raw.dump();
  return Value::boolean(std::regex_search(text, std::regex(args[1].at("lit").get<std::string>())));
}

// the attribute differs between the instance's last two versions, or one of them lacks it
Value Calls::changed(const Json& args) {
  const auto located = ev_.locate(args[0].at("path"));
  const std::string& m = located.second;
  const Json& history = ev_.workspace().instance(located.first).history;
  if (history.size() < 2) return Value::boolean(false);
  const Json& a = history[history.size() - 2];
  const Json& b = history[history.size() - 1];
  const bool hasA = a.is_object() && a.contains(m);
  const bool hasB = b.is_object() && b.contains(m);
  if (hasA != hasB) return Value::boolean(true);
  return Value::boolean(hasA && a.at(m) != b.at(m));
}

Value Calls::noCycle(const Json& args) {
  const auto located = ev_.locate(args[0].at("path"));
  const Workspace& ws = ev_.workspace();
  std::vector<int> stack = ws.navigate(located.first, located.second);
  std::set<int> seen;
  while (!stack.empty()) {
    const int x = stack.back();
    stack.pop_back();
    if (x == located.first) return Value::boolean(false);
    if (!seen.insert(x).second || ws.instance(x).kind < 0) continue;
    for (const int y : ws.navigate(x, located.second)) stack.push_back(y);
  }
  return Value::boolean(true);
}

// the instance's file writes the attribute, whatever its value (a default never counts), or one target of the ref
Value Calls::written(const Json& args) {
  // a field of a bound record, p.default: written when the record holds it, not null (DS-1052)
  const Json& path = args[0].at("path");
  const Value* bound = path.size() == 2 ? ev_.val(path[0].get<std::string>()) : nullptr;
  if (bound && bound->form == Value::Form::List && bound->raw.is_object()) {
    const std::string field = path[1].get<std::string>();
    return Value::boolean(bound->raw.contains(field) && !bound->raw.at(field).is_null());
  }
  // an instance an element binding holds (m in member(...), DS-958) is read as a check's variable is
  const auto located = bound && bound->form == Value::Form::Entity ? std::make_pair(bound->entity, path[1].get<std::string>())
                                                                     : ev_.locate(args[0].at("path"));
  const std::string& m = located.second;
  const Instance& in = ev_.workspace().instance(located.first);
  if (!ev_.workspace().model().refOf(in.kind, m)) return Value::boolean(in.attributes.is_object() && in.attributes.contains(m));
  if (!in.refs.is_object() || !in.refs.contains(m)) return Value::boolean(false);
  const Json& targets = in.refs.at(m);
  return Value::boolean(targets.is_array() ? !targets.empty() : !targets.is_null());
}

// two sets or lists share a member: entities by identity, written values by their JSON
Value Calls::intersects(const Json& args) {
  const Value l = ev_.eval(args[0]);
  const Value r = ev_.eval(args[1]);
  if (l.form == Value::Form::Set && r.form == Value::Form::Set) {
    for (const int x : l.set)
      if (std::binary_search(r.set.begin(), r.set.end(), x)) return Value::boolean(true);
    return Value::boolean(false);
  }
  if (l.form != Value::Form::List || r.form != Value::Form::List) return Value::boolean(false);
  for (const Json& x : l.raw)
    for (const Json& y : r.raw)
      if (x == y) return Value::boolean(true);
  return Value::boolean(false);
}

// an id's revision is its last `-` segment when that segment is all digits; base is what comes before it
Value Calls::baseOrRevision(const Json& args) {
  const Value v = ev_.eval(args[0]);
  const std::string t = v.form == Value::Form::Entity ? ev_.workspace().instance(v.entity).name : v.text;
  const std::size_t dash = t.rfind('-');
  const bool digits = dash != std::string::npos && dash + 1 < t.size() && t.find_first_not_of("0123456789", dash + 1) == std::string::npos;
  if (name_ == "base") return Value::ofText(digits ? t.substr(0, dash) : t);
  if (!digits) throw Absent{};  // no revision: read as absent
  const double n = std::stod(t.substr(dash + 1));
  return Value::ofNumber(n, static_cast<long long>(n));
}

// stem(x): x without its trailing version; one-edit-apart(a, b): a misspelling's distance; as the generated store
Value Calls::spelling(const Json& args) {
  const auto text = [&](const Json& arg) {
    const Value v = ev_.eval(arg);
    return v.form == Value::Form::Entity ? ev_.workspace().instance(v.entity).name : v.text;
  };
  if (name_ == "stem") return Value::ofText(store::Values::stem(text(args[0])));
  return Value::boolean(store::Values::oneEditApart(text(args[0]), text(args[1])));
}

// split(x, sep): a text cut at sep, each part trimmed, the empty ones dropped (DS-973); split-outside-quotes(x, sep)
// the same, a sep between double quotes not cutting (DS-1088)
Value Calls::split(const Json& args) {
  const Value v = ev_.eval(args[0]);
  const Value sep = ev_.eval(args[1]);
  if (name_ == "split-outside-quotes") return Value::ofList(Json(store::Values::splitOutsideQuotes(nameOrText(v), sep.text)));
  return Value::ofList(Json(store::Values::split(nameOrText(v), sep.text)));
}

// unique(list): each member once, sorted (DS-973)
Value Calls::unique(const Json& args) {
  const Value l = ev_.eval(args[0]);
  if (l.form != Value::Form::List || !l.raw.is_array()) throw Absent{};
  return Value::ofList(Json(store::Values::unique(l.raw.get<std::vector<Json>>())));
}

// member(x.R, name): x's member of that name, as ds's Resolver::member finds it (DS-958); an instance for the name
// means its own name. The nearest along R (x
// itself first) that holds a member whose own name is `name`, else the nearest that holds overloads of it,
// `name(...)`, and only when there is exactly one. A member's own name is the last dotted part of its name before
// any '(' (ds's export names Keeper::feed(int) Keeper.feed(int)). None: an empty set.
Value Calls::member(const Json& args) {
  const Json& path = args[0].at("path");
  if (path.size() != 2) throw LoadError("member takes x.R, the instance and the ref to climb, and a name");
  int from = -1;
  std::string ref = path[1].get<std::string>();
  if (const Value* bound = ev_.val(path[0].get<std::string>())) {  // a value bound by a quantifier, as closure reads it
    if (bound->form != Value::Form::Entity) throw Absent{};
    from = bound->entity;
  } else {  // a check's variable
    const auto located = ev_.locate(path);
    from = located.first;
    ref = located.second;
  }
  const Workspace& ws = ev_.workspace();
  const auto own = [&ws](int m, bool* overload) {
    const std::string& n = ws.instance(m).name;
    const std::size_t open = n.find('(');
    *overload = open != std::string::npos && n.back() == ')';
    const std::string bare = n.substr(0, open);
    const std::size_t dot = bare.rfind('.');
    return bare.substr(dot == std::string::npos ? 0 : dot + 1);
  };
  const Value named = ev_.eval(args[1]);
  if (named.form != Value::Form::Text && named.form != Value::Form::Entity) throw Absent{};
  bool ignored = false;
  const Value wanted = named.form == Value::Form::Entity ? Value::ofText(own(named.entity, &ignored)) : named;
  for (const bool overloads : {false, true}) {
    std::vector<int> level{from};
    std::set<int> seen;
    while (!level.empty()) {
      std::vector<int> next, found;
      for (const int t : level) {
        if (!seen.insert(t).second) continue;
        for (const int m : ws.members(t)) {
          bool overload = false;
          if (own(m, &overload) == wanted.text && overload == overloads) found.push_back(m);
        }
        if (!overloads && !found.empty()) return Value::ofSet({found.front()});
        for (const int b : ws.written(t, ref)) next.push_back(b);  // as written: ds climbs bases so (DS-958)
      }
      if (overloads && !found.empty()) return Value::ofSet(found.size() == 1 ? found : std::vector<int>{});
      level.swap(next);
    }
  }
  return Value::ofSet({});
}

// each(records, key): the key of each record of a list, as text; a record that does not write it gives "", as ds's
// Param leaves a parameter's type empty (DS-958)
Value Calls::each(const Json& args) {
  const Value l = ev_.eval(args[0]);
  const Value key = ev_.eval(args[1]);
  if (l.form != Value::Form::List || !l.raw.is_array()) throw Absent{};
  Json out = Json::array();
  for (const Json& r : l.raw) {
    const bool written = r.is_object() && r.contains(key.text) && r.at(key.text).is_string();
    out.push_back(written ? r.at(key.text).get<std::string>() : std::string());
  }
  return Value::ofList(out);
}

// unqualified(x): a type's text without its qualifiers and spaces, or each member's of a list (DS-958)
Value Calls::unqualified(const Json& args) {
  const Value v = ev_.eval(args[0]);
  if (v.form == Value::Form::List && v.raw.is_array()) {
    Json out = Json::array();
    for (const Json& m : v.raw) out.push_back(store::Values::unqualified(Value::textOf(m)));
    return Value::ofList(out);
  }
  return Value::ofText(store::Values::unqualified(nameOrText(v)));
}

// if(c, a, b): a when c, else b; only the side chosen is evaluated, so the other may read an absent value (DS-973)
Value Calls::choice(const Json& args) { return ev_.eval(args[ev_.eval(args[0]).truth ? 1 : 2]); }

Value Calls::resolved(const Json& args) { return Value::boolean(ev_.eval(args[0]).form == Value::Form::Entity); }

Value Calls::key(const Json& args) {
  std::string out;
  for (const Json& a : args) {
    const Value v = ev_.eval(a);
    out += (v.form == Value::Form::Entity ? ev_.workspace().instance(v.entity).qualified : ev_.text(v, -1)) + "\x1f";
  }
  return Value::ofText(out);
}

Value Calls::firstOrRest(const Json& args) {
  const Value group = ev_.eval(args[0]);
  if (group.seq.empty() && group.form == Value::Form::List && group.raw.is_array()) {  // a list of values (DS-973)
    if (group.raw.empty()) throw Absent{};
    if (name_ == "first") return Value::literal(group.raw.front());
    return Value::ofList(Json(group.raw.begin() + 1, group.raw.end()));
  }
  if (group.seq.empty()) throw Absent{};
  if (name_ == "first") return Value::ofEntity(group.seq.front());
  Value rest = Value::ofList(Json::array());
  rest.seq.assign(group.seq.begin() + 1, group.seq.end());
  for (const int i : rest.seq) rest.raw.push_back(ev_.workspace().instance(i).name);
  return rest;
}

std::string Calls::nameOrText(const Value& value) const {
  return value.form == Value::Form::Entity ? ev_.workspace().instance(value.entity).name : value.text;
}

// reachable(start, records, "from", "to"): the names reached from start through the records, sorted
Value Calls::reachable(const Json& args) {
  const Value start = ev_.eval(args[0]);
  const Value records = ev_.eval(args[1]);
  const Value from = ev_.eval(args[2]);
  const Value to = ev_.eval(args[3]);
  std::map<std::string, std::vector<std::string>> next;
  if (records.raw.is_array())
    for (const Json& r : records.raw)
      if (r.is_object() && r.contains(from.text) && r.contains(to.text) && r.at(from.text).is_string() && r.at(to.text).is_string())
        next[r.at(from.text).get<std::string>()].push_back(r.at(to.text).get<std::string>());
  std::set<std::string> seen;
  std::vector<std::string> todo{nameOrText(start)};
  while (!todo.empty()) {
    const std::string n = todo.back();
    todo.pop_back();
    for (const std::string& m : next[n])
      if (seen.insert(m).second) todo.push_back(m);
  }
  Value out = Value::ofList(Json::array());
  for (const std::string& n : seen) out.raw.push_back(n);
  return out;
}

// the names of a set's entities, an entity's name, or a list as it is
Value Calls::names(const Json& args) {
  const Value v = ev_.eval(args[0]);
  Value out = Value::ofList(Json::array());
  if (v.form == Value::Form::Set)
    for (const int i : v.set) out.raw.push_back(ev_.workspace().instance(i).name);
  else if (v.form == Value::Form::Entity)
    out.raw.push_back(ev_.workspace().instance(v.entity).name);
  else if (v.form == Value::Form::List)
    out.raw = v.raw;
  return out;
}

// an entity's kind as the language writes it: the name, without domain or modules
Value Calls::kind(const Json& args) {
  const Value v = ev_.eval(args[0]);
  if (v.form != Value::Form::Entity || ev_.workspace().instance(v.entity).kind < 0) throw Absent{};
  const std::string& n = ev_.workspace().model().kind(ev_.workspace().instance(v.entity).kind).name;
  const std::size_t dot = n.rfind('.');
  return Value::ofText(n.substr(dot == std::string::npos ? 0 : dot + 1));
}

Value Calls::plural(const Json& args) {
  const Value n = ev_.eval(args[0]);
  const Value one = ev_.eval(args[1]);
  const Value many = ev_.eval(args[2]);
  return Value::ofText(n.form == Value::Form::Number && n.number == 1 ? one.text : many.text);
}

std::set<int> Calls::reached(int from, const std::string& ref) const {
  std::set<int> seen;
  std::vector<int> todo = ev_.workspace().navigate(from, ref);
  while (!todo.empty()) {
    const int n = todo.back();
    todo.pop_back();
    if (!seen.insert(n).second) continue;
    for (const int t : ev_.workspace().navigate(n, ref)) todo.push_back(t);
  }
  return seen;
}

// everything the ref reaches from its targets, at any depth (the start only on a cycle)
Value Calls::closure(const Json& args) {
  const Json& path = args[0].at("path");
  int from = -1;
  std::string ref = path.size() > 1 ? path[1].get<std::string>() : std::string();
  if (const Value* bound = ev_.val(path[0].get<std::string>())) {
    if (bound->form != Value::Form::Entity) throw Absent{};
    from = bound->entity;
  } else {
    const auto located = ev_.locate(path);
    from = located.first;
    ref = located.second;
  }
  const std::set<int> seen = reached(from, ref);
  return Value::ofSet(std::vector<int>(seen.begin(), seen.end()));
}

Value Calls::join(const Json& args) {
  const Value l = ev_.eval(args[0]);
  const Value separator = ev_.eval(args[1]);
  std::string out;
  if (l.form == Value::Form::List && l.raw.is_array())
    for (std::size_t k = 0; k < l.raw.size(); ++k) out += (k ? separator.text : "") + Value::textOf(l.raw[k]);
  else if (l.form == Value::Form::Set)
    for (std::size_t k = 0; k < l.set.size(); ++k) out += (k ? separator.text : "") + ev_.workspace().instance(l.set[k]).name;
  return Value::ofText(out);
}

// keys on either side whose values differ (one side only counts), the listed left out, sorted
Value Calls::changedKeys(const Json& args) {
  const Value l = ev_.eval(args[0]);
  const Value r = ev_.eval(args[1]);
  const Value listed = ev_.eval(args[2]);
  if (!l.raw.is_object() || !r.raw.is_object()) throw Absent{};
  std::set<std::string> keys;
  std::set<std::string> left;
  for (const Json& x : listed.raw)
    if (x.is_string()) left.insert(x.get<std::string>());
  for (const auto& entry : l.raw.items()) keys.insert(entry.key());
  for (const auto& entry : r.raw.items()) keys.insert(entry.key());
  Value out = Value::ofList(Json::array());
  for (const std::string& k : keys) {
    const bool inL = l.raw.contains(k);
    const bool inR = r.raw.contains(k);
    if (!left.count(k) && (inL != inR || (inL && l.raw.at(k) != r.raw.at(k)))) out.raw.push_back(k);
  }
  return out;
}

std::set<std::string> Calls::members(const Value& value) {
  std::set<std::string> out;
  if (value.form == Value::Form::Set)
    for (const int i : value.set) out.insert("#" + std::to_string(i));
  else if (value.form == Value::Form::List && value.raw.is_array())
    for (const Json& j : value.raw) out.insert(j.dump());
  return out;
}

Value Calls::same(const Json& args) {
  const Value l = ev_.eval(args[0]);
  const Value r = ev_.eval(args[1]);
  return Value::boolean(members(l) == members(r));
}

Value Calls::targets(const Json& args) {
  const auto located = ev_.locate(args[0].at("path"));
  const Instance& in = ev_.workspace().instance(located.first);
  return Value::ofList(in.refs.contains(located.second) ? in.refs.at(located.second) : Json::array());
}

// the attributes and refs an instance writes that its kind does not declare
Value Calls::unknown(const Json& args) {
  const Value v = ev_.eval(args[0]);
  if (v.form != Value::Form::Entity) throw Absent{};
  const Instance& in = ev_.workspace().instance(v.entity);
  const Model& model = ev_.workspace().model();
  Value out = Value::ofList(Json::array());
  if (in.kind < 0) return out;
  for (const auto& entry : in.attributes.items())
    if (!model.attributeOf(in.kind, entry.key())) out.raw.push_back(entry.key());
  for (const auto& entry : in.refs.items())
    if (!model.refOf(in.kind, entry.key())) out.raw.push_back(entry.key());
  return out;
}

// the values written to x.a, an attribute typed an enum or a list or set of one, that its enum does not hold, in the
// order first written, each once however often written (as ds says them, DS-1163); none when it is unwritten or
// empty. The attribute itself reads as absent, as E-ATTR-TYPE refused it (DS-1109)
Value Calls::outside(const Json& args) {
  const auto located = ev_.locate(args[0].at("path"));
  const Instance& in = ev_.workspace().instance(located.first);
  Value out = Value::ofList(Json::array());
  if (in.kind < 0 || !in.attributes.contains(located.second)) return out;
  const AttributeDecl* declared = ev_.workspace().model().attributeOf(in.kind, located.second);
  if (!declared || declared->type.enumeration < 0) return out;
  for (const std::string& v :
       store::Values::outside(in.attributes.at(located.second), ev_.workspace().model().enumAt(declared->type.enumeration).values))
    out.raw.push_back(v);
  return out;
}

// the name of the folder holding the entity's file; no location reads as absent
Value Calls::folder(const Json& args) {
  const Value v = ev_.eval(args[0]);
  if (v.form != Value::Form::Entity || !ev_.workspace().instance(v.entity).located) throw Absent{};
  const std::string& file = ev_.workspace().instance(v.entity).location.file;
  const std::size_t slash = file.rfind('/');
  const std::string dir = slash == std::string::npos ? "" : file.substr(0, slash);
  const std::size_t up = dir.rfind('/');
  return Value::ofText(dir.substr(up == std::string::npos ? 0 : up + 1));
}

}  // namespace dd
}  // namespace drift
