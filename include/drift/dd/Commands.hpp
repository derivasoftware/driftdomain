#ifndef DRIFTDOMAIN_DD_COMMANDS_HPP
#define DRIFTDOMAIN_DD_COMMANDS_HPP

#include <istream>
#include <ostream>
#include <string>
#include <vector>

#include "drift/dd/Engine.hpp"
#include "drift/dd/Json.hpp"

namespace drift {
namespace dd {

/// The dd CLI's commands. `read FILE.dd|DIR...` writes the dd-ir/0 domain document of the files named, as the PoC's
/// reader writes it. `check DOMAIN INSTANCES.json` runs the engine: DOMAIN is a dd-ir/0 document (.json) or the
/// .dd files and folders it is read from; it writes the findings as the PoC's engine writes them. Each returns the
/// exit code: 0 done, 1 a .dd that does not read, 2 a bad call or a document that breaks the contract.
class Commands {
 public:
  static int run(const std::vector<std::string>& args, std::ostream& out, std::ostream& err);
  /// As run, reading what `facts --stdin` is given from `in`.
  static int run(const std::vector<std::string>& args, std::istream& in, std::ostream& out, std::ostream& err);

 private:
  static int read(const std::vector<std::string>& named, std::ostream& out, std::ostream& err);
  static int check(const std::vector<std::string>& named, std::ostream& out, std::ostream& err);
  /// dd check of a domain with no data (DS-1379): what its rules and diagnostics get wrong and its concepts lack.
  static int checkDomain(const std::string& named, std::ostream& out, std::ostream& err);
  /// `facts [--revision R] [--instances PATH] DOMAIN...`, or `facts --stdin` (DS-1044): the run's facts as FactsJson
  /// writes them. From stdin it reads {"domain": [[path, text], ...], "instances": document?, "revision": R?}, so a
  /// version read from git is never written to disk. With `--domain`, the domain's declarations as the model
  /// (DomainFacts), from the files named or from stdin. A --revision or --instances that names nothing is refused.
  static int facts(const std::vector<std::string>& named, std::istream& in, std::ostream& out, std::ostream& err);
  /// `meaning BEFORE AFTER --instances PATH`, or `meaning --stdin` (DS-1045): what the change from one version of a
  /// domain to the next means, as MeaningJson writes it: the delta of their DomainFacts with a verdict per change, and
  /// the instances of the document the change breaks, predicted and observed. From stdin it reads {"before": [[path,
  /// text], ...], "after": [[path, text], ...], "instances": document}, so two versions read from git need no disk.
  static int meaning(const std::vector<std::string>& named, std::istream& in, std::ostream& out, std::ostream& err);
  /// `scene [--instances PATH [--findings PATH]] [-f json|html] [--focus NAME]... DOMAIN...` (DS-1076): the domain as the core's scene
  /// document, in JSON as the core describes it, or as the core's viewer page with the scene inside, opened framed on
  /// what --focus names; given instances, each kind's counted, and what the domain's wheel found on them
  /// (--findings, the document dd check writes) as breaches of its diagnostics, which else are said not to have been run.
  static int scene(const std::vector<std::string>& named, std::ostream& out, std::ostream& err);
  /// A domain document: a .json parsed, else the .dd files and folders read.
  static Json domain(const std::vector<std::string>& named, bool clauses = false);
  /// A document of findings, read back.
  static std::vector<Reported> reported(const Json& document);
  static Json instances(const Engine& engine, const std::string& path);
  static Json json(const std::string& path);
};

}  // namespace dd
}  // namespace drift

#endif  // DRIFTDOMAIN_DD_COMMANDS_HPP
