#ifndef DRIFTDOMAIN_TESTS_MEANINGFIXTURE_HPP
#define DRIFTDOMAIN_TESTS_MEANINGFIXTURE_HPP

#include <fstream>
#include <string>
#include <vector>

#include "drift/core/delta/Ladder.hpp"
#include "drift/core/delta/Print.hpp"
#include "drift/core/exec/SequentialExecutor.hpp"
#include "drift/dd/DomainChange.hpp"
#include "drift/dd/DomainFacts.hpp"
#include "drift/dd/DomainHints.hpp"
#include "drift/dd/DomainMeaning.hpp"
#include "drift/dd/Engine.hpp"
#include "drift/dd/Json.hpp"

/// The meaning tests' two versions of d (DS-1045, tests/fixtures/engine/meaning), one change of each verdict's kinds:
/// box loses note, retypes size int -> bool, weight int -> text, holds gains max 1, gains a required tag and a reworded
/// meaning; shade loses blue; old is removed; W-COLOURED is reworded, W-PAINTED added, W-HEAVY reads the weight. The
/// instances: A (note, size 3, holds B and C), B (colour blue), C (colour red), W (weight heavy), O (an old). The lift
/// pair (lift-*.json): box's size renamed bulk, crate's stamp moved up to box; K, a crate, writes both. The held pair
/// (held-*.json): box gains lang, required and held; P writes it and holds Q, which writes none; R, held by nothing,
/// writes none. The hierarchy pairs (hier-*.json, DS-1067): crate and sack have the trait boxy; after, boxy is their
/// abstract parent (extract), or crate drops it (lost), or the parent requires a tag (required); hier-entity to
/// hier-trait makes the entity boxy a trait; hier-renamed-* renames crate's parent base to frame. The merge pair (merge-*.json): crate's lang and sack's lang moved up to box, which both derive from; K, a
/// crate, and S, a sack, write it.
using drift::dd::Json;

class MeaningFixture {
 public:
  static Json read(const std::string& name) {
    std::ifstream in(std::string(DD_ENGINE_FIXTURES) + "/meaning/" + name);
    return Json::parse(in);
  }
  static std::vector<drift::dd::DomainChange> changes() {
    const auto before = drift::dd::DomainFacts::of(read("before.json"), "");
    const auto after = drift::dd::DomainFacts::of(read("after.json"), "");
    return drift::dd::DomainMeaning::of(before, after,
                                        drift::core::delta::Print::diff(drift::core::delta::Print(before),
                                                                        drift::core::delta::Print(after)));
  }
  /// The changes from `before` to `after`, the versions paired by driftcore's ladder.
  static std::vector<drift::dd::DomainChange> laddered(const std::string& before, const std::string& after) {
    const auto b = drift::dd::DomainFacts::of(read(before), "");
    const auto a = drift::dd::DomainFacts::of(read(after), "");
    const drift::core::exec::SequentialExecutor executor;
    const drift::dd::DomainHints hints(a);
    return drift::dd::DomainMeaning::of(
        b, a, drift::core::delta::Print::diff(drift::core::delta::Print(b), drift::core::delta::Print(a)),
        drift::core::delta::Ladder(executor, hints).match(b, a));
  }
  /// `engine` loaded with the version named and the instances.
  static void load(drift::dd::Engine& engine, const std::string& version, const std::string& instances = "instances.json") {
    engine.loadIr(read(version));
    engine.loadInstances(read(instances));
  }
};

#endif  // DRIFTDOMAIN_TESTS_MEANINGFIXTURE_HPP
