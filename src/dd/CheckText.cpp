#include "drift/dd/CheckText.hpp"

#include "drift/dd/SceneFacts.hpp"

namespace drift {
namespace dd {

std::vector<std::pair<std::string, std::string>> CheckText::lines(const Json& check) {
  std::vector<std::pair<std::string, std::string>> out;
  if (check.contains("clauses")) {  // as its .dd writes them; its code, its fix and its note are told apart (DS-1379)
    for (const Json& clause : check.at("clauses")) {
      const std::string word = clause.at(0).get<std::string>();
      if (word != "diagnostic" && word != "fix" && word != "note") out.emplace_back(word, clause.at(1).get<std::string>());
    }
    return out;
  }
  std::string bound;
  for (const Json& b : SceneFacts::list(check, "for")) bound += (bound.empty() ? "" : ", ") + binding(b);
  out.emplace_back("for", bound);
  if (check.contains("where")) out.emplace_back("where", expression(check.at("where")));
  if (check.contains("assert")) out.emplace_back(SceneFacts::text(check.at("assert"), "mode") == "never" ? "never" : "holds", expression(check.at("assert").at("expr")));
  if (check.contains("values"))
    for (const auto& [name, value] : check.at("values").items()) out.emplace_back("values", name + ": " + expression(value));
  if (check.contains("place")) out.emplace_back("place at", expression(check.at("place")));
  if (check.contains("binds")) {  // binds E, ...: the variables the finding binds besides its subject (DS-1126)
    std::string names;
    for (const Json& n : check.at("binds")) names += (names.empty() ? "" : ", ") + n.get<std::string>();
    out.emplace_back("binds", names);
  }
  out.emplace_back("message", SceneFacts::text(check, "message"));
  return out;
}

std::string CheckText::expression(const Json& e) {
  if (!e.is_object()) return e.dump();
  if (e.contains("path") && e.at("path").is_array()) {
    std::string out;
    for (const Json& p : e.at("path")) out += (out.empty() ? "" : ".") + (p.is_string() ? p.get<std::string>() : expression(p));
    return out;
  }
  if (e.contains("call")) return call(e);
  if (e.contains("op") && e.contains("e")) return e.at("op").get<std::string>() + " " + expression(e.at("e"));
  if (e.contains("op")) return expression(e.at("l")) + " " + e.at("op").get<std::string>() + " " + expression(e.at("r"));
  if (e.contains("lit")) return literal(e.at("lit"));
  if (e.contains("enum")) return e.at("enum").get<std::string>();
  if (e.contains("quant")) return quantifier(e);
  return e.dump();
}

std::string CheckText::binding(const Json& b) {
  const std::string var = SceneFacts::text(b, "var");
  if (b.contains("in")) return var + " in " + expression(b.at("in"));
  if (b.contains("cycles")) {
    const Json& c = b.at("cycles");
    return var + " in cycles of " + SceneFacts::text(c, "entity") + " by " + SceneFacts::text(c, "ref");
  }
  return SceneFacts::text(b, "entity") + " " + var;
}

std::string CheckText::literal(const Json& value) {
  if (value.is_string()) return "\"" + value.get<std::string>() + "\"";
  if (!value.is_array()) return value.dump();
  std::string out;
  for (const Json& v : value) out += (out.empty() ? "" : ", ") + (v.is_object() ? expression(v) : literal(v));
  return "[" + out + "]";
}

std::string CheckText::call(const Json& e) {
  std::string args;
  for (const Json& a : SceneFacts::list(e, "args")) args += (args.empty() ? "" : ", ") + expression(a);
  return e.at("call").get<std::string>() + "(" + args + ")";
}

std::string CheckText::quantifier(const Json& e) {
  const std::string over = e.contains("in") ? expression(e.at("in")) : SceneFacts::text(e, "entity");
  const std::string where = e.contains("where") ? " where " + expression(e.at("where")) : "";
  return e.at("quant").get<std::string>() + " " + SceneFacts::text(e, "var") + " in " + over + where;
}

}  // namespace dd
}  // namespace drift
