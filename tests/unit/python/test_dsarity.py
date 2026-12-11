"""The forms E-MSG-ARITY needs of the ds generator (DS-1063), over a small domain: a message calling a base of two kinds
of ds, an operation's parameters as ds's Param records, a whole-number field, plural."""
import copy

import pytest

from conftest import DS_MAPPING, DS_SMALL
from driftdomain.ir.dschecks import DsChecks
from driftdomain.ir.dsdomain import DsDomain
from driftdomain.ir.dsexpressions import DsExpressions

__covers__ = (DsChecks, DsExpressions)

PARAMS = {"name": "params", "type": "params", "optional": False, "default": []}
ARITY = {"code": "E-MSG-ARITY", "severity": "error",
         "for": [{"var": "m", "entity": "behaviour.message"}, {"var": "o", "in": {"path": ["m", "calls"]}}],
         "where": {"op": "and", "l": {"call": "written", "args": [{"path": ["m", "argc"]}]},
                   "r": {"op": "<", "l": {"quant": "count", "in": {"path": ["o", "params"]}, "var": "p",
                                          "where": {"op": "not", "e": {"call": "written", "args": [{"path": ["p", "default"]}]}}},
                         "r": {"call": "count", "args": [{"path": ["o", "params"]}]}}},
         "assert": {"mode": "always", "expr": {"op": "<=", "l": {"path": ["m", "argc"]},
                                               "r": {"call": "count", "args": [{"path": ["o", "params"]}]}}},
         "subject": {"path": ["o"]}, "place": {"path": ["m"]},
         "values": {"most": {"call": "count", "args": [{"path": ["o", "params"]}]},
                    "s": {"call": "plural", "args": [{"call": "count", "args": [{"path": ["o", "params"]}]}, {"lit": ""}, {"lit": "s"}]}},
         "message": "{o} takes {most} parameter{s}, {m.argc} given"}


def domain(check: dict | None = None) -> DsDomain:
    """The small ds domain with a message that calls a callable, a base of operations and functions, each with params."""
    ir = copy.deepcopy(DS_SMALL)
    d = ir["domains"][0]
    d["entities"] += [
        {"name": "common.callable", "parent": "static", "traits": [], "module": ["common"], "attributes": [], "refs": []},
        {"name": "structure.members.operation", "parent": "common.callable", "traits": [], "module": ["structure"],
         "attributes": [copy.deepcopy(PARAMS)], "refs": []},
        {"name": "structure.function", "parent": "common.callable", "traits": [], "module": ["structure"],
         "attributes": [copy.deepcopy(PARAMS)], "refs": []},
        {"name": "behaviour.message", "parent": "static", "traits": [], "module": ["behaviour"],
         "attributes": [{"name": "argc", "type": "int", "optional": True}],
         "refs": [{"name": "calls", "target": "common.callable", "min": 0, "max": 1, "base": "depends",
                   "inverse": "called-by", "rules": []}]}]
    d["checks"].append(copy.deepcopy(check or ARITY))
    mapping = copy.deepcopy(DS_MAPPING)
    mapping["identity"] += ["Operation", "Function", "Message"]
    return DsDomain(ir, mapping)


class TestDsArity:
    def test_a_member_binding_reaches_every_kind_of_a_base_by_the_refs_own_relation(self):
        d = domain()
        checks = DsChecks(d, "BehaviourChecks", "behaviour")
        [(_, _, text, reads, kinds)] = checks.functions("E-MSG-ARITY")
        assert kinds == ["Message"] and reads == {"calls_held": ("members", ("calls", ("Operation", "Function")))}
        run = checks.run([("msgArity", reads, kinds)])
        assert "index.visitOfKind(kCalls, " in run
        assert "(member->kind == model::Kind::Operation || member->kind == model::Kind::Function))" in run

    def test_reports_at_the_member_placed_at_the_message_and_tests_a_where_that_reads_the_member_in_its_loop(self):
        [(_, _, text, _, _)] = DsChecks(domain(), "BehaviourChecks", "behaviour").functions("E-MSG-ARITY")
        assert text.index("const model::Entity& o = *found;") < text.index("std::count_if(o.params.begin()")
        assert "  if (!((m.fields.find(kArgc) != m.fields.end()) && " in text and ") continue;" in text
        assert '" given", m.location, o.id));' in text

    def test_counts_the_params_that_pass_as_dss_param_records_and_reads_argc_as_a_whole_number(self):
        [(_, _, text, _, _)] = DsChecks(domain(), "BehaviourChecks", "behaviour").functions("E-MSG-ARITY")
        assert ("static_cast<int>(std::count_if(o.params.begin(), o.params.end(), [&](const model::Param& p) { "
                "return !(!p.defaultValue.empty()); }))") in text
        assert "(std::stoi(m_argc) <= static_cast<int>(o.params.size()))" in text
        assert "const auto& most = std::to_string(static_cast<int>(o.params.size()));" in text
        assert '(static_cast<int>(o.params.size()) == 1 ? std::string("") : std::string("s"))' in text

    def test_kept_is_contains_for_a_member_and_the_refs_name_for_any_other(self):
        assert DsChecks.kept({"name": "methods", "base": "contains"}) == "contains"
        assert DsChecks.kept({"name": "calls", "base": "depends"}) == "calls"

    def test_a_check_reports_at_its_first_binding_or_a_member_and_is_refused_at_any_other(self):
        holding = ("o", {}, "common.callable")
        assert DsChecks.subject("E", ARITY, holding) == "o"
        assert DsChecks.subject("E", {"for": [{"var": "m"}]}, None) == "m"
        with pytest.raises(ValueError, match="reports at"):
            DsChecks.subject("E", {"for": [{"var": "m"}], "subject": {"path": ["z"]}}, None)

    def test_mentions_finds_a_path_from_a_variable_anywhere_in_an_expression(self):
        assert DsChecks.mentions(ARITY["where"], "o") and not DsChecks.mentions(ARITY["where"], "z")

    def test_a_number_compared_with_eq_is_compared_as_numbers(self):
        x = DsExpressions(domain(), {"m": "behaviour.message", "o": "structure.members.operation"})
        assert x.expr({"op": "==", "l": {"path": ["m", "argc"]}, "r": {"call": "count", "args": [{"path": ["o", "params"]}]}}) \
            == "(std::stoi(m_argc) == static_cast<int>(o.params.size()))"
        assert x.numeric({"lit": 2}) and not x.numeric({"lit": True}) and x.typed("o", "params") == "params"
        assert x.family("common.callable") == ["structure.members.operation", "structure.function"]
        assert x.value({"call": "count", "args": [{"path": ["o", "params"]}]}).startswith("std::to_string(")

    def test_refuses_a_count_over_other_than_params_and_a_name_it_takes(self):
        x = DsExpressions(domain(), {"m": "behaviour.message", "o": "structure.members.operation"})
        with pytest.raises(ValueError, match="no count over"):
            x.count_where({"quant": "count", "in": {"path": ["m", "argc"]}, "var": "p"})
        with pytest.raises(ValueError, match="count binds o"):
            x.count_where({"quant": "count", "in": {"path": ["o", "params"]}, "var": "o"})
        with pytest.raises(ValueError, match="plural takes"):
            x.plural([{"lit": 1}])
