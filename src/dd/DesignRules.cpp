#include "drift/dd/DesignRules.hpp"

#include <algorithm>
#include <array>
#include <tuple>
#include <utility>

#include "drift/core/finding/Catalogue.hpp"
#include "drift/core/finding/CodeId.hpp"
#include "drift/core/rules/Evaluator.hpp"
#include "drift/core/rules/Facts.hpp"
#include "drift/core/text/Text.hpp"
#include "drift/dd/DesignLanguage.hpp"
#include "drift/dd/MetadomainRules.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"
#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

namespace rules = drift::core::rules;
namespace finding = drift::core::finding;

finding::Catalogue<finding::CodeId> DesignRules::catalogue() {
  std::vector<finding::CodeRow<finding::CodeId>> rows;
  for (std::size_t i = 0; i < rules::kRuleCodes; ++i) {
    const bool warns = i >= static_cast<std::size_t>(rules::RuleCode::BrokenWarning);
    rows.push_back({finding::CodeId(i), std::to_string(i), finding::SeverityId(warns ? 1 : 0), "", ""});
  }
  return {std::move(rows), finding::SeverityTable({{"error", true, false, "error"}, {"warning", false, false, "warning"}})};
}

std::array<finding::CodeId, rules::kRuleCodes> DesignRules::codes() {
  using C = finding::CodeId;
  return {C(0), C(1), C(2), C(3), C(4), C(5), C(6), C(7), C(8)};
}

bool DesignRules::nearlyThe(const std::string& a, const std::string& b) {  // one letter added, dropped or changed
  if (a.size() < 4 || a.size() > b.size() + 1 || b.size() > a.size() + 1) return false;
  std::size_t from = 0;
  while (from < a.size() && from < b.size() && a[from] == b[from]) ++from;
  std::size_t x = a.size();
  std::size_t y = b.size();
  while (x > from && y > from && a[x - 1] == b[y - 1]) --x, --y;
  return x - from <= 1 && y - from <= 1;
}

/// A definition as its reader writes it: its identity without the domain and the word.
std::string DesignRules::unprefixed(std::string text) {
  static const std::string kWord = ":definition:";
  for (std::size_t at = text.find(kWord); at != std::string::npos; at = text.find(kWord)) {
    const std::size_t begin = text.find_last_of(" '(", at);
    text.erase(begin + 1, at + kWord.size() - begin - 1);
  }
  return text;
}

std::vector<ToldRule> DesignRules::metadomain(const Json& document) {
  return over(document, metadomainRules());
}

std::vector<std::string> DesignRules::warned(const Json& document) {
  std::vector<std::string> warnings;
  std::string refused;
  for (const ToldRule& told : metadomain(document)) {
    if (told.fails)
      refused += (refused.empty() ? "" : "\n") + told.text;
    else
      warnings.push_back(told.text);
  }
  if (!refused.empty()) throw ReadError(refused);
  return warnings;
}

const Json& DesignRules::metadomainRules() {
  static const Json kRules = Reader::documentOf({{"rules.dd", kMetadomainRules}}, true);
  return kRules;
}

std::vector<DecidedRule> DesignRules::decided(const Json& document) {
  std::vector<DecidedRule> out;
  decided(document, document, out);
  decided(document, metadomainRules(), out);
  return out;
}

void DesignRules::decided(const Json& document, const Json& from, std::vector<DecidedRule>& out) {
  static const std::string kSpeaks = "~speaks";  // beside each rule, one that all it speaks of breaks: its for and its where alone
  std::map<std::string, std::size_t> at;
  std::vector<WrittenRule> written;
  for (const Json& domain : SceneFacts::list(from, "domains"))
    for (const Json& rule : SceneFacts::list(domain, "rules")) {
      std::set<std::string> variables;
      for (const Json& r : SceneFacts::list(rule, "for")) variables.insert(SceneFacts::text(r, "var"));
      written.push_back({SceneFacts::text(domain, "name"), &rule, "rule " + SceneFacts::text(rule, "name"), std::move(variables)});
    }
  if (written.empty()) return;

  DesignFacts design(document);
  std::vector<ToldRule> told;
  std::map<std::string, rules::Formula> formulas;
  std::map<std::string, std::pair<std::size_t, WrittenRule>> byId;
  for (const WrittenRule& rule : written) {
    const std::string id = design.rule(rule.domain, *rule.written);
    at[id] = out.size();
    out.push_back({rule.domain, *rule.written, true, {}, {}});
    formulas[id] = formula(rule, design, told);
    byId.emplace(id, std::make_pair(byId.size(), rule));
    applied(from, rule.domain, rules::Formula(formulas[id]), design, formulas, byId, told);
    Json beside = *rule.written;
    beside["name"] = SceneFacts::text(beside, "name") + kSpeaks;
    rules::Formula speaks = formulas[id];
    rules::Literal same;
    same.form = rules::LiteralForm::Equal;
    same.terms = {{speaks.ranges.front().variable, rules::TermKind::Variable}, {speaks.ranges.front().variable, rules::TermKind::Variable}};
    same.location = speaks.ranges.front().location;
    speaks.never = true;
    speaks.claims = {{same}};
    formulas[design.rule(rule.domain, beside)] = std::move(speaks);
  }
  rules::Facts facts(design.facts(), DesignFacts::words());
  facts.callbacks({[](const std::string&) { return true; }});
  const DesignLanguage language;
  const DesignNames names(design);
  const DesignPlaces places(design);
  DesignOutput output;
  const auto rows = catalogue();
  const rules::Checks<finding::CodeId> checks(rows, codes());
  rules::Evaluator<rules::Facts, finding::CodeId> evaluator(language, names, places, facts, formulas, checks, output, "@call", true);
  for (const finding::Finding& f : evaluator.run()) {
    const std::size_t code = std::stoul(f.code);
    const auto rule = at.find(f.subject);
    if (rule != at.end() && rows.severityOf(f.severity).fails && code != static_cast<std::size_t>(rules::RuleCode::Broken)) out[rule->second].decided = false;
  }
  for (const auto& [id, breach] : output.breaches) {
    const std::string& subject = breach.bindings.front().second;
    const std::string box = design.box(subject);
    const auto rule = at.find(id);
    if (rule == at.end()) {
      std::vector<std::string>& speaks = out[at.at(id.substr(0, id.size() - kSpeaks.size()))].speaks;
      if (!box.empty() && std::find(speaks.begin(), speaks.end(), box) == speaks.end()) speaks.push_back(box);
      continue;
    }
    DesignBreach one{subject, box, {}, design.location(subject)};
    const std::string domain = subject.substr(0, subject.find(':'));
    for (const auto* pairs : {&breach.bindings, &breach.witness})
      for (const auto& [variable, value] : *pairs) one.bindings.emplace_back(variable, design.said(value, domain));
    out[rule->second].breaches.push_back(std::move(one));
  }
}

std::vector<ToldRule> DesignRules::own(const Json& document) { return over(document, document); }

std::vector<ToldRule> DesignRules::over(const Json& document, const Json& from) {
  std::vector<ToldRule> out;
  std::vector<WrittenRule> written;
  for (const Json& domain : SceneFacts::list(from, "domains"))
    for (const Json& rule : SceneFacts::list(domain, "rules")) {
      std::set<std::string> variables;
      for (const Json& r : SceneFacts::list(rule, "for")) variables.insert(SceneFacts::text(r, "var"));
      written.push_back({SceneFacts::text(domain, "name"), &rule, "rule " + SceneFacts::text(rule, "name"), std::move(variables)});
    }
  if (written.empty()) return out;

  DesignFacts design(document);
  std::map<std::string, rules::Formula> formulas;
  std::map<std::string, std::pair<std::size_t, WrittenRule>> byId;
  for (const WrittenRule& rule : written) {
    const std::string id = design.rule(rule.domain, *rule.written);
    formulas[id] = formula(rule, design, out);
    byId.emplace(id, std::make_pair(byId.size(), rule));
    applied(from, rule.domain, rules::Formula(formulas[id]), design, formulas, byId, out);
  }
  rules::Facts facts(design.facts(), DesignFacts::words());
  facts.callbacks({[](const std::string&) { return true; }});
  const DesignLanguage language;
  const DesignNames names(design);
  const DesignPlaces places(design);
  DesignOutput output;
  const auto rows = catalogue();
  const rules::Checks<finding::CodeId> checks(rows, codes());
  rules::Evaluator<rules::Facts, finding::CodeId> evaluator(language, names, places, facts, formulas, checks, output, "@call", true);
  for (const finding::Finding& f : evaluator.run()) {
    const std::size_t code = std::stoul(f.code);
    if (code == static_cast<std::size_t>(rules::RuleCode::Broken) || code == static_cast<std::size_t>(rules::RuleCode::BrokenWarning)) continue;
    const WrittenRule& rule = byId.at(f.subject).second;
    const std::string what = f.message.compare(0, f.subject.size(), f.subject) == 0 ? f.message.substr(f.subject.size()) : " " + f.message;
    out.push_back({rows.severityOf(f.severity).fails, place(f.location) + rule.said + unprefixed(what)});
  }

  struct Broken {
    std::size_t subject;
    std::size_t rule;
    ToldRule told;
  };
  std::vector<Broken> broken;
  for (const auto& [id, breach] : output.breaches) {
    const auto& [order, rule] = byId.at(id);
    const std::string& subject = breach.bindings.front().second;
    const std::string domain = subject.substr(0, subject.find(':'));
    std::string bound;
    for (const auto* pairs : {&breach.bindings, &breach.witness})
      for (const auto& [variable, value] : *pairs)
        if (value != subject) bound += (bound.empty() ? " (" : ", ") + variable + " = " + design.said(value, domain);
    const std::string title = SceneFacts::text(*rule.written, "title");
    const std::string kind = design.kindSaid(subject);
    broken.push_back({design.order(subject), order,
                      {SceneFacts::text(*rule.written, "severity") != "warning",
                       place(design.location(subject)) + kind + " " + design.said(subject, domain) + " breaks rule " +
                           SceneFacts::text(*rule.written, "name") + (title.empty() ? "" : ": " + title) + (bound.empty() ? "" : bound + ")")}});
  }
  std::stable_sort(broken.begin(), broken.end(),
                   [](const Broken& a, const Broken& b) { return std::tie(a.subject, a.rule) < std::tie(b.subject, b.rule); });
  for (Broken& b : broken) out.push_back(std::move(b.told));
  return out;
}

void DesignRules::applied(const Json& from, const std::string& domain, const rules::Formula& formula, DesignFacts& design,
                          std::map<std::string, rules::Formula>& formulas, std::map<std::string, std::pair<std::size_t, WrittenRule>>& byId,
                          std::vector<ToldRule>& out_told) {
  std::vector<const std::vector<rules::Literal>*> bodies{&formula.where};
  for (const auto* parts : {&formula.claims, &formula.cases})
    for (const auto& body : *parts) bodies.push_back(&body);
  for (const auto* body : bodies)
    for (const rules::Literal& l : *body) {
      if (l.form != rules::LiteralForm::Call || formulas.count(l.name)) continue;
      for (const Json& d : SceneFacts::list(from, "domains"))
        for (const Json& written : SceneFacts::list(d, "definitions")) {
          const std::string name = SceneFacts::text(written, "name");
          if (SceneFacts::text(d, "name") != domain || l.name != domain + ":definition:" + name) continue;
          const auto parameters = written.at("parameters").get<std::vector<std::string>>();
          const WrittenRule one{domain, &written, "definition " + name, {parameters.begin(), parameters.end()}};
          design.definition(domain, written);
          rules::Formula stated;
          stated.of = rules::FormulaOf::Definition;
          stated.parameters = parameters;
          for (const Json& body_ : written.at("if")) stated.cases.push_back(literals(body_, one, design, out_told));
          formulas[l.name] = stated;
          byId.emplace(l.name, std::make_pair(byId.size(), one));
          applied(from, domain, stated, design, formulas, byId, out_told);
        }
    }
}

rules::Formula DesignRules::formula(const WrittenRule& rule, const DesignFacts& facts, std::vector<ToldRule>& out_told) {
  const Json& written = *rule.written;
  rules::Formula out;
  finding::Location at;
  if (written.contains("location")) at = {SceneFacts::text(written.at("location"), "file"), written.at("location").value("line", 1), 1};
  for (const Json& r : written.at("for")) {
    rules::Range range{r.at("kinds").get<std::vector<std::string>>(), SceneFacts::text(r, "var"), SceneFacts::text(r, "in"), at};
    if (!range.scope.empty()) {
      const std::string named = facts.named(range.scope, rule.domain, written.value("modules", std::vector<std::string>()), false);
      if (!named.empty()) range.scope = named;  // else as written: the evaluator says nothing declares it
    }
    out.ranges.push_back(std::move(range));
  }
  out.where = literals(written.value("where", Json::array()), rule, facts, out_told);
  out.never = written.contains("never");
  out.claims.push_back(literals(written.at(out.never ? "never" : "holds"), rule, facts, out_told));
  return out;
}

std::vector<rules::Literal> DesignRules::literals(const Json& written, const WrittenRule& rule, const DesignFacts& facts, std::vector<ToldRule>& out_told) {
  using Form = rules::LiteralForm;
  static const std::map<std::string, Form> kOperators = {{"=", Form::Equal},      {"!=", Form::NotEqual}, {"<", Form::Less},
                                                         {"<=", Form::LessEqual}, {">", Form::Greater},   {">=", Form::GreaterEqual},
                                                         {"matches", Form::Matches}};
  std::vector<rules::Literal> out;
  for (const Json& l : written) {
    rules::Literal one;
    one.negated = l.value("not", false);
    one.location = {rule.written->contains("location") ? SceneFacts::text(rule.written->at("location"), "file") : "", l.value("line", 1), 1};
    if (l.contains("relation")) {
      one.form = Form::Relation;
      one.name = SceneFacts::text(l, "relation");
    } else if (l.contains("is")) {
      one.name = SceneFacts::text(l, "is");
      one.form = DesignLanguage::flags().count(one.name) ? Form::Flag : Form::Kind;
    } else if (l.contains("call")) {
      one.form = Form::Call;
      one.name = rule.domain + ":definition:" + SceneFacts::text(l, "call");
    } else if (l.contains("op")) {
      one.form = kOperators.at(SceneFacts::text(l, "op"));
    } else {
      one.form = Form::In;
    }
    const Json& terms = l.at("terms");
    for (std::size_t i = 0; i < terms.size(); ++i)
      one.terms.push_back(term(terms[i], one.name == "tagged" && i == 1, rule, facts, one.location.line, out_told));
    out.push_back(std::move(one));
  }
  return out;
}

rules::Term DesignRules::term(const Json& written, bool tag, const WrittenRule& rule, const DesignFacts& facts, int line, std::vector<ToldRule>& out_told) {
  using Kind = rules::TermKind;
  if (written.contains("value")) return {SceneFacts::text(written, "value"), Kind::Value};
  if (written.contains("property")) return {SceneFacts::text(written, "of"), Kind::Variable, "", SceneFacts::text(written, "property")};
  const std::string name = SceneFacts::text(written, "name");
  const std::vector<std::string> modules = rule.written->value("modules", std::vector<std::string>());
  const std::size_t dot = name.find('.');
  const std::string head = name.substr(0, dot);
  if (rule.variables.count(head)) return {head, Kind::Variable, dot == std::string::npos ? "" : name.substr(dot + 1)};
  const std::string named = facts.named(name, rule.domain, modules, tag);
  if (!named.empty()) return {named, Kind::Entity};
  if (name.find(':') != std::string::npos || (dot != std::string::npos && !facts.named(head, rule.domain, modules, false).empty()))
    return {name, Kind::Entity};  // a path nothing declares: the evaluator says so
  for (const std::string& known : facts.names())
    if (dot == std::string::npos && nearlyThe(name, known)) {
      const std::string file = rule.written->contains("location") ? SceneFacts::text(rule.written->at("location"), "file") : "";
      out_told.push_back({false, place({file, line, 1}) + rule.said + " reads " + name +
                                     " as a variable, as nothing is named so; is it " + known + "?"});
    }
  return {head, Kind::Variable, dot == std::string::npos ? "" : name.substr(dot + 1)};
}

std::string DesignRules::place(const finding::Location& at) { return at.file.empty() ? "" : at.file + ":" + std::to_string(at.line) + ": "; }

}  // namespace dd
}  // namespace drift
