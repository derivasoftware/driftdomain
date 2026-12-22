#ifndef DRIFTDOMAIN_DD_DOCUMENTREADER_HPP
#define DRIFTDOMAIN_DD_DOCUMENTREADER_HPP

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "drift/dd/DomainReader.hpp"
#include "drift/dd/Json.hpp"
#include "drift/dd/Names.hpp"
#include "drift/dd/SyntaxTree.hpp"

namespace drift {
namespace dd {

/// A set of parsed .dd files as one dd-ir/0 domain document: its top traits, its domains and its layers in file order.
/// A domain reopened in several files is one domain, its parts in file order; its `order` lists its entities first.
class DocumentReader {
 public:
  explicit DocumentReader(const std::vector<SyntaxTree>& trees) : trees_(trees), names_(trees), logic_(trees, names_), domains_(names_, logic_) {}

  /// The document; ReadError when a name is declared twice or an order names what it cannot.
  Json document();

 private:
  using Orders = std::map<std::string, std::vector<std::pair<std::string, std::string>>>;

  /// A later part of a domain into the domain read first.
  static void merge(Json& whole, const Json& part);
  /// Each case of a diagnostic that writes no severity given the one its code is declared with, in any file (DS-1379).
  static void severities(Json& domain);
  /// Each case over a trait as one over each entity that uses it and descends from none that does (DS-1379).
  static void overTraits(const Json& document, Json& domain);
  /// ReadError saying every refusal, one a line; nothing when there is none.
  static void refuse(const std::vector<std::string>& refused);
  /// Every domain's entities in its order: those listed first, in that order, the rest as read.
  static void applyOrders(Json& document, const Orders& orders);
  /// One domain's entities in its order, the errors of its order added to `errors`.
  static Json ordered(const Json& domain, const std::vector<std::pair<std::string, std::string>>& listed, std::vector<std::string>& errors);

  const std::vector<SyntaxTree>& trees_;
  Names names_;
  DiagnosticLogic logic_;
  DomainReader domains_;
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_DOCUMENTREADER_HPP
