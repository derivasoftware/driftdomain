import pytest

from driftdomain.ir.expressions import Expressions
from driftdomain.ir.members import Members
from driftdomain.ir.quantifiers import Quantifiers

__covers__ = (Quantifiers,)


@pytest.fixture
def q(model):
    return Expressions(model, Members(model)).quantifiers


ENV = {"v": ("v_v", "t:item"), "": ("v_v", "t:item")}


class TestQuantifiers:
    def test_any_over_a_kind_loops_its_instances_and_holds_at_the_first_whose_where_holds(self, q):
        code, typ = q.quantifier({"quant": "any", "entity": "item", "var": "o", "where": {"call": "written", "args": [{"path": ["o", "note"]}]}},
                                 ENV, "t")
        assert typ == ("bool",)
        assert code.startswith("[&]() -> bool { for (int q1_o = 0; q1_o < static_cast<int>(instances.size()); ++q1_o) if (at(q1_o).kind == 0 || at(q1_o).kind == 1) {")
        assert "try { if (at(q1_o).keys.count(0 /* note */) > 0) return true; } catch (const drift::dd::store::Skip&) {} } return false; }()" in code

    def test_all_over_a_ref_fails_at_the_first_member_whose_where_fails_or_reads_an_absent(self, q):
        code, _ = q.quantifier({"quant": "all", "in": {"path": ["v", "uses"]}, "var": "u",
                                "where": {"call": "written", "args": [{"path": ["u", "note"]}]}}, ENV, "t")
        assert code.startswith('[&]() -> bool { for (const std::string& q1_u_name : wrote(v_v, "uses")) '
                               'if (const int q1_u = named(rel_t_item_uses.targets(v_v), q1_u_name); true) {')
        assert "drift::dd::store::StoreBase::entity(q1_u)" in code  # a name nothing holds reads as absent
        assert "catch (const drift::dd::store::Skip&) { return false; } } return true; }()" in code

    def test_a_quantifier_over_a_list_binds_its_values_with_their_type(self, q):
        code, _ = q.quantifier({"quant": "any", "in": {"path": ["v", "tags"]}, "var": "t",
                                "where": {"op": "==", "l": {"path": ["t"]}, "r": {"lit": "old"}}}, ENV, "t")
        assert "for (const auto& q1_t : get_t_item_tags(v_v))" in code and '(q1_t == std::string("old"))' in code

    def test_nested_quantifiers_get_variables_of_their_own(self, q):
        inner = {"quant": "any", "entity": "item", "var": "o"}
        code, _ = q.quantifier({"quant": "all", "entity": "item", "var": "o", "where": inner}, ENV, "t")
        assert "q1_o" in code and "q2_o" in code

    def test_a_value_has_no_step_and_what_is_no_collection_is_refused(self, q):
        with pytest.raises(ValueError, match="t is a value: it has no size"):
            q.quantifier({"quant": "any", "in": {"path": ["v", "tags"]}, "var": "t", "where": {"path": ["t", "size"]}}, ENV, "t")
        with pytest.raises(ValueError, match="a binding ranges over a ref or a list, not a text"):
            q.quantifier({"quant": "any", "in": {"path": ["v", "note"]}, "var": "t"}, ENV, "t")
        with pytest.raises(ValueError, match="no quantifier most"):
            q.quantifier({"quant": "most", "entity": "item", "var": "o"}, ENV, "t")

    def test_a_list_of_records_binds_each_as_written_and_a_list_of_records_fields_is_refused_by_name(self, q):
        assert Quantifiers.element_name("list<text>") == "text" and Quantifiers.element_name("names") == ""
        assert q.element("list<map<text, text>>") == ("json",)
        with pytest.raises(ValueError, match="list of primitives only"):
            q.element("list<quantity<m>>")

    def test_count_counts_the_members_whose_where_holds_and_not_one_that_reads_an_absent(self, q):
        code, typ = q.quantifier({"quant": "count", "in": {"path": ["v", "tags"]}, "var": "k",
                                  "where": {"op": "!=", "l": {"path": ["k"]}, "r": {"lit": ""}}}, ENV, "t")
        assert typ == ("int",)
        assert code == ('[&]() -> int { int n = 0; for (const auto& q1_k : get_t_item_tags(v_v)) '
                        '{ try { if ((q1_k != std::string(""))) ++n; } catch (const drift::dd::store::Skip&) {} } return n; }()')

    def test_first_gives_the_first_member_whose_where_holds_and_is_absent_when_none_does(self, q):
        code, typ = q.quantifier({"quant": "first", "in": {"path": ["v", "tags"]}, "var": "k",
                                  "where": {"op": "!=", "l": {"path": ["k"]}, "r": {"lit": ""}}}, ENV, "t")
        assert typ == ("text",)
        assert code.startswith("[&]() { for (const auto& q1_k : get_t_item_tags(v_v))")
        assert code.endswith('{ try { if ((q1_k != std::string(""))) return q1_k; } catch (const drift::dd::store::Skip&) {} } '
                             "throw drift::dd::store::Skip{}; }()")
