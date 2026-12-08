#include "drift/dd/Template.hpp"

#include "drift/dd/Absent.hpp"

namespace drift {
namespace dd {

std::string Template::plain(const std::string& text) {
  std::string out;
  for (std::size_t k = 0; k < text.size(); ++k) {
    out += text[k];
    if (text[k] == '}' && k + 1 < text.size() && text[k + 1] == '}') ++k;
  }
  return out;
}

std::string Template::fill(const std::string& written, int domain, int subject) const {
  std::string out;
  std::size_t p = 0;
  while (p < written.size()) {
    const std::size_t open = written.find('{', p);
    if (open == std::string::npos) break;
    if (open + 1 < written.size() && written[open + 1] == '{') {  // {{ is a literal brace
      out += plain(written.substr(p, open - p)) + "{";
      p = open + 2;
      continue;
    }
    const std::size_t close = written.find('}', open);
    if (close == std::string::npos) break;
    out += plain(written.substr(p, open - p));
    const std::string key = written.substr(open + 1, close - open - 1);
    std::string text;
    out += placeholder(key, domain, subject, text) ? text : "{" + key + "}";
    p = close + 1;
  }
  return out + plain(written.substr(p));
}

bool Template::placeholder(const std::string& key, int domain, int subject, std::string& out) const {
  try {
    const std::size_t dot = key.find('.');
    const std::string head = key.substr(0, dot);
    const Value* bound = ev_.val(head);
    if (bound && dot == std::string::npos) {
      out = ev_.text(*bound, domain);
      return true;
    }
    if (bound) {  // {t.to}: a field of a bound member (a record's, or a resolved target's attribute)
      out = ev_.text(ev_.path(Json::array({head, key.substr(dot + 1)})), domain);
      return true;
    }
    if (dot == std::string::npos) return bare(key, domain, subject, out);
    const int v = ev_.var(head);
    if (v < 0) return false;
    out = ev_.text(ev_.attributeValue(v, key.substr(dot + 1)), domain);
    return true;
  } catch (const Absent&) {
    out = "";
    return true;
  }
}

bool Template::bare(const std::string& key, int domain, int subject, std::string& out) const {
  const int v = ev_.var(key);
  if (v >= 0)
    out = ev_.workspace().display(v, domain);
  else if (key == "name")
    out = ev_.workspace().display(subject, domain);
  else if (selfMember(key))
    out = ev_.text(ev_.attributeValue(ev_.self, key), domain);
  else
    return false;
  return true;
}

bool Template::selfMember(const std::string& key) const {
  if (ev_.self < 0) return false;
  const Model& model = ev_.workspace().model();
  const int kind = ev_.workspace().instance(ev_.self).kind;
  return model.attributeOf(kind, key) || model.refOf(kind, key) || model.hasInverse(kind, key);
}

}  // namespace dd
}  // namespace drift
