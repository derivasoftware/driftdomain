#ifndef DRIFTDOMAIN_DD_STORE_RULES_SOLVER_HPP
#define DRIFTDOMAIN_DD_STORE_RULES_SOLVER_HPP

#include <cstdlib>
#include <functional>
#include <map>
#include <regex>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/store/rules/CompiledBody.hpp"
#include "drift/dd/store/rules/Extension.hpp"
#include "drift/dd/store/rules/Facts.hpp"
#include "drift/dd/store/rules/Formula.hpp"
#include "drift/dd/store/rules/Names.hpp"
#include "drift/dd/store/rules/Resolver.hpp"
#include "drift/dd/store/rules/Search.hpp"
#include "drift/dd/store/rules/Texts.hpp"
#include "drift/dd/store/rules/Variables.hpp"

namespace drift {
namespace dd {
namespace store {
namespace rules {

/// Answers a body over the facts as ds's check::Solver does: every binding of its variables that makes each literal
/// true, the most bound ready literal next, each literal's answers in the order the facts give them, so the first
/// answer is ds's first (the witness of a broken never). Where the answers are a set, the cheapest ready literal next,
/// one answer for each tuple a definition keeps, and a recursive pass reading what the pass before found (DS-1015).
class Solver {
 public:
  using Bindings = Variables::Bindings;

  /// `derived`: what each definition holds for, by its id, as computed so far.
  Solver(const Facts& facts, const Resolver& resolver, Texts& texts, const std::map<std::string, Extension>& derived)
      : facts_(facts), resolver_(resolver), texts_(texts), derived_(derived) {}

  /// Every answer of `body`, a body of the formula `owner`, that extends `bindings`; `first` stops at the first.
  /// `selective`: the order of the answers is free, so the cheapest ready literal goes next.
  std::vector<Bindings> solve(const std::string& owner, const std::vector<Literal>& body, const Variables& variables,
                              const Bindings& bindings, bool first, bool selective = false) {
    std::vector<Bindings> out;
    std::vector<bool> done(body.size(), false);
    Bindings work = bindings;
    Search search{body, compiled(owner, body, variables), done, work, first, out, selective};
    from(search);
    return out;
  }
  /// The answers of a definition's case, one for each tuple of the `slots` (its parameters), in no order that matters;
  /// `fresh`, in a recursive pass, the call that reads only what the pass before found.
  std::vector<Bindings> solveDistinct(const std::string& owner, const std::vector<Literal>& body, const Variables& variables,
                                      const std::vector<int>& slots, const FreshRows* fresh) {
    std::vector<Bindings> out;
    DistinctAnswers distinct(slots);
    std::vector<bool> done(body.size(), false);
    Bindings work(variables.size(), nullptr);
    Search search{body, compiled(owner, body, variables), done, work, false, out, true, &distinct, fresh};
    from(search);
    return out;
  }
  /// How many steps its solves have taken: a body looked at for its next literal, or a candidate tried for a literal.
  std::size_t steps() const { return steps_; }

  /// A number written as such, read whole.
  static bool number(const std::string& text, double& out) {
    if (text.empty()) return false;
    char* end = nullptr;
    out = std::strtod(text.c_str(), &end);
    return end == text.c_str() + text.size();
  }
  /// How a field's text reads in a comparison: a number as it is, any other text in quotes.
  static std::string asCompared(const std::string& field) {
    double ignored = 0;
    return number(field, ignored) ? field : "\"" + field + "\"";
  }
  /// Whether a literal only tests what is bound: a comparison other than =, a match, a flag.
  static bool compares(const Literal& l) { return l.form == Literal::Form::Flag || (l.form == Literal::Form::Compare && l.word != "="); }

 private:
  using Next = std::function<bool()>;

  // a body compiled once and kept by its address; what is kept there answers only for the body it was compiled from,
  // since a formula freed leaves its address to the next (DS-1113): another body there is compiled again in its place
  const CompiledBody& compiled(const std::string& owner, const std::vector<Literal>& body, const Variables& variables) {
    const auto it = compiled_.find(&body);
    if (it != compiled_.end() && compiledFrom(it->second, owner, body, variables)) return it->second;
    CompiledBody c;
    c.owner = owner;
    c.body = body;
    for (const Literal& l : body) {
      std::vector<int> slots;
      std::vector<const std::string*> constants;
      for (const Term& t : l.terms) {
        slots.push_back(t.variable ? variables.slotOf(t.name()) : -1);
        constants.push_back(!t.variable && !t.value() ? texts_.text(resolver_.resolve(t.text, Names::outer(owner))) : nullptr);
      }
      c.slots.push_back(std::move(slots));
      c.constants.push_back(std::move(constants));
      const bool matches = l.form == Literal::Form::Compare && l.word == "matches" && l.terms.size() > 1;
      c.patterned.push_back(matches);
      c.patterns.push_back(matches ? pattern(l.terms[1].text) : std::regex());
      c.calls.push_back(l.form == Literal::Form::Call ? resolver_.resolve(l.word, Names::outer(owner)) : std::string());
    }
    return compiled_.insert_or_assign(&body, std::move(c)).first->second;
  }

  // whether `c` was compiled from this body: what compiled() reads of it, the same (each variable at the same slot)
  static bool compiledFrom(const CompiledBody& c, const std::string& owner, const std::vector<Literal>& body, const Variables& variables) {
    if (c.owner != owner || c.body.size() != body.size()) return false;
    for (std::size_t i = 0; i < body.size(); ++i) {
      const Literal& was = c.body[i];
      const Literal& is = body[i];
      if (was.form != is.form || was.word != is.word || was.terms.size() != is.terms.size()) return false;
      for (std::size_t k = 0; k < is.terms.size(); ++k) {
        const Term& w = was.terms[k];
        const Term& t = is.terms[k];
        if (w.form != t.form || w.variable != t.variable || w.text != t.text || w.of != t.of) return false;
        if (c.slots[i][k] != (t.variable ? variables.slotOf(t.name()) : -1)) return false;
      }
    }
    return true;
  }

  static std::regex pattern(const std::string& written) {
    try {
      return std::regex(written.size() >= 2 ? written.substr(1, written.size() - 2) : written, std::regex::ECMAScript);
    } catch (const std::regex_error&) {
      return std::regex();  // the validator says E-RULE-PATTERN: the rule is not evaluated
    }
  }

  // the answers of what is left of the body: the most bound ready literal next, its answers bound, continued, undone
  bool from(Search& s) {
    ++steps_;
    if (s.first && !s.out.empty()) return false;
    if (s.distinct && s.distinct->answered(s.bindings)) return true;  // another way to an answer kept already
    const int best = next(s);
    if (best < 0) return ended(s);
    const auto at = static_cast<std::size_t>(best);
    s.done[at] = true;
    const bool go = s.body[at].negated ? refuted(s, at) : walked(s, at);
    s.done[at] = false;
    return go;
  }

  // every literal done: the binding is an answer, unless one with its slots is kept already
  bool ended(Search& s) {
    if (std::find(s.done.begin(), s.done.end(), false) == s.done.end() && (!s.distinct || s.distinct->keep(s.bindings)))
      s.out.push_back(s.bindings);
    return !(s.first && !s.out.empty());
  }

  // a negation: one answer of its literal is enough to know the rest of the body has none here
  bool refuted(Search& s, std::size_t at) {
    bool any = false;
    answers(s, at, [&any]() {
      any = true;
      return false;
    });
    return any || from(s);
  }

  // each answer of the literal, the rest of the body continued from it; once the slots that tell answers apart are bound
  // and answered, no other way to that answer is walked
  bool walked(Search& s, std::size_t at) {
    // the search, and whether it may stop and does: two captures, so the continuation stays in std::function's own
    // storage and a walk allocates nothing (DS-1165)
    std::pair<Search*, std::pair<bool, bool>> walk{&s, {s.distinct && s.distinct->bound(s.bindings), false}};
    const bool go = answers(s, at, [this, &walk]() {
      Search& in = *walk.first;
      const bool on = from(in);
      walk.second.second = walk.second.first && in.distinct->answered(in.bindings);
      return on && !walk.second.second;
    });
    return go || walk.second.second;  // this walk has what it was for; the one around it goes on
  }

  // the ready literal to answer next: a recursive pass's fresh call first; else the cheapest where the order is free,
  // the most bound where it is not, the first written of equals
  int next(Search& s) {
    int best = -1;
    std::size_t bestCost = 0;
    for (std::size_t i = 0; i < s.body.size(); ++i) {
      if (s.done[i] || !ready(s.body[i], s.compiled.slots[i], s.bindings)) continue;
      if (s.fresh && s.fresh->literal == i) return static_cast<int>(i);
      const std::size_t cost = s.selective ? extent(s, i) : unknown(s, i);
      if (best < 0 || cost < bestCost) {
        best = static_cast<int>(i);
        bestCost = cost;
      }
    }
    return best;
  }

  // the fewer of its terms are bound, the later a literal comes where the order is not free; a negation after all
  std::size_t unknown(const Search& s, std::size_t i) const {
    static constexpr std::size_t kAll = 1u << 20;
    const Literal& l = s.body[i];
    std::size_t known = 0;
    for (std::size_t k = 0; k < l.terms.size(); ++k) known += this->known(l.terms[k], s.compiled.slots[i][k], s.bindings);
    if (l.negated) known += l.terms.size() + 1;
    return kAll - known;
  }

  static constexpr std::size_t kUncounted = static_cast<std::size_t>(-1) / 2;
  static constexpr std::size_t kLookup = 2;

  // how many answers a literal makes from what is bound, as ds weighs it: a test none beyond what it keeps, a lookup a
  // few, a walk all it walks
  std::size_t extent(Search& s, std::size_t at) {
    const Literal& l = s.body[at];
    if (l.form == Literal::Form::Compare && l.word == "matches") return 1;  // a test, but a pattern costs more than a lookup
    if (l.negated) return 1;                                                 // a test that answers a body of its own
    if (l.form == Literal::Form::Compare || compares(l)) return 0;
    std::size_t known = 0;
    for (std::size_t k = 0; k < l.terms.size(); ++k) known += this->known(l.terms[k], s.compiled.slots[at][k], s.bindings);
    if (known == l.terms.size()) return 0;
    return generates(s, at, known);
  }

  // what a literal that binds something walks: a lookup from a bound end, else every pair, member, tuple or held thing
  std::size_t generates(Search& s, std::size_t at, std::size_t known) {
    const Literal& l = s.body[at];
    switch (l.form) {
      case Literal::Form::Relation: return known > 0 ? kLookup : facts_.pairs(l.word);
      case Literal::Form::Kind: return facts_.count(l.word);
      case Literal::Form::Call: {
        if (known > 0) return kLookup;
        const auto found = derived_.find(s.compiled.calls[at]);
        return found == derived_.end() ? 0 : found->second.size();
      }
      case Literal::Form::In: {
        if (term(s, at, 0)) return 8;  // what holds a: as deep as the boxes go
        const std::string* box = l.terms.size() > 1 && l.terms[1].form == Term::Form::Name ? term(s, at, 1) : nullptr;
        return box ? facts_.heldCount(*box) : kUncounted;
      }
      default: return kUncounted;
    }
  }

  static std::size_t known(const Term& t, int slot, const Bindings& b) { return (!t.variable || (slot >= 0 && b[slot])) ? 1 : 0; }

  // a negation or a test needs every term; name(x) and x.field wait for x; in and = one side; the rest generate
  static bool ready(const Literal& l, const std::vector<int>& slots, const Bindings& b) {
    const std::size_t n = l.terms.size();
    if (l.negated || compares(l)) {
      for (std::size_t i = 0; i < n; ++i)
        if (!known(l.terms[i], slots[i], b)) return false;
      return true;
    }
    for (std::size_t i = 0; i < n; ++i)
      if ((l.terms[i].form == Term::Form::Field || l.terms[i].form == Term::Form::Property) && !known(l.terms[i], slots[i], b)) return false;
    if (l.form == Literal::Form::In || (l.form == Literal::Form::Compare && l.word == "=")) {
      for (std::size_t i = 0; i < n; ++i)
        if (known(l.terms[i], slots[i], b)) return true;
      return false;
    }
    return true;
  }

  // what a term stands for under the bindings: a value as written, a bound variable or what it reads, a constant
  const std::string* value(const Term& t, int slot, const std::string* constant, const Bindings& b) {
    if (t.value()) return texts_.text(t.name());
    if (!t.variable) return constant;
    if (slot < 0 || !b[slot]) return nullptr;
    if (t.form == Term::Form::Field) return texts_.text(asCompared(facts_.fieldOf(*b[slot], t.member)));
    if (t.form == Term::Form::Property) return texts_.text(asCompared(facts_.propertyOf(*b[slot], t.member)));
    return b[slot];
  }

  bool unify(const Term& t, int slot, const std::string* constant, const std::string* entity, Bindings& b) {
    if (const std::string* have = value(t, slot, constant, b)) return have == entity;
    b[slot] = entity;
    return true;
  }

  // one answer offered: the terms given unified, `next` continued, the slots it bound undone
  bool offer(Search& s, std::size_t at, const std::vector<std::pair<std::size_t, const std::string*>>& given, const Next& next) {
    ++steps_;
    const Literal& l = s.body[at];
    static constexpr std::size_t kInline = 8;
    int local[kInline];
    std::vector<int> spilled;  // a literal of more terms than kInline: rare; the rest allocate nothing (DS-1165)
    int* touched = local;
    if (given.size() > kInline) {
      spilled.resize(given.size());
      touched = spilled.data();
    }
    std::size_t bound = 0;
    bool fits = true;
    for (const auto& g : given) {
      const Term& t = l.terms[g.first];
      const int slot = s.compiled.slots[at][g.first];
      const bool open = t.variable && t.form == Term::Form::Name && slot >= 0 && !s.bindings[slot];
      if (!unify(t, slot, s.compiled.constants[at][g.first], g.second, s.bindings)) {
        fits = false;
        break;
      }
      if (open && s.bindings[slot]) touched[bound++] = slot;
    }
    const bool go = fits ? next() : true;
    for (std::size_t k = 0; k < bound; ++k) s.bindings[touched[k]] = nullptr;
    return go;
  }

  const std::string* term(Search& s, std::size_t at, std::size_t i) {
    const Literal& l = s.body[at];
    return i < l.terms.size() ? value(l.terms[i], s.compiled.slots[at][i], s.compiled.constants[at][i], s.bindings) : nullptr;
  }

  bool answers(Search& s, std::size_t at, const Next& next) {
    const Literal& l = s.body[at];
    switch (l.form) {
      case Literal::Form::Relation: return relation(s, at, next);
      case Literal::Form::Kind: return kind(s, at, next);
      case Literal::Form::In: return in(s, at, next);
      case Literal::Form::Compare: return compare(s, at, next);
      case Literal::Form::Flag: {
        const std::string* a = term(s, at, 0);
        return !(a && facts_.flagged(*a, l.word)) || next();
      }
      case Literal::Form::Call: return call(s, at, next);
      default: return arg(s, at, next);
    }
  }

  using Fixed = std::vector<std::pair<std::size_t, const std::string*>>;

  // each tuple the definition holds for, in the order of its names, that agrees with what is bound: what the bindings
  // fix tested before anything is offered, and a fixed first argument visiting only the tuples that begin with it, in
  // the order a full pass meets them (ds's DS-338). A recursive pass's fresh call reads what the pass before found;
  // another of its calls with a fixed argument reads the tuples listed with it, the fewest (ds's REQ-00755-1)
  bool call(Search& s, std::size_t at, const Next& next) {
    const Literal& l = s.body[at];
    const auto found = derived_.find(s.compiled.calls[at]);
    if (found == derived_.end()) return true;
    const Extension& ext = found->second;
    if (ext.size() > 0 && ext.arity() != l.terms.size()) return true;
    Fixed fixed;
    for (std::size_t i = 0; i < l.terms.size(); ++i)
      if (const std::string* v = term(s, at, i)) fixed.push_back({i, v});
    if (s.fresh && s.fresh->literal == at && !l.negated) return fresh(s, at, ext, fixed, next);
    const bool byFirst = !fixed.empty() && fixed.front().first == 0;
    if (s.fresh && !byFirst && !l.negated && !fixed.empty()) return listed(s, at, ext, fixed, next);
    if (byFirst) return beginning(s, at, ext, fixed, next);
    for (const Extension::Tuple& tuple : ext.rows())
      if (!tried(s, at, tuple, fixed, next)) return false;
    return true;
  }

  bool fresh(Search& s, std::size_t at, const Extension& ext, const Fixed& fixed, const Next& next) {
    for (std::size_t k = s.fresh->from; k < s.fresh->to; ++k)
      if (!tried(s, at, ext.inserted(k), fixed, next)) return false;
    return true;
  }

  bool listed(Search& s, std::size_t at, const Extension& ext, const Fixed& fixed, const Next& next) {
    const std::vector<std::size_t>* fewest = nullptr;
    for (const auto& f : fixed) {
      const std::vector<std::size_t>& rows = ext.with(f.first, *f.second);
      if (!fewest || rows.size() < fewest->size()) fewest = &rows;
    }
    for (const std::size_t k : *fewest)
      if (!tried(s, at, ext.inserted(k), fixed, next)) return false;
    return true;
  }

  bool beginning(Search& s, std::size_t at, const Extension& ext, const Fixed& fixed, const Next& next) {
    const std::string& first = *fixed.front().second;
    for (auto it = ext.lowerBound(first); it != ext.rows().end() && it->front() == first; ++it)
      if (!tried(s, at, *it, fixed, next)) return false;
    return true;
  }

  // a tuple offered when it agrees with what is fixed
  bool tried(Search& s, std::size_t at, const Extension::Tuple& tuple, const Fixed& fixed, const Next& next) {
    for (const auto& f : fixed)
      if (tuple[f.first] != *f.second) {
        ++steps_;
        return true;
      }
    Fixed given;
    for (std::size_t i = 0; i < tuple.size(); ++i) given.push_back({i, texts_.text(tuple[i])});
    return offer(s, at, given, next);
  }

  // arg(k, p, v): the value a call passes to the parameter named, when it is a value as written (a number, a string)
  bool arg(Search& s, std::size_t at, const Next& next) {
    const Literal& l = s.body[at];
    const std::string* a = term(s, at, 0);
    const std::vector<std::string> calls = a ? std::vector<std::string>{*a} : facts_.members("message");
    for (const std::string& call : calls)
      for (const auto& passed : facts_.argsTo(call))
        if (passed.first == l.word && written(passed.second))
          if (!offer(s, at, {{0, texts_.text(call)}, {1, texts_.text(passed.second)}}, next)) return false;
    return true;
  }

  static bool written(const std::string& text) {
    double ignored = 0;
    return number(text, ignored) || (text.size() >= 2 && text.front() == '"' && text.back() == '"');
  }

  bool relation(Search& s, std::size_t at, const Next& next) {
    const std::string& r = s.body[at].word;
    const std::string* a = term(s, at, 0);
    const std::string* z = term(s, at, 1);
    if (a) {
      for (const std::string& to : facts_.targets(r, *a))
        if (!offer(s, at, {{1, texts_.text(to)}}, next)) return false;
    } else if (z) {
      for (const std::string& from : facts_.sources(r, *z))
        if (!offer(s, at, {{0, texts_.text(from)}}, next)) return false;
    } else {
      for (const std::string& from : facts_.holdersOf(r))
        for (const std::string& to : facts_.targets(r, from))
          if (!offer(s, at, {{0, texts_.text(from)}, {1, texts_.text(to)}}, next)) return false;
    }
    return true;
  }

  bool kind(Search& s, std::size_t at, const Next& next) {
    const std::string& k = s.body[at].word;
    if (const std::string* a = term(s, at, 0)) return !(facts_.declared(*a) && facts_.kindOf(*a) == k) || next();
    for (const std::string& id : facts_.members(k))
      if (!offer(s, at, {{0, texts_.text(id)}}, next)) return false;
    return true;
  }

  // what holds a, outward; else what z holds, inward, as ds walks it
  bool in(Search& s, std::size_t at, const Next& next) {
    if (const std::string* a = term(s, at, 0)) {
      for (std::string up = facts_.parentOf(*a); !up.empty(); up = facts_.parentOf(up))
        if (!offer(s, at, {{1, texts_.text(up)}}, next)) return false;
      return true;
    }
    const std::string* z = term(s, at, 1);
    std::vector<std::string> stack{z ? *z : std::string()};
    while (!stack.empty()) {
      const std::string box = stack.back();
      stack.pop_back();
      if (box.empty()) continue;
      for (const std::string& kid : facts_.children(box)) {
        if (!offer(s, at, {{0, texts_.text(kid)}}, next)) return false;
        stack.push_back(kid);
      }
    }
    return true;
  }

  bool compare(Search& s, std::size_t at, const Next& next) {
    const Literal& l = s.body[at];
    const std::string* a = term(s, at, 0);
    const std::string* z = term(s, at, 1);
    const std::string* empty = texts_.text("");
    if (l.word == "matches") {
      if (!a || !s.compiled.patterned[at]) return true;
      const bool quoted = a->size() >= 2 && a->front() == '"' && a->back() == '"';
      const std::string subject = quoted ? a->substr(1, a->size() - 2) : *a;
      return !std::regex_search(subject, s.compiled.patterns[at]) || next();
    }
    if (l.word != "=") return !holds(l.word, a ? *a : *empty, z ? *z : *empty) || next();
    if (a && z) return !holds("=", *a, *z) || next();
    if (a) return offer(s, at, {{1, a}}, next);
    return offer(s, at, {{0, z ? z : empty}}, next);
  }

  static bool holds(const std::string& op, const std::string& a, const std::string& z) {
    double x = 0, y = 0;
    const bool numbers = number(a, x) && number(z, y);
    if (op == "=") return numbers ? x == y : a == z;
    if (op == "!=") return numbers ? x != y : a != z;
    if (op == "<") return numbers && x < y;
    if (op == "<=") return numbers && x <= y;
    if (op == ">") return numbers && x > y;
    return op == ">=" && numbers && x >= y;
  }

  const Facts& facts_;
  const Resolver& resolver_;
  Texts& texts_;
  const std::map<std::string, Extension>& derived_;
  std::map<const void*, CompiledBody> compiled_;  ///< by the body's address, each kept with the body it was compiled from
  std::size_t steps_ = 0;                         ///< counted, never read by a solve
};

}  // namespace rules
}  // namespace store
}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_STORE_RULES_SOLVER_HPP
