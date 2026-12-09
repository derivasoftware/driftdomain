#include "drift/dd/Commands.hpp"

#include <fstream>

#include "drift/dd/Engine.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"

namespace drift {
namespace dd {

int Commands::run(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
  const std::vector<std::string> rest(args.size() > 1 ? args.begin() + 1 : args.end(), args.end());
  if (!args.empty() && args[0] == "read" && !rest.empty()) return read(rest, out, err);
  if (!args.empty() && args[0] == "check" && rest.size() >= 2) return check(rest, out, err);
  err << "usage: dd read FILE.dd|DIR [FILE.dd|DIR ...]\n"
         "       dd check DOMAIN.json|FILE.dd|DIR [FILE.dd|DIR ...] INSTANCES.json|FILE.dd|DIR\n";
  return 2;
}

int Commands::read(const std::vector<std::string>& named, std::ostream& out, std::ostream& err) {
  try {
    out << Reader::written(Reader::document(Reader::files(named)));
  } catch (const ReadError& error) {
    err << error.what() << "\n";
    return 1;
  }
  return 0;
}

int Commands::check(const std::vector<std::string>& named, std::ostream& out, std::ostream& err) {
  try {
    Engine engine;
    engine.loadIr(domain(std::vector<std::string>(named.begin(), named.end() - 1)));
    engine.loadInstances(instances(engine, named.back()));
    const std::vector<Reported> found = engine.run();
    out << engine.written(found);
    if (engine.fails(found)) return 1;  // a finding of a severity that fails the check, as ds check does (DS-963)
  } catch (const ReadError& error) {  // a domain's or the instances' .dd that cannot be read: refused, not a finding
    err << error.what() << "\n";
    return 2;
  } catch (const LoadError& error) {
    err << "dd: " << error.what() << "\n";
    return 2;
  }
  return 0;
}

Json Commands::domain(const std::vector<std::string>& named) {
  const std::string& first = named.front();
  const bool document = named.size() == 1 && first.size() > 5 && first.compare(first.size() - 5, 5, ".json") == 0;
  return document ? json(first) : Reader::document(Reader::files(named));
}

// the instance document: written as JSON, or in .dd files, a file or a folder of them, read as the PoC reads them; a
// bare kind is the loaded domain's when one is loaded (DS-963)
Json Commands::instances(const Engine& engine, const std::string& path) {
  const bool json = path.size() > 5 && path.compare(path.size() - 5, 5, ".json") == 0;
  if (json) return Commands::json(path);
  const Model& model = engine.model();
  return InstanceReader::document(path, model.domainCount() == 1 ? model.domain(0).name : std::string());
}

Json Commands::json(const std::string& path) {
  std::ifstream in(path);
  if (!in) throw LoadError("cannot read " + path);
  try {
    return Json::parse(in);
  } catch (const std::exception& error) {
    throw LoadError(path + ": " + error.what());
  }
}

}  // namespace dd
}  // namespace drift
