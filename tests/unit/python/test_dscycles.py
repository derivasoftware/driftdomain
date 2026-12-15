import copy

import pytest

from conftest import DS_MAPPING, DS_SMALL
from driftdomain.ir.dscycles import DsCycles
from driftdomain.ir.dsdomain import DsDomain

__covers__ = (DsCycles,)

CYCLE = {"code": "E-REFINES-CYCLE", "severity": "error",
         "for": [{"var": "c", "cycles": {"entity": "artefacts.requirement", "ref": "refines"}}],
         "place": {"call": "closing", "args": [{"path": ["c"]}]},
         "values": {"path": {"call": "join", "args": [{"path": ["c"]}, {"lit": " refines "}]}},
         "message": "a cycle: {path}"}


def domain(check: dict | None = None) -> tuple[DsDomain, dict]:
    """The small ds domain with a requirement's refines, and the cycle check (or the one given)."""
    ir = copy.deepcopy(DS_SMALL)
    [requirement] = [e for e in ir["domains"][0]["entities"] if e["name"] == "artefacts.requirement"]
    requirement["refs"].append({"name": "refines", "target": "artefacts.requirement", "min": 0, "max": None,
                                "base": "depends", "inverse": "refined-by", "rules": []})
    c = copy.deepcopy(check or CYCLE)
    ir["domains"][0]["checks"].append(c)
    return DsDomain(ir, copy.deepcopy(DS_MAPPING)), c


class TestDsCycles:
    def test_binds_a_check_over_the_cycles_of_a_ref_and_no_other(self):
        assert DsCycles.binds(CYCLE)
        assert not DsCycles.binds({"for": [{"var": "r", "entity": "artefacts.requirement"}]})

    def test_walks_the_refs_edges_between_the_kinds_its_entity_and_targets_are(self):
        d, c = domain()
        assert DsCycles(d, "ArtefactChecks").kinds(c) == (["Requirement"], ["Requirement"])

    def test_writes_dss_walk_and_a_finding_per_cycle_at_the_edge_that_closes_it(self):
        d, c = domain()
        decl, text = DsCycles(d, "ArtefactChecks").function("E-REFINES-CYCLE", c, "refinesCycle")
        assert "static void refinesCycle(const Context& context, const model::Index& index, " in decl
        assert '  static const std::string kRef("refines");' in text
        assert "to->expected || relation.from == relation.to || !starts(from->kind) || !ends(to->kind)) return;" in text
        assert "std::map<std::string_view, std::vector<std::pair<std::string_view, drift::core::finding::Location>>> next;" in text
        assert "if (!reported.insert(key).second) continue;" in text
        assert 'path.append(i ? " refines " : "").append(closed[i]);' in text
        assert ('out.push_back(context.bound(context.metamodel().finding(model::Code::E_REFINES_CYCLE, "a cycle: " + path, '
                "edge.second, std::string(cycle.front())), {cycle.begin(), cycle.end()}));") in text
        assert DsCycles.call("refinesCycle") == "  refinesCycle(context, index, out);\n"

    def test_without_a_place_the_finding_is_at_the_cycles_first_entity(self):
        unplaced = {k: v for k, v in CYCLE.items() if k != "place"}
        d, c = domain(unplaced)
        _, text = DsCycles(d, "ArtefactChecks").function("E-REFINES-CYCLE", c, "refinesCycle")
        assert "model.find(std::string(cycle.front()))->location" in text

    @pytest.mark.parametrize("change, said", [
        ({"where": {"lit": True}}, "has a where"),
        ({"assert": {"mode": "always", "expr": {"lit": True}}}, "has an assert"),
        ({"values": {"path": {"call": "count", "args": [{"path": ["c"]}]}}}, "is not join(c, <text>)"),
        ({"values": {"trail": {"call": "join", "args": [{"path": ["c"]}, {"lit": "-"}]}}}, "names trail"),
        ({"place": {"path": ["c"]}}, "placed other than at closing(c)"),
        ({"for": [{"var": "c", "cycles": {"entity": "artefacts.requirement", "ref": "unknown"}}]}, "does not declare"),
    ])
    def test_refuses_what_dss_walk_has_no_form_for_named(self, change, said):
        d, c = domain({**CYCLE, **change})
        with pytest.raises(ValueError, match=said.replace("(", r"\(").replace(")", r"\)")):
            DsCycles(d, "ArtefactChecks").function("E-REFINES-CYCLE", c, "refinesCycle")

    def test_dschecks_walks_each_cycle_check_once_and_with_no_check_per_entity_writes_no_loop(self):
        from driftdomain.ir.dschecks import DsChecks

        d, _ = domain()
        checks = DsChecks(d, "ArtefactChecks")
        [(member, decl, _, reads, kinds)] = checks.functions("E-REFINES-CYCLE")
        assert (member, reads, kinds) == ("refinesCycle", {"refinesCycle": ("cycles", "refines")}, [])
        text = checks.source(["E-REFINES-CYCLE"], "drift/ds/check/ArtefactChecks.hpp")
        assert "  refinesCycle(context, index, out);\n" in text
        assert "model.entities()" not in text and "switch (e.kind)" not in text  # no empty loop (DS-1103)
        assert "  const model::Index index = model.index();\n" in text and "#include <functional>\n" in text
        assert "case model::Kind::Requirement" not in text
        assert "StructureCheck::checkCycles" not in text  # the walk ds retired is not cited (DS-1103)

    def test_dschecks_walks_a_mixed_classs_cycles_once_before_its_entities(self):
        """A class with a cycle check and a check per entity walks the cycles first, then the entities by kind."""
        from driftdomain.ir.dschecks import DsChecks

        d, _ = domain()
        text = DsChecks(d, "ArtefactChecks").source(["E-REFINES-CYCLE", "W-REQ-NO-VERIFICATION"],
                                                    "drift/ds/check/ArtefactChecks.hpp")
        run = text[text.index("void ArtefactChecks::run("):]
        assert run.count("  refinesCycle(context, index, out);\n") == 1
        assert run.index("  refinesCycle(context, index, out);\n") < run.index("for (const auto& entry : model.entities())")
        assert run.index("for (const auto& entry : model.entities())") < run.index("case model::Kind::Requirement")
