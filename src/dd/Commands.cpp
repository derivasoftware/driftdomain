#include "drift/dd/Commands.hpp"

#include "drift/core/delta/Ladder.hpp"
#include "drift/core/delta/Print.hpp"
#include "drift/core/exec/SequentialExecutor.hpp"

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>
#include <utility>

#include "drift/dd/DesignRules.hpp"
#include "drift/dd/DomainCheck.hpp"
#include "drift/dd/DomainFacts.hpp"
#include "drift/dd/DomainHints.hpp"
#include "drift/dd/DomainMeaning.hpp"
#include "drift/dd/Engine.hpp"
#include "drift/dd/FactsJson.hpp"
#include "drift/dd/FactsOf.hpp"
#include "drift/dd/InstanceReader.hpp"
#include "drift/dd/LoadError.hpp"
#include "drift/dd/MeaningCount.hpp"
#include "drift/dd/MeaningJson.hpp"
#include "drift/dd/ReadError.hpp"
#include "drift/dd/Reader.hpp"
#include "drift/dd/SceneBuilder.hpp"
#include "drift/dd/SceneFacts.hpp"
#include "drift/dd/SceneIdentities.hpp"
#include "drift/dd/SceneOptions.hpp"
#include "drift/core/emit/SinkFactory.hpp"
#include "drift/core/format/Format.hpp"
#include "drift/core/scene/StyleSheet.hpp"
#include "drift/core/viewer/SceneDescription.hpp"
#include "drift/core/viewer/ViewerPage.hpp"

namespace drift {
namespace dd {

int Commands::run(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
  return run(args, std::cin, out, err);
}

int Commands::run(const std::vector<std::string>& args, std::istream& in, std::ostream& out, std::ostream& err) {
  const std::vector<std::string> rest(args.size() > 1 ? args.begin() + 1 : args.end(), args.end());
  if (!args.empty() && args[0] == "read" && !rest.empty()) return read(rest, out, err);
  if (args.size() == 2 && args[0] == "check") return check(rest.front(), out, err);
  if (args.size() > 2 && args[0] == "check") {
    err << "dd: check takes one domain, a file or a folder, and no instances: what a domain's diagnostics find in its "
           "instances, its generated code says (its wheel's check, or its dd_check)\n";
    return 2;
  }
  if (!args.empty() && args[0] == "facts" && !rest.empty()) return facts(rest, in, out, err);
  if (!args.empty() && args[0] == "meaning" && !rest.empty()) return meaning(rest, in, out, err);
  if (!args.empty() && args[0] == "scene" && !rest.empty()) return scene(rest, out, err);
  err << "usage: dd read [--clauses] FILE.dd|DIR [FILE.dd|DIR ...]\n"
         "       dd read --instances INSTANCES.json|FILE.dd|DIR DOMAIN.json|FILE.dd|DIR ...\n"
         "       dd read --as LANGUAGE.json|FILE.dd|DIR FILE.dd|DIR ...\n"
         "       dd check DOMAIN.json|FILE.dd|DIR\n"
         "       dd facts [--revision R] [--instances INSTANCES.json|FILE.dd|DIR] DOMAIN.json|FILE.dd|DIR ...\n"
         "       dd facts [--domain] --stdin\n"
         "       dd facts --domain [--revision R] DOMAIN.json|FILE.dd|DIR ...\n"
         "       dd meaning BEFORE.json|FILE.dd|DIR AFTER.json|FILE.dd|DIR --instances INSTANCES.json|FILE.dd|DIR\n"
         "       dd meaning --stdin\n"
         "       dd scene [--instances INSTANCES.json|FILE.dd|DIR] [-f json|html] [--focus NAME]... DOMAIN.json|FILE.dd|DIR ...\n";
  return 2;
}

int Commands::read(const std::vector<std::string>& named, std::ostream& out, std::ostream& err) {
  try {
    std::vector<std::string> files = named;
    const auto flag = std::remove(files.begin(), files.end(), "--clauses");  // each check's clauses as written (DS-1374)
    const bool clauses = flag != files.end();
    files.erase(flag, files.end());
    // the instances beside a domain as the document its wheel loads (DS-1379)
    const auto of = std::find(files.begin(), files.end(), "--instances");
    if (of != files.end()) {
      if (of + 1 == files.end()) throw ReadError("dd: read --instances names nothing");
      const std::string written = *(of + 1);
      files.erase(of, of + 2);
      if (files.empty()) throw ReadError("dd: read --instances takes their domain too");
      Engine engine;
      engine.loadIr(domain(files));
      out << instances(engine, written).dump(2, ' ', false) << "\n";
      return 0;
    }
    // the domains as instances of the one that describes the language, for its wheel to load (DS-1204)
    const auto as = std::find(files.begin(), files.end(), "--as");
    if (as != files.end()) {
      if (as + 1 == files.end()) throw ReadError("dd: read --as names no domain");
      const std::string language = *(as + 1);
      files.erase(as, as + 2);
      if (files.empty()) throw ReadError("dd: read --as takes the domains to write too");
      out << Reader::written(Reader::instancesOf(Reader::files(files), domain({language})));
      return 0;
    }
    if (files.empty()) throw ReadError("dd: read names no .dd file or folder");
    const Json document = Reader::document(Reader::files(files), clauses);
    const std::vector<std::string> warnings = DesignRules::warned(document);  // refused, nothing is written (DS-1204)
    out << Reader::written(document);
    for (const std::string& w : warnings) err << "warning: " << w << "\n";  // DS-1376
    // a rule of a style block driftcore cannot read is left out with a warning where it is written, the document
    // written all the same (DS-1336): the look of a .dd is no finding of its domain
    if (document.contains("styles")) {
      std::vector<drift::core::scene::StyleSource> sources;
      for (const Json& block : document.at("styles"))
        sources.push_back({drift::core::scene::StyleLayer::Design, block.at("file").get<std::string>(), block.at("line").get<int>(),
                           block.at("text").get<std::string>()});
      const drift::core::scene::StyleSheet sheet(sources);  // named: its problems live as long as it does
      for (const auto& problem : sheet.problems())
        err << "warning: " << problem.file << ":" << problem.line << ": " << problem.message << "\n";
    }
  } catch (const ReadError& error) {
    err << error.what() << "\n";
    return 1;
  } catch (const LoadError& error) {
    err << "dd: " << error.what() << "\n";
    return 1;
  }
  return 0;
}

int Commands::check(const std::string& named, std::ostream& out, std::ostream& err) {
  try {
    const Json document = domain({named});
    std::vector<ToldRule> told = DesignRules::own(document);
    const std::vector<ToldRule> metadomain = DesignRules::metadomain(document);
    told.insert(told.end(), metadomain.begin(), metadomain.end());
    bool fails = std::any_of(told.begin(), told.end(), [](const ToldRule& t) { return t.fails; });
    try {
      const std::vector<std::string> errors = DomainCheck::of(document);
      for (const std::string& e : errors) out << "error: " << e << "\n";
      fails = fails || !errors.empty();
    } catch (const LoadError&) {
      if (!fails) throw;  // else the rule says it, with its line and what to write (DS-1204)
    }
    for (const ToldRule& t : told) out << (t.fails ? "error: " : "warning: ") << t.text << "\n";
    return fails ? 1 : 0;
  } catch (const ReadError& error) {
    err << error.what() << "\n";
  } catch (const LoadError& error) {
    err << "dd: " << error.what() << "\n";
  }
  return 2;
}

int Commands::facts(const std::vector<std::string>& named, std::istream& in, std::ostream& out, std::ostream& err) {
  try {
    Engine engine;
    std::string revision;
    bool asModel = std::find(named.begin(), named.end(), "--domain") != named.end();
    const bool fromStdin = std::find(named.begin(), named.end(), "--stdin") != named.end();
    if (fromStdin && named.size() <= 2 && (named.size() == 1 || asModel)) {
      const Json given = Json::parse(in);
      std::vector<std::pair<std::string, std::string>> texts;
      for (const Json& file : given.at("domain")) texts.emplace_back(file.at(0).get<std::string>(), file.at(1).get<std::string>());
      if (asModel) {
        out << FactsJson::of(DomainFacts::of(Reader::documentOf(texts), given.value("revision", std::string())), {}).dump(2, ' ', false) << "\n";
        return 0;
      }
      engine.loadIr(Reader::documentOf(texts));
      if (given.contains("instances") && !given.at("instances").is_null()) engine.loadInstances(given.at("instances"));
      revision = given.value("revision", std::string());
    } else {
      std::vector<std::string> domainFiles;
      std::string instancesPath;
      for (std::size_t i = 0; i < named.size(); ++i) {
        const bool flag = named[i] == "--revision" || named[i] == "--instances";
        if (flag && i + 1 == named.size()) throw LoadError("facts: " + named[i] + " names nothing");
        if (named[i] == "--revision") revision = named[++i];
        else if (named[i] == "--instances") instancesPath = named[++i];
        else if (named[i] == "--domain") asModel = true;
        else domainFiles.push_back(named[i]);
      }
      if (domainFiles.empty()) throw LoadError("facts: no domain named");
      if (asModel) {  // the domain's declarations as the model: dd read's document, nothing run
        out << FactsJson::of(DomainFacts::of(domain(domainFiles), revision), {}).dump(2, ' ', false) << "\n";
        return 0;
      }
      engine.loadIr(domain(domainFiles));
      if (!instancesPath.empty()) engine.loadInstances(instances(engine, instancesPath));
    }
    const std::vector<Reported> found = engine.run();
    const drift::core::facts::FactBase facts = FactsOf::of(engine, found, revision);
    out << FactsJson::of(facts, FactsOf::lineage(engine)).dump(2, ' ', false) << "\n";
  } catch (const ReadError& error) {
    err << error.what() << "\n";
    return 2;
  } catch (const LoadError& error) {
    err << "dd: " << error.what() << "\n";
    return 2;
  } catch (const std::exception& error) {  // a stdin that is not the file set, or facts the base refuses
    err << "dd: facts: " << error.what() << "\n";
    return 2;
  }
  return 0;
}

int Commands::meaning(const std::vector<std::string>& named, std::istream& in, std::ostream& out, std::ostream& err) {
  try {
    Json before;
    Json after;
    Json document;
    std::string instancesPath;
    if (named.size() == 1 && named[0] == "--stdin") {
      const Json given = Json::parse(in);
      const auto texts = [&given](const char* which) {
        std::vector<std::pair<std::string, std::string>> out;
        for (const Json& file : given.at(which)) out.emplace_back(file.at(0).get<std::string>(), file.at(1).get<std::string>());
        return Reader::documentOf(out);
      };
      before = texts("before");
      after = texts("after");
      document = given.at("instances");
    } else {
      std::vector<std::string> domains;
      for (std::size_t i = 0; i < named.size(); ++i) {
        if (named[i] != "--instances") domains.push_back(named[i]);
        else if (i + 1 == named.size()) throw LoadError("meaning: --instances names nothing");
        else instancesPath = named[++i];
      }
      if (domains.size() != 2 || instancesPath.empty()) throw LoadError("meaning: name two versions of a domain and --instances");
      before = domain({domains[0]});
      after = domain({domains[1]});
    }
    Engine was;
    Engine is;
    was.loadIr(before);
    is.loadIr(after);
    was.loadInstances(instancesPath.empty() ? document : instances(was, instancesPath));
    is.loadInstances(instancesPath.empty() ? document : instances(is, instancesPath));
    const std::vector<Reported> found = was.run();
    const std::vector<Reported> now = is.run();
    const drift::core::facts::FactBase earlier = DomainFacts::of(before, "");
    const drift::core::facts::FactBase later = DomainFacts::of(after, "");
    const drift::core::exec::SequentialExecutor executor;
    const DomainHints hints(later);
    const std::vector<DomainChange> changes = DomainMeaning::of(
        earlier, later, drift::core::delta::Print::diff(drift::core::delta::Print(earlier), drift::core::delta::Print(later)),
        drift::core::delta::Ladder(executor, hints).match(earlier, later));
    const std::vector<InstanceHit> hits = MeaningCount::predicted(was, is, changes);
    const std::vector<InstanceHit> reached = MeaningCount::reached(was, is, changes);
    std::vector<NewFinding> added = MeaningCount::observed(found, now);
    MeaningCount::attribute(added, hits, reached, changes);
    out << MeaningJson::of(changes, hits, reached, added, MeaningCount::unobserved(hits, added)).dump(2, ' ', false) << "\n";
  } catch (const ReadError& error) {
    err << error.what() << "\n";
    return 2;
  } catch (const LoadError& error) {
    err << "dd: " << error.what() << "\n";
    return 2;
  } catch (const std::exception& error) {
    err << "dd: meaning: " << error.what() << "\n";
    return 2;
  }
  return 0;
}

int Commands::scene(const std::vector<std::string>& named, std::ostream& out, std::ostream& err) {
  const SceneOptions asked(named);
  if (!asked.refused().empty()) {
    err << "dd: " << asked.refused() << "\n";
    return 2;
  }
  try {
    Engine engine;
    const Json ir = domain(asked.domains(), true);  // the rules' clauses as written, for their cards (DS-1379)
    const std::vector<std::string> warnings = DesignRules::warned(ir);  // first: a rule says its line, the load does not
    engine.loadIr(ir);
    for (const std::string& w : warnings) err << "warning: " << w << "\n";  // as dd read says them (DS-1376)
    Json document = Json::object();
    std::vector<Reported> found;
    if (!asked.instances().empty()) {
      document = instances(engine, asked.instances());
      if (!asked.findings().empty()) found = reported(json(asked.findings()));
    }
    const drift::core::scene::SceneDocument scene = SceneBuilder(ir, document).build(found, !asked.findings().empty());
    const SceneIdentities identities;
    // what the style blocks' rules leave to say, a line each with its file and line; the scene is written all the same
    // (DS-1336)
    // only the domain's blocks have something to say: dd's own layer reads with no problem and matches no warning
    // (REQ-01751-2), so a scene with no block is not resolved a second time for nothing (DS-1337)
    if (std::any_of(scene.styles.begin(), scene.styles.end(),
                    [](const drift::core::scene::StyleSource& s) { return s.layer != drift::core::scene::StyleLayer::Tool; }))
      for (const auto& w : drift::core::viewer::SceneDescription(scene, identities).warnings())
        err << "warning: " << (w.file.empty() ? "" : w.file + ":" + std::to_string(w.line) + ": ") << w.message << "\n";
    auto sink = drift::core::emit::SinkFactory::json(!asked.page());
    if (asked.page()) {
      out << drift::core::viewer::ViewerPage(identities).write(scene, asked.options(ir, scene), *sink);
      return 0;
    }
    drift::core::viewer::SceneDescription(scene, identities).describe(*sink);
    out << sink->result() << "\n";
  } catch (const ReadError& error) {
    err << error.what() << "\n";
    return 2;
  } catch (const LoadError& error) {
    err << "dd: " << error.what() << "\n";
    return 2;
  }
  return 0;
}

// what a domain's wheel found, as its findings_json writes it
std::vector<Reported> Commands::reported(const Json& document) {
  std::vector<Reported> out;
  for (const char* list : {"findings", "coverage"})
    for (const Json& f : SceneFacts::list(document, list)) {
      drift::core::finding::Location at;
      const bool located = f.contains("location") && f.at("location").is_object();
      if (located) at = {SceneFacts::text(f.at("location"), "file"), f.at("location").value("line", 0), 1};
      out.push_back({{SceneFacts::text(f, "code"), drift::core::finding::SeverityId(0), SceneFacts::text(f, "message"), at,
                      SceneFacts::text(f, "subject"), {}}, located, {}});
    }
  return out;
}

Json Commands::domain(const std::vector<std::string>& named, bool clauses) {
  const std::string& first = named.front();
  const bool document = named.size() == 1 && first.size() > 5 && first.compare(first.size() - 5, 5, ".json") == 0;
  return document ? json(first) : Reader::document(Reader::files(named), clauses);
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
  std::ifstream in(path, std::ios::binary);
  if (!in) throw LoadError("cannot read " + path);
  std::ostringstream text;  // read whole, then parsed: the parser reads a string faster than a stream (DS-1133)
  text << in.rdbuf();
  try {
    return Json::parse(text.str());
  } catch (const std::exception& error) {
    throw LoadError(path + ": " + error.what());
  }
}

}  // namespace dd
}  // namespace drift
