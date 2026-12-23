#ifndef DRIFTDOMAIN_TESTS_SUPPORT_ENGINECHECK_HPP
#define DRIFTDOMAIN_TESTS_SUPPORT_ENGINECHECK_HPP

#include <fstream>
#include <ostream>
#include <string>
#include <vector>

#include "drift/dd/Engine.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"

namespace support {

/// dd's engine over instances, for the tests that hold it, or a generated face, to its findings: no dd command runs it
/// over data (DS-1379), a domain's generated code does. The last path is the instances, a .json or .dd; those before it,
/// the domain. It writes the findings and returns what a generated dd_check does: 1 when one fails, 2 when refused.
class EngineCheck {
 public:
  static int run(const std::vector<std::string>& named, std::ostream& out, std::ostream& err) {
    try {
      drift::dd::Engine engine;
      const std::vector<std::string> domain(named.begin(), named.end() - 1);
      engine.loadIr(domain.size() == 1 && json(domain[0]) ? parsed(domain[0])
                                                          : drift::dd::Reader::document(drift::dd::Reader::files(domain)));
      const drift::dd::Model& model = engine.model();
      engine.loadInstances(json(named.back()) ? parsed(named.back())
                                              : drift::dd::InstanceReader::document(
                                                    named.back(), model.domainCount() == 1 ? model.domain(0).name : std::string()));
      const std::vector<drift::dd::Reported> found = engine.run();
      out << engine.written(found);
      return engine.fails(found) ? 1 : 0;
    } catch (const drift::dd::ReadError& error) {
      err << error.what() << "\n";
    } catch (const drift::dd::LoadError& error) {
      err << "dd: " << error.what() << "\n";
    }
    return 2;
  }

 private:
  static bool json(const std::string& path) { return path.size() > 5 && path.compare(path.size() - 5, 5, ".json") == 0; }

  static drift::dd::Json parsed(const std::string& path) {
    std::ifstream in(path, std::ios::binary);
    if (!in) throw drift::dd::LoadError("cannot read " + path);
    try {
      return drift::dd::Json::parse(in);
    } catch (const std::exception& error) {
      throw drift::dd::LoadError(path + ": " + error.what());
    }
  }
};

}  // namespace support

#endif  // DRIFTDOMAIN_TESTS_SUPPORT_ENGINECHECK_HPP
