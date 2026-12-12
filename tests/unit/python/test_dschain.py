import pytest

from conftest import ARITY, SIGNATURE, signature_domain
from driftdomain.ir.dschain import DsChain
from driftdomain.ir.dschecks import DsChecks
from driftdomain.ir.dsexpressions import DsExpressions

__covers__ = (DsChain,)


class TestDsChain:
    """DS-958, DS-1131: a check whose bindings chain, read as steps and written as nested loops over ds's model."""

    def test_a_chain_is_a_loop_per_held_binding_and_resolvers_member_for_a_member_binding_innermost_the_where_and_report(self):
        """DS-958: for class c, i in c.realises, o in i.operations, m in member(c.inherits, o): c's realised interfaces,
        each one's operations, and the method of each one's name, ds's Resolver::member, as InterfaceContracts walks them."""
        [(member, _, text, reads, kinds)] = DsChecks(signature_domain(), "C", "structure").functions("W-INTERFACE-SIGNATURE")
        assert (member, kinds) == ("interfaceSignature", ["Class"])
        assert reads == {"realises_held": ("members", ("realises", ("Interface",))),
                         "operations_held": ("members", ("contains", ("Operation",)))}
        order = ["const auto i_holds = realises_held.find(c.id);", "if (i_holds == realises_held.end()) return;",
                 "const model::Entity& i = *i_found;", "const auto o_holds = operations_held.find(i.id);",
                 "if (o_holds == operations_held.end()) continue;", "const model::Entity& o = *o_found;",
                 "const model::Entity* m_found = context.resolver().member(c.id, o.name);",
                 "if (m_found == nullptr) continue;", "const model::Entity& m = *m_found;",
                 'if (!(context.metamodel().nameOf(m.kind) == "method")) continue;', "out.push_back("]
        assert [text.index(line) for line in order] == sorted(text.index(line) for line in order)
        assert "types(m.params, \", \") == types(o.params, \", \")" in text
        assert 'm.id + " takes and gives (" + takes + ") -> " + gives + ", and " + o.id + ", which " + c.id' in text
        assert text.rstrip().endswith("m.location, m.id));\n      }\n    }\n  }\n}")

    def test_a_chains_run_makes_each_holders_index_once_and_its_source_ds_writtentype_and_the_helpers(self):
        c = DsChecks(signature_domain(), "C", "structure")
        source = c.source(["W-INTERFACE-SIGNATURE"], "drift/ds/check/C.hpp")
        assert "index.visitOfKind(kRealises, [&model, &realises_held]" in source
        assert "(member->kind == model::Kind::Interface)) realises_held[relation.from].push_back(member);" in source
        assert "interfaceSignature(context, operations_held, realises_held, e, out);" in source
        assert '#include "drift/ds/model/WrittenType.hpp"' in source and "#include <cctype>" in source
        assert "std::string C::idea(const std::string& t) {" in source and "std::string C::types(" in source

    def test_chained_is_three_bindings_or_a_member_one_and_the_other_two_binding_forms_keep_their_writing(self):
        assert DsChain.chained(SIGNATURE) and not DsChain.chained(ARITY)
        assert DsChain.chained({"for": [{"var": "c"}, {"var": "m", "in": {"call": "member", "args": []}}]})
        assert not DsChain.chained({"for": [{"var": "c"}]})

    def test_a_member_binding_alone_after_the_first_skips_the_check_with_return(self):
        check = {**SIGNATURE, "for": [SIGNATURE["for"][0], {"var": "o", "in": {"path": ["c", "methods"]}}][:1] + [
            {"var": "m", "in": {"call": "member", "args": [{"path": ["c", "inherits"]}, {"path": ["c"]}]}}]}
        check = {**check, "assert": {"mode": "always", "expr": {"op": "==", "l": {"path": ["m", "name"]}, "r": {"lit": "x"}}},
                 "values": {}, "message": "{m}"}
        [(_, _, text, reads, _)] = DsChecks(signature_domain(check), "C", "structure").functions("W-INTERFACE-SIGNATURE")
        assert reads == {} and "if (m_found == nullptr) return;" in text
        assert 'if (!(context.metamodel().nameOf(m.kind) == "method")) return;' in text

    def test_a_chain_binding_by_another_ref_than_inherits_without_a_kind_where_or_by_no_ref_is_refused(self):
        member = {"var": "m", "in": {"call": "member", "args": [{"path": ["c", "realises"]}, {"path": ["o"]}]}}
        cases = [({**SIGNATURE, "for": SIGNATURE["for"][:3] + [member]}, "no such binding"),
                 ({**SIGNATURE, "where": None}, "its where names its kind"),
                 ({**SIGNATURE, "where": {"op": "==", "l": {"call": "kind", "args": [{"path": ["m"]}]}, "r": {"lit": "operation"}}},
                  "its where names its kind"),
                 ({**SIGNATURE, "for": SIGNATURE["for"][:1] + [{"var": "i", "in": {"path": ["c", "none"]}}] + SIGNATURE["for"][2:]},
                  "ds checks hold a member by a ref to one kind"),
                 ({**SIGNATURE, "for": SIGNATURE["for"][:1] + [{"var": "out", "in": {"path": ["c", "realises"]}}] + SIGNATURE["for"][2:]},
                  "binds out, a name the generated member takes"),
                 ({**SIGNATURE, "for": [{"var": "c", "in": {"path": ["x"]}}] + SIGNATURE["for"][1:]}, "other than one entity first")]
        for check, says in cases:  # asked of every module, so a first binding over no entity reaches the chain
            with pytest.raises(ValueError, match=says):
                DsChecks(signature_domain(check), "C").functions("W-INTERFACE-SIGNATURE")

    def test_a_chain_reports_and_places_at_a_variable_it_binds_and_refuses_a_value_that_may_be_absent(self):
        assert DsChain.bound("E", SIGNATURE, "subject", ["c", "i", "o", "m"]) == "m"
        assert DsChain.bound("E", {"for": []}, "place", ["c", "m"]) == "c"
        with pytest.raises(ValueError, match="ds checks name a variable they bind"):
            DsChain.bound("E", {"subject": {"path": ["z"]}}, "subject", ["c"])
        absent = {**SIGNATURE, "values": {"first": {"call": "first", "args": [{"call": "unique", "args": [
            {"call": "split", "args": [{"path": ["m", "returns"]}, {"lit": ","}]}]}]}}}
        with pytest.raises(ValueError, match="a value that may be absent"):
            DsChecks(signature_domain(absent), "C", "structure").functions("W-INTERFACE-SIGNATURE")

    def test_a_member_bindings_entity_is_the_holders_member_the_where_names_by_kind(self):
        d = signature_domain()
        assert DsChain(DsChecks(d, "C")).declared("E", SIGNATURE, "m", "structure.class") == "structure.members.method"
        both = {"where": {"op": "and", "l": {"lit": True}, "r": SIGNATURE["where"]}}
        assert DsChain(DsChecks(d, "C")).declared("E", both, "m", "structure.class") == "structure.members.method"

    def test_a_held_step_is_a_ref_to_one_kind_from_an_earlier_binding_and_any_other_path_is_no_held_step(self):
        chain = DsChain(DsChecks(signature_domain(), "C"))
        env = {"c": "structure.class"}
        assert chain.held("E", "i", {"path": ["c", "realises"]}, env)[1:] == (
            "held", ("c", chain.domain.member("structure.class", "refs", "realises")), "structure.interface")
        assert chain.held("E", "i", {"path": ["z", "realises"]}, env) is None
        with pytest.raises(ValueError, match="a ref to one kind"):
            chain.held("E", "i", {"path": ["c", "none"]}, env)

    def test_a_member_step_is_resolvers_member_over_inherits_of_a_class_with_the_kind_its_where_names(self):
        chain = DsChain(DsChecks(signature_domain(), "C"))
        env = {"c": "structure.class", "o": "structure.members.operation"}
        inner = {"call": "member", "args": [{"path": ["c", "inherits"]}, {"path": ["o"]}]}
        assert chain.member("E", SIGNATURE, "m", inner, env) == ("m", "member", ("c", "o"), "structure.members.method")
        with pytest.raises(ValueError, match="no such binding"):
            chain.member("E", SIGNATURE, "m", {"call": "member", "args": [{"path": ["c", "realises"]}, {"path": ["o"]}]}, env)

    def test_the_kinds_a_where_names_for_a_variable_are_read_in_order_through_ands(self):
        kind = lambda v, k: {"op": "==", "l": {"call": "kind", "args": [{"path": [v]}]}, "r": {"lit": k}}
        assert DsChain.kinds({"op": "and", "l": kind("m", "method"), "r": kind("x", "class")}, "m") == ["method"]
        assert DsChain.kinds({"op": "and", "l": kind("m", "a"), "r": kind("m", "b")}, "m") == ["a", "b"]
        assert DsChain.kinds({"lit": True}, "m") == []

    def test_loops_wrap_the_innermost_said_in_a_loop_per_held_step_and_a_lookup_per_member_step(self):
        checks = DsChecks(signature_domain(), "C", "structure")
        chain = DsChain(checks)
        steps = chain.chain("E", SIGNATURE)
        x = DsExpressions(checks.domain, {"c": "structure.class", **{v: e for v, _, _, e in steps}})
        reads: dict = {}
        said = chain.loops(steps, x, reads, "  INNER;\n")
        assert said.index("realises_held.find(c.id)") < said.index("operations_held.find(i.id)") < \
            said.index("context.resolver().member(c.id, o.name)") < said.index("INNER;")
        assert set(reads) == {"realises_held", "operations_held"} and "held" in checks.uses
        one = chain.loop("i", steps[0][2], steps[0][3], "return", x, {}, "  INNER;\n")
        assert one.startswith("  const auto i_holds = realises_held.find(c.id);\n  if (i_holds == realises_held.end()) return;")

    def test_a_chain_that_binds_names_gives_its_finding_to_dss_context_bound_with_their_ids_in_order(self):
        """DS-1126: binds o, c, as ds's InterfaceContracts binds the operation and the class that realises it."""
        bound = {**SIGNATURE, "binds": ["o", "c"]}
        [(_, _, text, _, _)] = DsChecks(signature_domain(bound), "C", "structure").functions("W-INTERFACE-SIGNATURE")
        assert "out.push_back(context.bound(context.metamodel().finding(model::Code::W_INTERFACE_SIGNATURE, " in text
        assert "m.location, m.id), {o.id, c.id}));" in text
        [(_, _, plain, _, _)] = DsChecks(signature_domain(), "C", "structure").functions("W-INTERFACE-SIGNATURE")
        assert "context.bound(" not in plain
