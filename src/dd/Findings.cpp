#include "drift/dd/Findings.hpp"

#include <algorithm>
#include <tuple>

#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

// a domain may give a core check its own code and severity (rename E-ATTR-TYPE as W-FIELD-VALUE : warning)
void Findings::emit(const std::string& code, const Instance& about, const std::string& message,
                    const std::vector<std::string>& bound) {
  std::string printed = code;
  if (about.domain >= 0) {
    const auto& renames = model_.domain(about.domain).renames;
    const auto renamed = renames.find(code);
    if (renamed != renames.end()) printed = renamed->second.first;
  }
  reported_.push_back(
      Reported{codes_.catalogue().finding(codes_.of(printed), message, about.location, about.qualified), about.located, bound});
}

void Findings::emitAt(const std::string& code, const Instance& about, const Instance& placed, const std::string& message,
                      const std::vector<std::string>& bound) {
  emit(code, about, message, bound);
  if (!placed.located) return;
  reported_.back().finding.location = placed.location;
  reported_.back().located = true;
}

void Findings::emitAt(const std::string& code, const Instance& about, const drift::core::finding::Location& placed,
                      const std::string& message, const std::vector<std::string>& bound) {
  emit(code, about, message, bound);
  reported_.back().finding.location = placed;
  reported_.back().located = true;
}

void Findings::emitFree(const std::string& code, const std::string& message) {
  reported_.push_back(Reported{codes_.catalogue().finding(codes_.of(code), message, {}, ""), false, {}});
}

void Findings::emitFree(const std::string& code, const std::string& message, const drift::core::finding::Location& placed) {
  emitFree(code, message);
  reported_.back().finding.location = placed;
  reported_.back().located = true;
}

bool Findings::fails(const std::vector<Reported>& findings) const {
  return std::any_of(findings.begin(), findings.end(),
                     [this](const Reported& r) { return codes_.catalogue().severityOf(r.finding.severity).fails; });
}

const std::string& Findings::severityName(const Reported& reported) const {
  return codes_.catalogue().severityOf(reported.finding.severity).name;
}

bool Findings::before(const Reported& a, const Reported& b) const {
  if (a.located != b.located) return !a.located;  // no place sorts first
  const auto& x = a.finding;
  const auto& y = b.finding;
  return std::tie(x.location.file, x.location.line, x.code, x.subject, x.message, severityName(a), a.bound) <
         std::tie(y.location.file, y.location.line, y.code, y.subject, y.message, severityName(b), b.bound);
}

bool Findings::same(const Reported& a, const Reported& b) const { return !before(a, b) && !before(b, a); }

std::vector<Reported> Findings::sorted() const {
  std::vector<Reported> out = reported_;
  std::sort(out.begin(), out.end(), [this](const Reported& a, const Reported& b) { return before(a, b); });
  out.erase(std::unique(out.begin(), out.end(), [this](const Reported& a, const Reported& b) { return same(a, b); }), out.end());
  return out;
}

std::string Findings::written(const std::vector<Reported>& findings, const std::vector<std::string>& notRead) const {
  Json document = Json::object();
  document["findings"] = Json::array();
  Json coverage = Json::array();  // a kept-apart severity's findings, apart from the others, as ds writes them (DS-963)
  const Reported* last = nullptr;
  for (const Reported& r : findings) {
    // what it prints, once: two that differ only by what their check bound print one line (DS-1083); sorted() puts
    // them side by side, its bound keys last
    if (last && last->located == r.located && last->finding.location.file == r.finding.location.file &&
        last->finding.location.line == r.finding.location.line && last->finding.code == r.finding.code &&
        last->finding.subject == r.finding.subject && last->finding.message == r.finding.message &&
        severityName(*last) == severityName(r))
      continue;
    last = &r;
    Json one = Json::object();
    one["code"] = r.finding.code;
    one["severity"] = severityName(r);
    one["subject"] = r.finding.subject;
    one["message"] = r.finding.message;
    if (r.located) one["location"] = Json::object({{"file", r.finding.location.file}, {"line", r.finding.location.line}});
    (codes_.catalogue().severityOf(r.finding.severity).keptApart ? coverage : document["findings"]).push_back(one);
  }
  if (!coverage.empty()) document["coverage"] = coverage;
  if (!notRead.empty()) document["not_read"] = notRead;  // a domain named and not loaded: never a finding (DS-1004)
  return document.dump(2, ' ', false) + "\n";
}

}  // namespace dd
}  // namespace drift
